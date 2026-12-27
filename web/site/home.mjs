import { requestApi } from "./api.mjs";
import { button, element as h, field, titleCase } from "./ui.mjs";

const roomsApi = "/api/v1/rooms";

function inviteForm(message) {
  const input = h("input", {
    required: true,
    name: "invite",
    placeholder: "Paste an invite link",
  });
  return h(
    "form",
    {
      class: "invite-form",
      onsubmit(event) {
        event.preventDefault();
        const id = input.value
          .trim()
          .match(/(?:^|\/rooms\/)([a-f0-9]{32})\/?$/)?.[1];
        if (id) location.assign(`/rooms/${id}`);
        else message("Enter a valid SUDO room link.");
      },
    },
    field("Room link", input),
    h("button", {}, "Join room"),
  );
}

function createRoom(message) {
  return button(
    "Create room",
    async ({ currentTarget }) => {
      currentTarget.disabled = true;
      try {
        const { response } = await requestApi(roomsApi, {});
        location.assign(response.headers.get("Location"));
      } catch (error) {
        message(error.message);
        currentTarget.disabled = false;
      }
    },
    { class: "primary" },
  );
}

function roomIndex() {
  const list = h("ul", { class: "room-list" });
  const empty = h("p", { class: "desk-muted", role: "status" });
  let cursor = null;
  let loading = false;
  const more = button("Load more rooms", () => load(false), { hidden: true });
  const refresh = button("Refresh", () => load(true), {
    class: "quiet-button",
  });
  async function load(reset) {
    if (loading) return;
    loading = true;
    more.disabled = refresh.disabled = true;
    try {
      const { data } = await requestApi(
        roomsApi + (reset ? "" : `?after=${cursor}`),
      );
      if (reset) list.replaceChildren();
      for (const room of data.rooms) {
        list.append(
          h(
            "li",
            {},
            h(
              "a",
              { href: `/rooms/${room.id}`, class: "room-row" },
              h(
                "span",
                { class: "room-name" },
                h(
                  "strong",
                  {},
                  `${titleCase(room.map)} · ${titleCase(room.deck)}`,
                ),
                h(
                  "small",
                  {},
                  `Seat ${room.seat}${room.host ? " · Host" : ""}`,
                ),
              ),
              h(
                "span",
                { class: "room-count" },
                `${room.claimed}/${room.capacity} players`,
              ),
              h(
                "span",
                { class: "room-phase" },
                room.started ? "Match" : "Lobby",
              ),
              h("span", { class: "room-arrow", "aria-hidden": "true" }, "→"),
            ),
          ),
        );
      }
      empty.textContent = list.children.length
        ? ""
        : "No active rooms. Create a room or join with an invite.";
      cursor = data.next;
      more.hidden = !cursor;
    } catch {
      empty.textContent = "Could not load rooms. Try Refresh.";
    } finally {
      loading = false;
      more.disabled = refresh.disabled = false;
    }
  }
  void load(true);
  window.addEventListener("pageshow", (event) => {
    if (event.persisted) void load(true);
  });
  return h(
    "section",
    { class: "room-index", "aria-labelledby": "room-index-title" },
    h(
      "header",
      { class: "desk-heading" },
      h("h2", { id: "room-index-title" }, "Active rooms"),
      refresh,
    ),
    list,
    empty,
    more,
  );
}

export function renderDesk(app, path, account, message, signIn) {
  app.className = "desk";
  if (path === "/lobbies") {
    app.append(
      h(
        "section",
        { class: "directory-page" },
        h("h1", {}, "Public lobbies"),
        h(
          "p",
          { class: "desk-muted" },
          "Public discovery is coming later. For now, join a room with an invite.",
        ),
        inviteForm(message),
      ),
    );
    return;
  }
  if (path === "/my-rooms") {
    app.append(
      h(
        "header",
        { class: "desk-heading desk-page-title" },
        h(
          "div",
          {},
          h("h1", {}, "My rooms"),
          h(
            "p",
            { class: "desk-muted" },
            account?.signedIn
              ? "Resume a match or set up your next one"
              : "Active rooms for this browser. Guests can join by invite.",
          ),
        ),
        account?.canCreateRoom
          ? createRoom(message)
          : account?.discord
            ? signIn()
            : null,
      ),
      h(
        "div",
        { class: "desk-workspace" },
        roomIndex(),
        h(
          "section",
          { class: "invite-panel" },
          h("h2", {}, "Join by invite"),
          inviteForm(message),
        ),
      ),
    );
    return;
  }
  const resume = localStorage.getItem("sudo.lastRoom");
  const hasResume = /^[a-f0-9]{32}$/.test(resume ?? "");
  app.append(
    h(
      "section",
      { class: "desk-hero" },
      h(
        "div",
        { class: "hero-copy" },
        h("p", { class: "hero-meta" }, "Tabletop strategy · 2–4 players"),
        h("h1", {}, "Take control of the network"),
        h(
          "p",
          { class: "desk-muted" },
          "Choose a faction, compete for control of the map, and play a turn-based match with friends.",
        ),
        h(
          "div",
          { class: "desk-actions" },
          account?.canCreateRoom
            ? createRoom(message)
            : account?.discord
              ? signIn()
              : null,
          h("a", { href: "#join-invite" }, "Join by invite"),
        ),
      ),
      h(
        "figure",
        { class: "campus-preview" },
        h("img", {
          src: "/assets/campus.svg",
          alt: "Campus map showing twelve nodes and the four-span backbone",
          width: 760,
          height: 346,
        }),
        h(
          "figcaption",
          {},
          h("span", {}, "Campus"),
          h("span", {}, "12 nodes · Standard map"),
        ),
      ),
    ),
    h(
      "div",
      { class: "arrival-dock" },
      h(
        "section",
        { id: "join-invite" },
        h("h2", {}, "Join by invite"),
        inviteForm(message),
      ),
      hasResume
        ? h(
            "section",
            {},
            h("h2", {}, "Keep playing"),
            h("a", { href: `/rooms/${resume}` }, "Resume your previous room"),
          )
        : null,
    ),
  );
}
