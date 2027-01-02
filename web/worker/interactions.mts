import { failure, randomId, stagingAllows } from "./auth.mts";
import { sendInvitation, snowflake } from "./chat.mts";
import { activityConfiguration, validActivityInstance } from "./discord.mts";
import { roomLifetimeMs } from "./room.mts";
import type { WorkerEnv } from "./env.mts";

const maxBodyBytes = 32 * 1024;
const timestampTolerance = 5 * 60 * 1000;

function decodeHex(value: string) {
  return Uint8Array.from(value.match(/../g) ?? [], (byte) => Number.parseInt(byte, 16));
}

type Interaction = {
  id?: string;
  token?: string;
  guild_id?: string;
  channel_id?: string;
  channel?: { id?: string };
  type?: number;
  application_id?: string;
  data?: { type?: number; name?: string; component_type?: number; custom_id?: string };
  user?: { id?: string };
  member?: { user?: { id?: string } };
};

function invitation(channel: string, room?: string, url?: string) {
  return {
    content: "**SUDO** · Join the game",
    allowed_mentions: { parse: [] },
    components: [{
      type: 1,
      components: [
        { type: 2, style: 1, label: "Join SUDO", custom_id: `sudo:join:${channel}${room ? ":" + room : ""}` },
        ...(url ? [{ type: 2, style: 5, label: "Open in browser", url }] : []),
      ],
    }],
  };
}

function followup(application: string, token: string, data: object) {
  return fetch(`https://discord.com/api/v10/webhooks/${application}/${token}`, {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify(data),
    redirect: "error",
    signal: AbortSignal.timeout(3500),
  });
}

export async function discordInteraction(request: Request, env: WorkerEnv, ctx: ExecutionContext) {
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
  const command = interaction?.type === 2 && interaction.data?.type === 1 &&
    interaction.data.name === "sudo";
  const join = interaction?.type === 3 && interaction.data?.component_type === 2 &&
    typeof interaction.data.custom_id === "string"
    ? /^sudo:join:(\d{17,20})(?::([a-f0-9]{32}))?$/.exec(interaction.data.custom_id)
    : null;
  if (!interaction || interaction.application_id !== activity.clientId || (!command && !join))
    return failure("Unknown Discord command.", 400);

  const id = interaction.member?.user?.id ?? interaction.user?.id;
  if (typeof id !== "string" || !/^\d{17,20}$/.test(id))
    return failure("Missing Discord user.", 400);
  if (!stagingAllows(env, id))
    return Response.json({
      type: 4,
      data: { content: "This Discord account is not on the staging allowlist.", flags: 64 },
    });

  const channel = interaction.channel_id ?? interaction.channel?.id;
  if (join && channel !== join[1]) return failure("Invalid Discord invitation.", 400);
  const interactionId = interaction.id;
  const token = interaction.token;
  if (!snowflake(channel) || !snowflake(interactionId) ||
      typeof token !== "string" || !/^[\w.-]{1,2048}$/.test(token))
    return Response.json({ type: 12 });

  // Ask Discord for the instance it actually launches or joins. The channel
  // association comes only from this signed interaction, never the iframe.
  const reply = await fetch(
    `https://discord.com/api/v10/interactions/${interactionId}/${token}/callback?with_response=true`,
    {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ type: 12 }),
      redirect: "error",
      signal: AbortSignal.timeout(1800),
    },
  ).catch(() => null);
  if (!reply?.ok) {
    if (command) return Response.json({ type: 4, data: invitation(channel) });
    if (join?.[2] && env.DISCORD_REDIRECT_URI)
      return Response.json({
        type: 4,
        data: {
          content: `Open the SUDO match in your browser: ${new URL(`/rooms/${join[2]}`, env.DISCORD_REDIRECT_URI).href}`,
          flags: 64,
        },
      });
    return Response.json({ type: 12 });
  }
  ctx.waitUntil((async () => {
    const callback = await reply.json<{
      interaction?: { activity_instance_id?: string };
      resource?: { activity_instance?: { id?: string } };
    }>().catch(() => null);
    let instance = callback?.resource?.activity_instance?.id ?? callback?.interaction?.activity_instance_id;
    if (snowflake(instance)) {
      const guild = interaction.guild_id;
      instance = `i-${instance}-${snowflake(guild) ? `gc-${guild}` : "pc"}-${channel}`;
    }
    const accounts = env.ACCOUNTS.getByName("accounts");
    if (join?.[2]) {
      const match = validActivityInstance(instance) ? await accounts.activityRoom(activity.clientId, instance) : null;
      if (match?.room !== join[2] && env.DISCORD_REDIRECT_URI) {
        const url = new URL(`/rooms/${join[2]}`, env.DISCORD_REDIRECT_URI).href;
        const message = await followup(activity.clientId, token, {
          content: `Open the original SUDO match in your browser: ${url}`,
          flags: 64,
        });
        if (!message.ok) console.warn("Could not send the Discord match link.", message.status);
      }
      return;
    }

    let room: string | undefined;
    let url: string | undefined;
    if (validActivityInstance(instance) && env.DISCORD_REDIRECT_URI) {
      try {
        const bound = await accounts.bindActivityRoom(activity.clientId, instance, randomId(), roomLifetimeMs(env));
        const roomUrl = new URL(`/rooms/${bound.room}`, env.DISCORD_REDIRECT_URI).href;
        await env.ROOMS.getByName(bound.room).attachDiscordChat(bound.room, channel, roomUrl, bound.expires);
        room = bound.room;
        url = roomUrl;
      } catch {
        console.warn("Could not associate the Discord chat with its Activity.");
      }
    }
    if (command) {
      const data = invitation(channel, room, url);
      const message = await followup(activity.clientId, token, data);
      if (!message.ok) {
        // An interaction followup can be unavailable even when the bot can post.
        const fallback = await sendInvitation(env, channel, data, interactionId);
        if (!fallback.ok) console.warn("Could not post the Discord invitation.", message.status, fallback.status);
      }
    }
  })().catch(() => console.warn("Could not finish the Discord interaction.")));
  return new Response(null, { status: 202 });
}
