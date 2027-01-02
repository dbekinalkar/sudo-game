import { failure, stagingAllows } from "./auth.mts";
import { activityConfiguration } from "./discord.mts";
import type { WorkerEnv } from "./env.mts";

const maxBodyBytes = 32 * 1024;
const timestampTolerance = 5 * 60 * 1000;

function decodeHex(value: string) {
  return Uint8Array.from(value.match(/../g) ?? [], (byte) => Number.parseInt(byte, 16));
}

type Interaction = {
  type?: number;
  application_id?: string;
  data?: { type?: number; name?: string };
  user?: { id?: string };
  member?: { user?: { id?: string } };
};

export async function discordInteraction(request: Request, env: WorkerEnv) {
  if (request.method !== "POST")
    return failure("Use POST.", 405, { Allow: "POST" });
  const activity = activityConfiguration(env);
  const publicKey = env.DISCORD_INTERACTIONS_PUBLIC_KEY;
  if (!activity || !publicKey || !/^[0-9a-f]{64}$/i.test(publicKey))
    return failure("Discord chat commands are unavailable.", 404);

  const timestamp = request.headers.get("X-Signature-Timestamp") ?? "";
  const signature = request.headers.get("X-Signature-Ed25519") ?? "";
  if (
    !/^\d{10}$/.test(timestamp) ||
    Math.abs(Date.now() - Number(timestamp) * 1000) > timestampTolerance ||
    !/^[0-9a-f]{128}$/i.test(signature)
  )
    return failure("Invalid Discord signature.", 401);

  const reader = request.body?.getReader();
  if (!reader) return failure("Missing interaction body.", 400);
  const prefix = new TextEncoder().encode(timestamp);
  const message = new Uint8Array(prefix.length + maxBodyBytes);
  message.set(prefix);
  let length = prefix.length;
  try {
    while (true) {
      const { done, value } = await reader.read();
      if (done) break;
      if (length + value.length > message.length) {
        await reader.cancel();
        return failure("Interaction body is too large.", 413);
      }
      message.set(value, length);
      length += value.length;
    }
  } catch {
    return failure("Could not read the interaction body.", 400);
  }

  const key = await crypto.subtle.importKey(
    "raw", decodeHex(publicKey), "Ed25519", false, ["verify"],
  );
  const verified = await crypto.subtle.verify(
    "Ed25519", key, decodeHex(signature), message.subarray(0, length),
  );
  if (!verified) return failure("Invalid Discord signature.", 401);

  let interaction: Interaction | null;
  try {
    interaction = JSON.parse(new TextDecoder().decode(message.subarray(prefix.length, length)));
  } catch {
    return failure("Invalid interaction JSON.", 400);
  }
  if (interaction?.type === 1) return Response.json({ type: 1 });
  if (
    interaction?.type !== 2 ||
    interaction.application_id !== activity.clientId ||
    interaction.data?.type !== 1 ||
    interaction.data.name !== "sudo"
  )
    return failure("Unknown Discord command.", 400);

  const id = interaction.member?.user?.id ?? interaction.user?.id;
  if (typeof id !== "string" || !/^\d{17,20}$/.test(id))
    return failure("Missing Discord user.", 400);
  if (!stagingAllows(env, id))
    return Response.json({
      type: 4,
      data: { content: "This Discord account is not on the staging allowlist.", flags: 64 },
    });

  // Discord launches the Activity. The iframe joins the lobby for its instance.
  return Response.json({ type: 12 });
}
