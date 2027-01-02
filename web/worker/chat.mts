import { initWasm, Resvg } from "@resvg/resvg-wasm";
import renderer from "@resvg/resvg-wasm/index_bg.wasm";
import font from "../site/assets/fonts/DejaVuSans.ttf";
import type { ChatScoreboard } from "../site/chat-scoreboard.mts";
import { chatScoreboardSvg } from "../site/chat-scoreboard.mts";
import type { WorkerEnv } from "./env.mts";

let rendering: Promise<void> | undefined;

async function scoreboardPng(scoreboard: ChatScoreboard) {
  rendering ??= initWasm(renderer).catch((error) => {
    rendering = undefined;
    throw error;
  });
  await rendering;
  const image = new Resvg(chatScoreboardSvg(scoreboard), {
    font: { fontBuffers: [new Uint8Array(font)], defaultFontFamily: "DejaVu Sans" },
  });
  try {
    const pixels = image.render();
    try {
      return Uint8Array.from(pixels.asPng());
    } finally {
      pixels.free();
    }
  } finally {
    image.free();
  }
}

const silent = { parse: [] };
export const snowflake = (value: unknown): value is string =>
  typeof value === "string" && /^\d{17,20}$/.test(value);

function chatRequest(env: WorkerEnv, path: string, method: string, body: FormData | string) {
  return fetch("https://discord.com/api/v10" + path, {
    method,
    headers: {
      Authorization: "Bot " + env.DISCORD_ACTIVITY_BOT_TOKEN,
      ...(typeof body === "string" ? { "Content-Type": "application/json" } : {}),
    },
    body,
    redirect: "error",
    signal: AbortSignal.timeout(3500),
  });
}

export function sendInvitation(env: WorkerEnv, channel: string, data: object, nonce: string) {
  return chatRequest(env, `/channels/${channel}/messages`, "POST", JSON.stringify({
    ...data, nonce, enforce_nonce: true,
  }));
}

export async function putScoreboard(env: WorkerEnv, chat: {
  channel: string; message?: string; nonce: string; url: string;
}, scoreboard: ChatScoreboard) {
  const body = new FormData();
  const alt = `SUDO · ${scoreboard.progress}. ` +
    scoreboard.players.map(({ faction, name, score }) => `${faction}: ${name}, ${score ?? "—"} VP`).join(". ");
  body.append("payload_json", JSON.stringify({
    content: `**SUDO** · ${scoreboard.progress}`,
    allowed_mentions: silent,
    attachments: [{ id: 0, filename: "sudo-scoreboard.png", description: alt.slice(0, 1024) }],
    components: [{ type: 1, components: [{ type: 2, style: 5, label: "Open match", url: chat.url }] }],
    ...(chat.message ? {} : { nonce: chat.nonce, enforce_nonce: true }),
  }));
  body.append("files[0]", new File([await scoreboardPng(scoreboard)], "sudo-scoreboard.png", { type: "image/png" }));
  const path = `/channels/${chat.channel}/messages`;
  return chatRequest(env, chat.message ? `${path}/${chat.message}` : path, chat.message ? "PATCH" : "POST", body);
}

export function sendTurnMention(env: WorkerEnv, channel: string, user: string, url: string, nonce: string) {
  return chatRequest(env, `/channels/${channel}/messages`, "POST", JSON.stringify({
    content: `<@${user}>, SUDO is waiting for your move.`,
    components: [{ type: 1, components: [{ type: 2, style: 5, label: "Open match", url }] }],
    allowed_mentions: { parse: [], users: [user] },
    nonce,
    enforce_nonce: true,
  }));
}

export async function retryDelay(reply: Response) {
  if (reply.status !== 429) return 30_000;
  const data = await reply.json<{ retry_after?: number }>().catch(() => null);
  return Math.max(1000, (data?.retry_after ?? 30) * 1000);
}
