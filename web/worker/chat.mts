import { initWasm, Resvg } from "@resvg/resvg-wasm";
import renderer from "@resvg/resvg-wasm/index_bg.wasm";
import font from "../site/assets/fonts/DejaVuSans.ttf";
import type { ChatLobby, ChatScoreboard } from "../site/chat-scoreboard.mts";
import { chatLobbySvg, chatScoreboardSvg } from "../site/chat-scoreboard.mts";
import { discordAvatarUrl } from "./discord.mts";
import type { AccountProfile } from "./env.mts";
import type { WorkerEnv } from "./env.mts";

let rendering: Promise<void> | undefined;

async function renderPng(svg: string) {
  rendering ??= initWasm(renderer).catch((error) => {
    rendering = undefined;
    throw error;
  });
  await rendering;
  const image = new Resvg(svg, {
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

export async function chatAvatar(profile: Pick<AccountProfile, "id" | "avatar">) {
  try {
    const response = await fetch(discordAvatarUrl(profile, undefined, "png"), {
      redirect: "error",
      signal: AbortSignal.timeout(2000),
    });
    if (!response.ok) return;
    const bytes = new Uint8Array(await response.arrayBuffer());
    if (bytes.length > 128 * 1024 || ![137, 80, 78, 71, 13, 10, 26, 10]
      .every((value, index) => bytes[index] === value)) return;
    return "data:image/png;base64," + btoa(Array.from(bytes, (byte) => String.fromCharCode(byte)).join(""));
  } catch {
    return;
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

export function invitation(channel: string, room?: string, url?: string) {
  return {
    content: "**SUDO** · Join the game",
    allowed_mentions: silent,
    components: [{
      type: 1,
      components: [
        { type: 2, style: 1, label: "Join SUDO", custom_id: `sudo:join:${channel}${room ? ":" + room : ""}` },
        ...(url ? [{ type: 2, style: 5, label: "Open in browser", url }] : []),
      ],
    }],
  };
}

export async function putChatCard(env: WorkerEnv, chat: {
  channel: string; message?: string; nonce: string; url: string; room: string;
}, card: ChatLobby | ChatScoreboard) {
  const body = new FormData();
  const lobby = "seats" in card;
  const filename = lobby ? "sudo-lobby.png" : "sudo-scoreboard.png";
  const alt = lobby
    ? ["SUDO lobby", ...card.settings, ...card.seats.map(({ name, faction, occupied, ready }) =>
        `${name} (${faction})${occupied ? ready ? ", ready" : ", not ready" : ""}`)].join(". ")
    : `SUDO · ${card.progress}. ` +
      card.players.map(({ faction, name, score }) => `${faction}: ${name}, ${score ?? "—"} VP`).join(". ");
  body.append("payload_json", JSON.stringify({
    ...invitation(chat.channel, chat.room, chat.url),
    ...(!lobby ? { content: `**SUDO** · ${card.progress}` } : {}),
    attachments: [{ id: 0, filename, description: alt.slice(0, 1024) }],
    ...(chat.message ? {} : { nonce: chat.nonce, enforce_nonce: true }),
  }));
  const svg = lobby ? chatLobbySvg(card) : chatScoreboardSvg(card);
  body.append("files[0]", new File([await renderPng(svg)], filename, { type: "image/png" }));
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
