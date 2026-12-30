import { useRef, useState } from "react";
import { flushSync } from "react-dom";
import { createRoot } from "react-dom/client";
import type { Account } from "./protocol";

interface AccountCommands {
  signIn: () => Promise<void>;
  signOut: () => Promise<void>;
  refresh: () => Promise<void>;
  notify: (text: string) => void;
}

function useAction(notify: (text: string) => void) {
  const [busy, setBusy] = useState(false);
  const lock = useRef(false);
  const run = async (action: () => Promise<void>) => {
    if (lock.current) return;
    lock.current = true;
    setBusy(true);
    try {
      await action();
    } catch (error) {
      notify(
        (error as Error).message || "Account request failed. Please try again.",
      );
    } finally {
      lock.current = false;
      setBusy(false);
    }
  };
  return { busy, run };
}

function AccountMenu({
  account,
  commands,
}: {
  account: Account;
  commands: AccountCommands;
}) {
  const { busy, run } = useAction(commands.notify);
  const { signedIn, discord, guest, linked, discordAvatar, discordUsername } =
    account;
  const description = signedIn
    ? ""
    : !discord
      ? "You’re playing as a guest."
      : linked
        ? "This guest profile is linked. Sign in with Discord to manage your account."
        : guest
          ? "Your first Discord sign-in keeps this guest profile and its seats."
          : "Sign in with Discord or play as a guest.";
  return (
    <>
      <summary>Account</summary>
      <div className="account-options">
        {signedIn && (
          <p className="discord-profile">
            {discordAvatar && (
              <img
                className="discord-avatar"
                src={discordAvatar}
                alt=""
                width={32}
                height={32}
                referrerPolicy="no-referrer"
                onError={(event) => {
                  event.currentTarget.hidden = true;
                }}
              />
            )}
            <img
              src="/assets/icons/ui/discord.svg"
              alt=""
              width={16}
              height={16}
            />
            <bdi>{discordUsername ?? "Discord account"}</bdi>
          </p>
        )}
        {description && <p>{description}</p>}
        {signedIn && (
          <button
            type="button"
            disabled={busy}
            onClick={() => void run(commands.signOut)}
          >
            Sign out
          </button>
        )}
        {discord && signedIn && (
          <button
            type="button"
            disabled={busy}
            onClick={() => void run(commands.refresh)}
          >
            Refresh Discord profile
          </button>
        )}
        {discord && !signedIn && (
          <button
            type="button"
            disabled={busy}
            onClick={() => void run(commands.signIn)}
          >
            Sign in with Discord
          </button>
        )}
      </div>
    </>
  );
}

export function mountAccountMenu(
  container: HTMLDetailsElement,
  commands: AccountCommands,
) {
  const root = createRoot(container);
  return (account: Account) => {
    container.hidden = false;
    flushSync(() =>
      root.render(<AccountMenu account={account} commands={commands} />),
    );
  };
}

function Notifications({
  items,
  dismiss,
}: {
  items: string[];
  dismiss: (index: number) => void;
}) {
  return (
    <>
      <summary
        className="notice-trigger"
        aria-label={`Notifications, ${items.length} pending`}
      >
        <img src="/assets/icons/ui/bell.svg" alt="" width={20} height={20} />
        <span
          className="notice-badge"
          aria-hidden="true"
          hidden={!items.length}
        >
          {items.length > 99 ? "99+" : String(items.length)}
        </span>
      </summary>
      <div className="notice-options">
        <div className="notice-heading">
          <h2>Notifications</h2>
          <span className="notice-count">{`${items.length} pending`}</span>
        </div>
        <div className="notice-content">
          {items.length ? (
            <ul className="notice-list">
              {items.map((text, index) => (
                <li key={index}>
                  <p role="status">{text}</p>
                  <button
                    type="button"
                    className="quiet-button"
                    onClick={() => dismiss(index)}
                  >
                    Dismiss
                  </button>
                </li>
              ))}
            </ul>
          ) : (
            <p className="notice-empty">
              <span className="notice-sleep" aria-hidden="true">
                Zzz
              </span>
              No notifications
            </p>
          )}
        </div>
      </div>
    </>
  );
}

export function mountNotifications(
  container: HTMLDetailsElement,
  dismiss: (index: number) => void,
) {
  const root = createRoot(container);
  return (items: string[]) => {
    flushSync(() =>
      root.render(<Notifications items={items} dismiss={dismiss} />),
    );
  };
}

export function mountStagingGate(
  container: HTMLElement,
  blocked: boolean,
  commands: AccountCommands,
) {
  const root = createRoot(container);
  function Gate() {
    const { busy, run } = useAction(commands.notify);
    return (
      <section className="directory-page">
        <h1>SUDO staging</h1>
        <p className="desk-muted">
          {blocked
            ? "This Discord account is not on the staging allowlist."
            : "Sign in with an approved Discord account to play on staging."}
        </p>
        <button
          type="button"
          disabled={busy}
          onClick={() => void run(blocked ? commands.signOut : commands.signIn)}
        >
          {blocked ? "Sign out" : "Sign in with Discord"}
        </button>
        <p>
          <a href="https://sudo-web.dbekinalkar.workers.dev/">
            Play on the public server
          </a>
        </p>
      </section>
    );
  }
  root.render(<Gate />);
}

export function mountActivityStatus(container: HTMLElement) {
  const root = createRoot(container);
  return {
    show(error?: string, retry = false) {
      root.render(
        <section className="directory-page">
          {error ? (
            <>
              <h1>SUDO in Discord</h1>
              <p>{error}</p>
              {retry && (
                <button type="button" onClick={() => location.reload()}>
                  Try again
                </button>
              )}
            </>
          ) : (
            <p role="status">Connecting to Discord…</p>
          )}
        </section>,
      );
    },
    unmount() {
      root.unmount();
    },
  };
}
