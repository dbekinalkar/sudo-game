# Discord accounts

## Enable sign-in

Create a Discord application in the [Discord Developer Portal](https://discord.com/developers/applications). Use separate applications for staging and production so credentials and OAuth grants are isolated. In **OAuth2 → Redirects**, register the exact callback for each environment.

| Environment | Redirect URL |
| --- | --- |
| Staging | `https://sudo-web-staging.dbekinalkar.workers.dev/api/v1/auth/discord/callback` |
| Production | `https://sudo-web.dbekinalkar.workers.dev/api/v1/auth/discord/callback` |
| Local development | `http://127.0.0.1:8787/api/v1/auth/discord/callback` |

Deploy the tested Discord build to staging before adding secrets. If a staging rollback left an older version active, publish the intended build from the [release runbook](RELEASE.md). Wrangler's `secret put` deploys a new version and requires the latest version to be active. [Cloudflare secret commands](https://developers.cloudflare.com/workers/configuration/secrets/#adding-secrets-to-your-project)

From `web/`, paste the Application ID, OAuth2 Client Secret, and registered URL into their respective prompts. Repeat for production after the staging verification, using the production values and omitting `--env staging`.

```sh
npx --no-install wrangler secret put DISCORD_CLIENT_ID --env staging
npx --no-install wrangler secret put DISCORD_CLIENT_SECRET --env staging
npx --no-install wrangler secret put DISCORD_REDIRECT_URI --env staging
```

For local development put those values in the ignored `web/.dev.vars` file. Use the same local origin for the callback, the browser, and Wrangler. The `Accounts` Durable Object is added by migration `v2` in each environment. The public environment accepts guest invites. Creating public rooms requires Discord OAuth configuration. Staging requires a Discord sign-in to open a room. The browser flow requests the `identify` scope and uses a server-side code exchange with PKCE and one-time state. [Discord OAuth2](https://docs.discord.com/developers/topics/oauth2)

## Approve staging testers

1. In Discord, turn on **User Settings → Advanced → Developer Mode**. Right-click each tester's profile and choose **Copy User ID**. Include your own ID. Use user IDs, which are numeric, rather than names or the OAuth Application ID.
2. From `web/`, run the command below and enter the complete comma-separated list at the prompt.

```sh
npx --no-install wrangler secret put STAGING_DISCORD_IDS --env staging
```

3. Deploy staging if the allowlist build is still pending. Sign in on staging as an approved tester and verify that an account outside the list cannot open a room. Rerun the same command with the full updated list to add or remove testers. Removal takes effect for active sessions on the next room request.

Staging requires this secret. An empty list blocks room access. The public environment ignores the staging allowlist. [Discord OAuth setup](#enable-sign-in)

## Link and recover seats

- Choose **Account → Sign in with Discord** from the home page or a room. On first use, Discord links to the current guest profile if it has no Discord account, or creates a new profile if needed. During a match, **Account** is in **Help**.
- A Discord account that has signed in before opens its existing profile. If you were using a different guest profile in that browser, sign out to return to it.
- On another device, open the same invite and choose **Account → Sign in with Discord**. Active rooms retain the seven-day expiry. Invite discovery across devices is outside this flow.
- **Sign out** revokes only the current account session. The browser can still use its existing guest cookie if present. Account sessions expire 30 days after issuance.
- Choose **Account → Refresh Discord profile** to reload your Discord username and avatar with the same account. SUDO uses Discord's default avatar when the account has no custom one.

The account store retains the Discord user ID, the username and avatar identifier returned at sign-in, the corresponding internal player ID, and expiring hashed session tokens. Discord access and refresh tokens are discarded after identity verification. Room storage continues to use internal player IDs and never receives Discord credentials or profile details. Signing out keeps the provider association. Invite holders can see seat names. Production and staging use separate account stores.

## Configure the staging Activity

1. In the staging Discord application’s **Activities → URL Mappings**, map `/` to `sudo-web-staging.dbekinalkar.workers.dev` and `/discord-cdn` to `cdn.discordapp.com`.
2. Under **Activities → Settings**, enable Activities. Use the default **Launch** command in a private Discord server. Use the same Discord application as staging browser OAuth.
3. Deploy the build to staging and add the staging application's bot token and Activity flag from `web/`. Enter the bot token at the first prompt and `true` at the second. Both are separate from the existing OAuth secrets.

```sh
npx --no-install wrangler secret put DISCORD_ACTIVITY_BOT_TOKEN --env staging
npx --no-install wrangler secret put DISCORD_ACTIVITY_ENABLED --env staging
```

Launch SUDO with an allowlisted tester. Open **My rooms** and verify that a browser-created room shows the same seat and Discord avatar inside Discord. Test sign-out and relaunch. The Worker verifies the OAuth profile and active instance membership before issuing a partitioned Activity session. The browser and Activity share the same internal player ID. The Activity SDK uses the access token for its handshake and SUDO stores only its own session credential. Automatic room creation and joining by Activity instance are tracked in the [Activity milestone](TODO.md#8-play-sudo-as-a-discord-activity). [Discord setup](https://docs.discord.com/developers/activities/building-an-activity) · [Proxy and cookies](https://docs.discord.com/developers/activities/development-guides/networking)

## Verify on staging

Run `node web/tests/discord.mjs` after installing the CI versions of Wrangler and Playwright and building the web assets. The test exercises the Worker, Durable Object persistence, and Chromium against a simulated Discord provider. Before enabling production, sign in on staging, claim a seat, and sign back in from a fresh browser using the same account. Verify that the profile picture appears, the seat recovers, and sign-out blocks access until the next sign-in.
