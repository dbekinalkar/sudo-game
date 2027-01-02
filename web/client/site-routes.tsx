import { useCallback, useEffect, useRef, useState } from "react";
import { createPortal } from "react-dom";
export { mountLobby } from "./lobby";
export {
  mountAccountMenu,
  mountActivityStatus,
  mountNotifications,
  mountStagingGate,
} from "./account-ui";
import { createRoot } from "react-dom/client";
import {
  BrowserRouter,
  Link,
  Navigate,
  NavLink,
  Route,
  Routes,
  useLocation,
  useNavigate,
  useParams,
} from "react-router";
import type { Account } from "./protocol";

interface RoomSummary {
  id: string;
  map: string;
  deck: string;
  seat: number;
  host: boolean;
  claimed: number;
  capacity: number;
  started: boolean;
}

interface SiteServices {
  account: Account | null;
  activity: boolean;
  hasLaunch: boolean;
  href: (path: string) => string;
  notify: (text: string) => void;
  signIn: () => Promise<unknown>;
  createRoom: () => Promise<string>;
  openActivityRoom: () => Promise<string>;
  listRooms: (
    cursor?: string,
  ) => Promise<{ rooms: RoomSummary[]; next: string | null }>;
  openRoom: (id: string, container: HTMLElement) => () => void;
  app: HTMLElement;
  nav: HTMLElement;
  wordmark: HTMLAnchorElement;
}

const titleCase = (text: string) => text[0].toUpperCase() + text.slice(1);

function Invite({ services }: { services: SiteServices }) {
  const navigate = useNavigate();
  return (
    <form
      className="invite-form"
      onSubmit={(event) => {
        event.preventDefault();
        const input = String(
          new FormData(event.currentTarget).get("invite") ?? "",
        );
        const room = input
          .trim()
          .match(/(?:^|\/rooms\/)([a-f0-9]{32})\/?$/)?.[1];
        if (room) navigate(services.href(`/rooms/${room}`));
        else
          services.notify(
            services.activity
              ? "Enter a valid room code or link."
              : "Enter a valid SUDO room link.",
          );
      }}
    >
      <label>
        <span>{services.activity ? "Room code or link" : "Room link"}</span>
        <input
          required
          name="invite"
          placeholder={
            services.activity
              ? "Paste a room code or invite link"
              : "Paste an invite link"
          }
        />
      </label>
      <button>Join room</button>
    </form>
  );
}

function HostAction({ services }: { services: SiteServices }) {
  const [busy, setBusy] = useState(false);
  const navigate = useNavigate();
  const { account } = services;
  const shared = services.activity && services.hasLaunch;
  if (!account?.canCreateRoom && !account?.discord) return null;
  return (
    <button
      type="button"
      className={account.canCreateRoom ? "primary" : undefined}
      disabled={busy}
      onClick={async () => {
        setBusy(true);
        try {
          if (!account.canCreateRoom) await services.signIn();
          else if (shared) navigate(await services.openActivityRoom());
          else navigate(services.href(await services.createRoom()));
        } catch (error) {
          const failure = error as Error & {
            status?: number;
            retryAfter?: number;
          };
          services.notify(
            shared && failure.status === 429
              ? `Try opening the Activity room again in ${failure.retryAfter} seconds.`
              : failure.message,
          );
        } finally {
          setBusy(false);
        }
      }}
    >
      {!account.canCreateRoom
        ? "Sign in with Discord"
        : shared
          ? "Open Activity room"
          : "Create room"}
    </button>
  );
}

function Home({ services }: { services: SiteServices }) {
  const resume = services.activity
    ? null
    : localStorage.getItem("sudo.lastRoom");
  return (
    <section className="desk-hero">
      <div className="hero-copy">
        <p className="hero-meta">Tabletop strategy · 2–4 players</p>
        <h1>Take control of the network</h1>
        <p className="desk-muted">
          Choose a faction, compete for control of the map, and play a
          turn-based match with friends.
        </p>
        <HostAction services={services} />
        <Invite services={services} />
        {resume && /^[a-f0-9]{32}$/.test(resume) && (
          <Link to={`/rooms/${resume}`} className="hero-resume">
            Resume your previous room
          </Link>
        )}
      </div>
      <figure className="campus-preview">
        <img
          src="/assets/campus-in-play.webp"
          alt="Four-player SUDO match on Campus during turn 10, showing occupied nodes, the hand, and available actions"
          width={1440}
          height={890}
        />
        <figcaption>
          <span>Campus in play</span>
          <span>Turn 10 · 4 players</span>
        </figcaption>
      </figure>
    </section>
  );
}

function RoomIndex({ services }: { services: SiteServices }) {
  const [rooms, setRooms] = useState<RoomSummary[]>([]);
  const [next, setNext] = useState<string | null>(null);
  const [empty, setEmpty] = useState("");
  const [loading, setLoading] = useState(false);
  const lock = useRef(false);
  const load = useCallback(
    async (cursor?: string) => {
      if (lock.current) return;
      lock.current = true;
      setLoading(true);
      try {
        const data = await services.listRooms(cursor);
        setRooms((old) => (cursor ? [...old, ...data.rooms] : data.rooms));
        setNext(data.next);
        setEmpty(
          data.rooms.length || cursor
            ? ""
            : "No active rooms. Create a room or join with an invite.",
        );
      } catch {
        setEmpty("Could not load rooms. Try Refresh.");
      } finally {
        lock.current = false;
        setLoading(false);
      }
    },
    [services],
  );
  useEffect(() => {
    void load();
    const restore = (event: PageTransitionEvent) => {
      if (event.persisted) void load();
    };
    window.addEventListener("pageshow", restore);
    return () => window.removeEventListener("pageshow", restore);
  }, [load]);
  return (
    <section className="room-index" aria-labelledby="room-index-title">
      <header className="desk-heading">
        <h2 id="room-index-title">Active rooms</h2>
        <button
          type="button"
          className="quiet-button"
          disabled={loading}
          onClick={() => void load()}
        >
          Refresh
        </button>
      </header>
      <ul className="room-list">
        {rooms.map((room) => (
          <li key={room.id}>
            <Link className="room-row" to={services.href(`/rooms/${room.id}`)}>
              <span className="room-name">
                <strong>{`${titleCase(room.map)} · ${titleCase(room.deck)}`}</strong>
                <small>{`Seat ${room.seat}${room.host ? " · Host" : ""}`}</small>
              </span>
              <span className="room-count">{`${room.claimed}/${room.capacity} players`}</span>
              <span className="room-phase">
                {room.started ? "Match" : "Lobby"}
              </span>
              <span className="room-arrow" aria-hidden="true">
                →
              </span>
            </Link>
          </li>
        ))}
      </ul>
      <p className="desk-muted" role="status">
        {empty}
      </p>
      <button
        type="button"
        hidden={!next}
        disabled={loading}
        onClick={() => void load(next ?? undefined)}
      >
        Load more rooms
      </button>
    </section>
  );
}

function MyRooms({ services }: { services: SiteServices }) {
  return (
    <>
      <header className="desk-heading desk-page-title">
        <div>
          <h1>My rooms</h1>
          <p className="desk-muted">
            {services.account?.signedIn
              ? services.activity && services.hasLaunch
                ? "Open your Discord lobby or resume a saved match."
                : "Resume a match or set up your next one"
              : "Active rooms for this browser. Guests can join by invite."}
          </p>
        </div>
        <HostAction services={services} />
      </header>
      <div className="desk-workspace">
        <RoomIndex services={services} />
        <section className="invite-panel">
          <h2>Join by invite</h2>
          <Invite services={services} />
        </section>
      </div>
    </>
  );
}

function Lobbies({ services }: { services: SiteServices }) {
  return (
    <section className="directory-page">
      <h1>Public lobbies</h1>
      <p className="desk-muted">
        Public discovery is coming later. For now, join a room with an invite.
      </p>
      <Invite services={services} />
    </section>
  );
}

function Room({ services }: { services: SiteServices }) {
  const { id } = useParams();
  const container = useRef<HTMLDivElement>(null);
  const valid = Boolean(id && /^[a-f0-9]{32}$/.test(id));
  useEffect(() => {
    if (id && valid && container.current)
      return services.openRoom(id, container.current);
  }, [id, valid, services]);
  return valid ? (
    createPortal(
      <div key={id} ref={container} style={{ display: "contents" }} />,
      services.app,
    )
  ) : (
    <Navigate to={services.href("/")} replace />
  );
}

function Site({ services }: { services: SiteServices }) {
  const location = useLocation();
  const inRoom = /^\/rooms\/[a-f0-9]{32}\/?$/.test(location.pathname);
  useEffect(() => {
    services.wordmark.href = services.href(
      services.account?.signedIn ? "/my-rooms" : "/",
    );
    if (!inRoom) services.app.className = "desk";
  }, [inRoom, services]);
  const pages = [
    ["/", "Home"],
    ["/my-rooms", "My rooms"],
    ["/lobbies", "Public lobbies"],
  ];
  return (
    <>
      {createPortal(
        pages.map(([path, label]) => (
          <NavLink
            key={path}
            to={services.href(path)}
            end
            hidden={path === "/" && services.account?.signedIn}
          >
            {label}
          </NavLink>
        )),
        services.nav,
      )}
      <Routes>
        <Route path="/rooms/:id" element={<Room services={services} />} />
        <Route
          path="/my-rooms"
          element={createPortal(<MyRooms services={services} />, services.app)}
        />
        <Route
          path="/lobbies"
          element={createPortal(<Lobbies services={services} />, services.app)}
        />
        <Route
          path="*"
          element={
            services.account?.signedIn ? (
              <Navigate to={services.href("/my-rooms")} replace />
            ) : (
              createPortal(<Home services={services} />, services.app)
            )
          }
        />
      </Routes>
    </>
  );
}

export function mountSite(services: SiteServices) {
  // Keep the document landmarks and the match controller's own mount point.
  services.nav.replaceChildren();
  const app = createRoot(document.createElement("div"));
  app.render(
    <BrowserRouter>
      <Site services={services} />
    </BrowserRouter>,
  );
  return () => app.unmount();
}
