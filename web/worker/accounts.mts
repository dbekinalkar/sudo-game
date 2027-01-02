import { DurableObject } from "cloudflare:workers";
import type { AccountProfile, AuthAttempt, WorkerEnv } from "./env.mts";

const minute = 60_000;
export const accountLifetime = 30 * 24 * 60 * minute;
export const attemptLifetime = 10 * minute;

// The subject is the existing room membership ID. Provider IDs and credentials
// stay here, so a future client can authenticate without changing room records.
export class Accounts extends DurableObject<WorkerEnv> {
  private readonly sql: SqlStorage;

  constructor(ctx: DurableObjectState, env: WorkerEnv) {
    super(ctx, env);
    this.sql = ctx.storage.sql;
    this.sql.exec(`CREATE TABLE IF NOT EXISTS account_link (
      provider TEXT NOT NULL, external_id TEXT NOT NULL, subject TEXT NOT NULL,
      PRIMARY KEY (provider, external_id), UNIQUE (provider, subject)
    )`);
    this.sql.exec(`CREATE TABLE IF NOT EXISTS account_profile (
      provider TEXT NOT NULL, subject TEXT NOT NULL, username TEXT NOT NULL,
      PRIMARY KEY (provider, subject)
    )`);
    this.sql.exec(`CREATE TABLE IF NOT EXISTS account_avatar (
      provider TEXT NOT NULL, subject TEXT NOT NULL, hash TEXT NOT NULL,
      PRIMARY KEY (provider, subject)
    )`);
    this.sql.exec(`CREATE TABLE IF NOT EXISTS account_session (
      token_hash TEXT PRIMARY KEY, subject TEXT NOT NULL, expires INTEGER NOT NULL
    )`);
    this.sql.exec(`CREATE TABLE IF NOT EXISTS auth_attempt (
      state TEXT PRIMARY KEY, data TEXT NOT NULL, expires INTEGER NOT NULL
    )`);
    this.sql.exec(`CREATE TABLE IF NOT EXISTS room_membership (
      subject TEXT NOT NULL, room TEXT NOT NULL, expires INTEGER NOT NULL,
      PRIMARY KEY (subject, room)
    )`);
    this.sql.exec(`CREATE TABLE IF NOT EXISTS activity_room (
      application TEXT NOT NULL, instance TEXT NOT NULL,
      room TEXT NOT NULL UNIQUE, expires INTEGER NOT NULL,
      PRIMARY KEY (application, instance)
    )`);
    this.sql.exec(
      "CREATE INDEX IF NOT EXISTS activity_room_expiry ON activity_room (expires)",
    );
    this.sql.exec(
      "CREATE INDEX IF NOT EXISTS membership_expiry ON room_membership (expires)",
    );
    this.sql.exec(
      "CREATE INDEX IF NOT EXISTS session_subject ON account_session (subject)",
    );
    this.sql.exec(
      "CREATE INDEX IF NOT EXISTS session_expiry ON account_session (expires)",
    );
    this.sql.exec(
      "CREATE INDEX IF NOT EXISTS attempt_expiry ON auth_attempt (expires)",
    );
  }

  async scheduleCleanup(expires: number) {
    const next = await this.ctx.storage.getAlarm();
    if (next === null || expires < next)
      await this.ctx.storage.setAlarm(expires);
  }

  alarm() {
    return this.ctx.blockConcurrencyWhile(async () => {
      const now = Date.now();
      this.sql.exec("DELETE FROM auth_attempt WHERE expires <= ?", now);
      this.sql.exec("DELETE FROM account_session WHERE expires <= ?", now);
      this.sql.exec("DELETE FROM room_membership WHERE expires <= ?", now);
      this.sql.exec("DELETE FROM activity_room WHERE expires <= ?", now);
      const { next } = this.sql
        .exec<{ next: number | null }>(
          `SELECT MIN(expires) AS next FROM (
        SELECT MIN(expires) AS expires FROM auth_attempt UNION ALL
        SELECT MIN(expires) AS expires FROM account_session UNION ALL
        SELECT MIN(expires) AS expires FROM room_membership UNION ALL
        SELECT MIN(expires) AS expires FROM activity_room
      )`,
        )
        .one();
      if (next !== null) await this.ctx.storage.setAlarm(next);
    });
  }

  bindActivityRoom(application: string, instance: string, candidate: string, lifetime: number) {
    return this.ctx.blockConcurrencyWhile(async () => {
      const now = Date.now();
      const existing = this.activityRoom(application, instance, now);
      if (existing) return existing;
      const expires = now + lifetime;
      await this.scheduleCleanup(expires);
      this.sql.exec(
        "INSERT OR REPLACE INTO activity_room VALUES (?, ?, ?, ?)",
        application,
        instance,
        candidate,
        expires,
      );
      return { room: candidate, expires };
    });
  }

  activityRoom(application: string, instance: string, now = Date.now()) {
    return this.sql
      .exec<{ room: string; expires: number }>(
        "SELECT room, expires FROM activity_room WHERE application = ? AND instance = ? AND expires > ?",
        application,
        instance,
        now,
      )
      .toArray()[0] ?? null;
  }

  activityInstance(application: string, room: string) {
    return this.sql
      .exec<{ instance: string }>(
        "SELECT instance FROM activity_room WHERE application = ? AND room = ? AND expires > ?",
        application,
        room,
        Date.now(),
      )
      .toArray()[0]?.instance ?? null;
  }

  begin(state: string, attempt: AuthAttempt) {
    return this.ctx.blockConcurrencyWhile(async () => {
      const expires = Date.now() + attemptLifetime;
      await this.scheduleCleanup(expires);
      this.sql.exec(
        "INSERT INTO auth_attempt VALUES (?, ?, ?)",
        state,
        JSON.stringify(attempt),
        expires,
      );
    });
  }

  consume(state: string, guest: string | null) {
    const row = this.sql
      .exec<{ data: string }>(
        "SELECT data FROM auth_attempt WHERE state = ? AND expires > ?",
        state,
        Date.now(),
      )
      .toArray()[0];
    if (!row) return null;
    const attempt: AuthAttempt = JSON.parse(row.data);
    if (attempt.guest !== guest) return null;
    this.sql.exec("DELETE FROM auth_attempt WHERE state = ?", state);
    return attempt;
  }

  session(tokenHash: string) {
    return this.sql
      .exec<{ subject: string; expires: number }>(
        "SELECT subject, expires FROM account_session WHERE token_hash = ? AND expires > ?",
        tokenHash,
        Date.now(),
      )
      .toArray()[0] ?? null;
  }

  resolve(tokenHash: string) {
    return this.session(tokenHash)?.subject ?? null;
  }

  linked(provider: string, subject: string) {
    return (
      this.sql
        .exec<{ external_id: string }>(
          "SELECT external_id FROM account_link WHERE provider = ? AND subject = ?",
          provider,
          subject,
        )
        .toArray()[0]?.external_id ?? null
    );
  }

  profile(provider: string, subject: string) {
    return (
      this.sql
        .exec<AccountProfile>(
          `SELECT account_link.external_id AS id, account_profile.username, account_avatar.hash AS avatar
       FROM account_link LEFT JOIN account_profile USING (provider, subject)
       LEFT JOIN account_avatar USING (provider, subject)
       WHERE provider = ? AND subject = ?`,
          provider,
          subject,
        )
        .toArray()[0] ?? null
    );
  }

  seatNames(subjects: string[]) {
    return this.sql
      .exec<{ subject: string; username: string }>(
        `SELECT subject, username FROM account_profile
       WHERE provider = 'discord' AND subject IN (${subjects.map(() => "?").join(",")})`,
        ...subjects,
      )
      .toArray();
  }

  chatSeats(subjects: string[]) {
    return this.sql.exec<{ subject: string; id: string; username: string | null; avatar: string | null }>(
      `SELECT account_link.subject, external_id AS id, username, hash AS avatar
       FROM account_link LEFT JOIN account_profile USING (provider, subject)
       LEFT JOIN account_avatar USING (provider, subject)
       WHERE provider = 'discord' AND subject IN (${subjects.map(() => "?").join(",")})`,
      ...subjects,
    ).toArray();
  }

  rememberRoom(subject: string, room: string, expires: number) {
    return this.ctx.blockConcurrencyWhile(async () => {
      if (expires <= Date.now()) return;
      if (
        this.sql
          .exec(
            "SELECT 1 FROM room_membership WHERE subject = ? AND room = ?",
            subject,
            room,
          )
          .toArray().length
      )
        return;
      await this.scheduleCleanup(expires);
      this.sql.exec(
        "INSERT OR IGNORE INTO room_membership VALUES (?, ?, ?)",
        subject,
        room,
        expires,
      );
    });
  }

  rooms(subject: string, after: string) {
    return this.sql
      .exec<{ room: string }>(
        "SELECT room FROM room_membership WHERE subject = ? AND room > ? AND expires > ? ORDER BY room LIMIT 13",
        subject,
        after,
        Date.now(),
      )
      .toArray()
      .map(({ room }) => room);
  }

  complete(provider: string, externalId: string, mode: AuthAttempt["mode"], guest: string | null, tokenHash: string, username: string | null, avatar: string | null) {
    return this.ctx.blockConcurrencyWhile(async () => {
      const linked = this.sql
        .exec<{ subject: string }>(
          "SELECT subject FROM account_link WHERE provider = ? AND external_id = ?",
          provider,
          externalId,
        )
        .toArray()[0]?.subject;
      const guestLinked = guest ? this.linked(provider, guest) : false;
      if (
        mode === "link" &&
        ((linked && linked !== guest) || (!linked && guestLinked))
      )
        return "conflict";
      const expires = Date.now() + accountLifetime;
      const attachGuest = !linked && guest && !guestLinked;
      const subject =
        linked ??
        (attachGuest ? guest : crypto.randomUUID().replaceAll("-", ""));
      await this.scheduleCleanup(expires);
      this.ctx.storage.transactionSync(() => {
        if (!linked)
          this.sql.exec(
            "INSERT INTO account_link VALUES (?, ?, ?)",
            provider,
            externalId,
            subject,
          );
        this.saveProfile(provider, subject, username, avatar);
        this.sql.exec(
          "INSERT INTO account_session VALUES (?, ?, ?)",
          tokenHash,
          subject,
          expires,
        );
      });
      return attachGuest ? "linked" : "signed-in";
    });
  }

  saveProfile(provider: string, subject: string, username: string | null, avatar: string | null) {
    if (username)
      this.sql.exec(
        "INSERT OR REPLACE INTO account_profile VALUES (?, ?, ?)",
        provider,
        subject,
        username,
      );
    if (avatar)
      this.sql.exec(
        "INSERT OR REPLACE INTO account_avatar VALUES (?, ?, ?)",
        provider,
        subject,
        avatar,
      );
    else if (avatar === null)
      this.sql.exec(
        "DELETE FROM account_avatar WHERE provider = ? AND subject = ?",
        provider,
        subject,
      );
  }

  refreshProfile(provider: string, tokenHash: string | null, { id, username, avatar }: AccountProfile) {
    const subject = tokenHash ? this.resolve(tokenHash) : null;
    if (!subject) return "expired";
    if (this.linked(provider, subject) !== id) return "profile-mismatch";
    this.ctx.storage.transactionSync(() =>
      this.saveProfile(provider, subject, username, avatar),
    );
    return "profile-updated";
  }

  signOut(tokenHash: string) {
    this.sql.exec(
      "DELETE FROM account_session WHERE token_hash = ?",
      tokenHash,
    );
  }
}
