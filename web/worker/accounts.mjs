import { DurableObject } from "cloudflare:workers";

const minute = 60_000;
export const accountLifetime = 30 * 24 * 60 * minute;
export const attemptLifetime = 10 * minute;

// The subject is the existing room membership ID. Provider IDs and credentials
// stay here, so a future client can authenticate without changing room records.
export class Accounts extends DurableObject {
  constructor(ctx, env) {
    super(ctx, env);
    this.sql = ctx.storage.sql;
    this.sql.exec(`CREATE TABLE IF NOT EXISTS account_link (
      provider TEXT NOT NULL, external_id TEXT NOT NULL, subject TEXT NOT NULL,
      PRIMARY KEY (provider, external_id), UNIQUE (provider, subject)
    )`);
    this.sql.exec(`CREATE TABLE IF NOT EXISTS account_session (
      token_hash TEXT PRIMARY KEY, subject TEXT NOT NULL, expires INTEGER NOT NULL
    )`);
    this.sql.exec(`CREATE TABLE IF NOT EXISTS auth_attempt (
      state TEXT PRIMARY KEY, data TEXT NOT NULL, expires INTEGER NOT NULL
    )`);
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

  async scheduleCleanup(expires) {
    const next = await this.ctx.storage.getAlarm();
    if (next === null || expires < next)
      await this.ctx.storage.setAlarm(expires);
  }

  alarm() {
    return this.ctx.blockConcurrencyWhile(async () => {
      const now = Date.now();
      this.sql.exec("DELETE FROM auth_attempt WHERE expires <= ?", now);
      this.sql.exec("DELETE FROM account_session WHERE expires <= ?", now);
      const { next } = this.sql
        .exec(
          `SELECT MIN(expires) AS next FROM (
        SELECT MIN(expires) AS expires FROM auth_attempt UNION ALL
        SELECT MIN(expires) AS expires FROM account_session
      )`,
        )
        .one();
      if (next !== null) await this.ctx.storage.setAlarm(next);
    });
  }

  begin(state, attempt) {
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

  consume(state, guest) {
    const row = this.sql
      .exec(
        "SELECT data FROM auth_attempt WHERE state = ? AND expires > ?",
        state,
        Date.now(),
      )
      .toArray()[0];
    if (!row) return null;
    const attempt = JSON.parse(row.data);
    if (attempt.guest !== guest) return null;
    this.sql.exec("DELETE FROM auth_attempt WHERE state = ?", state);
    return attempt;
  }

  resolve(tokenHash) {
    return (
      this.sql
        .exec(
          "SELECT subject FROM account_session WHERE token_hash = ? AND expires > ?",
          tokenHash,
          Date.now(),
        )
        .toArray()[0]?.subject ?? null
    );
  }

  linked(provider, subject) {
    return (
      this.sql
        .exec(
          "SELECT 1 FROM account_link WHERE provider = ? AND subject = ?",
          provider,
          subject,
        )
        .toArray().length > 0
    );
  }

  complete(provider, externalId, mode, guest, tokenHash) {
    return this.ctx.blockConcurrencyWhile(async () => {
      const linked = this.sql
        .exec(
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
      const attachGuest = !linked && Boolean(guest) && !guestLinked;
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

  signOut(tokenHash) {
    this.sql.exec(
      "DELETE FROM account_session WHERE token_hash = ?",
      tokenHash,
    );
  }

  unlink(provider, tokenHash, guest) {
    const subject = this.resolve(tokenHash);
    if (!subject || !this.linked(provider, subject)) return null;
    if (guest && guest !== subject) return "conflict";
    this.ctx.storage.transactionSync(() => {
      this.sql.exec(
        "DELETE FROM account_link WHERE provider = ? AND subject = ?",
        provider,
        subject,
      );
      this.sql.exec("DELETE FROM account_session WHERE subject = ?", subject);
    });
    return subject;
  }
}
