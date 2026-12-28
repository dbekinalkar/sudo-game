# Discord accounts

## Enable sign-in

If browser sign-in already works on staging, skip to [Configure the staging Activity](#configure-the-staging-activity). The Activity uses the same staging Discord application.

- [ ] Open **Applications** and select the existing app for this environment. For a fresh environment, choose **New Application**. Use separate staging and production apps. [Discord Developer Portal](https://discord.com/developers/applications)
- [ ] Open **General Information → Application ID** and click **Copy**. Use that number for `DISCORD_CLIENT_ID`.
- [ ] Open **OAuth2 → Client Secret**. Use the existing secret if you have it saved. If you need a new one, use **Reset Secret** and update the matching Worker immediately, since a reset invalidates the old secret. Use this value for `DISCORD_CLIENT_SECRET`.
- [ ] In **OAuth2 → Redirects**, click **Add Redirect**, paste the exact callback URL below, and save. Use that same URL as `DISCORD_REDIRECT_URI`. Paste the callback itself, without an OAuth authorization URL or URL encoding.

| Environment | Redirect URL |
| --- | --- |
| Staging | `https://sudo-web-staging.dbekinalkar.workers.dev/api/v1/auth/discord/callback` |
| Production | `https://sudo-web.dbekinalkar.workers.dev/api/v1/auth/discord/callback` |
| Local development | `http://127.0.0.1:8787/api/v1/auth/discord/callback` |

- [ ] Deploy the tested Worker before adding secrets. From `web/`, run these commands individually and paste the matching value at each masked prompt. Use production values and omit `--env staging` when configuring production after staging passes. [Release runbook](RELEASE.md) · [Cloudflare secret commands](https://developers.cloudflare.com/workers/configuration/secrets/#adding-secrets-to-your-project)

```sh
npx --no-install wrangler secret put DISCORD_CLIENT_ID --env staging
npx --no-install wrangler secret put DISCORD_CLIENT_SECRET --env staging
npx --no-install wrangler secret put DISCORD_REDIRECT_URI --env staging
```

- [ ] Open the staging site and choose **Account → Sign in with Discord**. Confirm that you return to SUDO and see your Discord profile.

For local development put those values in the ignored `web/.dev.vars` file. Use the same local origin for the callback, the browser, and Wrangler. The `Accounts` Durable Object is added by migration `v2` in each environment. The public environment accepts guest invites. Creating public rooms requires Discord OAuth configuration. Staging requires a Discord sign-in to open a room. The browser flow requests the `identify` scope and uses a server-side code exchange with PKCE and one-time state. [Discord OAuth2](https://docs.discord.com/developers/topics/oauth2)

## Approve staging testers

- [ ] In Discord desktop, enable **User Settings → Advanced → Developer Mode**. Right-click each tester’s profile and choose **Copy User ID**. Include your own ID.
- [ ] From `web/`, run the command below and enter the complete comma-separated list of Discord user IDs at the prompt. Each update replaces the previous list.

```sh
npx --no-install wrangler secret put STAGING_DISCORD_IDS --env staging
```

- [ ] Sign in on staging as an approved tester and verify that an account outside the list cannot open a room. Removal takes effect on the next room request.

Staging requires this secret. An empty list blocks room access. The public environment ignores the staging allowlist. [Discord OAuth setup](#enable-sign-in)

## Link and recover seats

- Choose **Account → Sign in with Discord** from the home page or a room. On first use, Discord links to the current guest profile if it has no Discord account, or creates a new profile if needed. During a match, **Account** is in **Help**.
- A Discord account that has signed in before opens its existing profile. If you were using a different guest profile in that browser, sign out to return to it.
- On another device, open the same invite and choose **Account → Sign in with Discord**. Active rooms retain the seven-day expiry. Invite discovery across devices is outside this flow.
- **Sign out** revokes only the current account session. The browser can still use its existing guest cookie if present. Account sessions expire 30 days after issuance.
- Choose **Account → Refresh Discord profile** to reload your Discord username and avatar with the same account. SUDO uses Discord's default avatar when the account has no custom one.

The account store retains the Discord user ID, the username and avatar identifier returned at sign-in, the corresponding internal player ID, and expiring hashed session tokens. Discord access and refresh tokens are discarded after identity verification. Room storage continues to use internal player IDs and never receives Discord credentials or profile details. Signing out keeps the provider association. Invite holders can see seat names. Production and staging use separate account stores.

## Configure the staging Activity

### 1. Set up the Discord application and testers

- [ ] Open **Applications → your existing staging app**. Check **General Information → Application ID** against the app used for staging browser sign-in. [Discord Developer Portal](https://discord.com/developers/applications)
- [ ] Open **Activities → Settings**, enable **Enable Activities**, and save. Discord creates the default **Launch** command. [Discord Activity setup](https://docs.discord.com/developers/activities/building-an-activity#step-4-running-your-app-in-discord)
- [ ] Open **Activities → URL Mappings**, add the two rows below, and save. Enter the target hostnames as shown, without `https://`.

  | Prefix | Target |
  | --- | --- |
  | `/` | `sudo-web-staging.dbekinalkar.workers.dev` |
  | `/discord-cdn` | `cdn.discordapp.com` |

- [ ] Pick a private Discord server with fewer than 25 members. In the staging app’s **App Testers** tab, invite each tester by Discord username and have them accept the email invitation. [Discord’s private Activity instructions](https://support-dev.discord.com/hc/en-us/articles/21204493235991-How-Can-Users-Discover-and-Play-My-Activity)
- [ ] Have each tester open **User Settings → Advanced** in Discord desktop, enable **Developer Mode** and **Application Test Mode**, enter the staging **Application ID**, and click **Activate**. Add those same accounts to the [SUDO staging allowlist](#approve-staging-testers). The Portal invitation lets them find the Activity. The Worker allowlist lets them play.

### 2. Add the bot token and enable the Worker

- [ ] From the repository’s `web/` directory, run `npx --no-install wrangler whoami` and confirm you are signed into the account that hosts `sudo-web-staging`. Run `npx --no-install wrangler deployments status --env staging` to check the active deployment. The Activity build was deployed in commit `c118172`. [Release runbook](RELEASE.md)
- [ ] In that same staging Discord app, open **Bot → Token**. If you already have the bot token saved, use it. Otherwise click **Reset Token**, finish Discord’s confirmation, and copy the generated token when it appears. A reset invalidates the previous bot token. This value is separate from the **OAuth2 Client Secret**. [Discord credential instructions](https://docs.discord.com/developers/quick-start/getting-started#fetching-your-credentials)
- [ ] Run this from `web/`. Paste the bot token at the masked prompt. Keep it out of chat, Git, and shell command arguments.

```sh
npx --no-install wrangler secret put DISCORD_ACTIVITY_BOT_TOKEN --env staging
```

- [ ] Run the next command and type `true` at the prompt. This flag is a SUDO setting.

```sh
npx --no-install wrangler secret put DISCORD_ACTIVITY_ENABLED --env staging
```

- [ ] Run `npx --no-install wrangler secret list --env staging` and check that both names are listed. If Wrangler says the **latest version isn’t currently deployed**, deploy the intended tested Activity build from the release runbook and retry the saved commands. [Release runbook](RELEASE.md) · [Cloudflare secret commands](https://developers.cloudflare.com/workers/configuration/secrets/#adding-secrets-to-your-project)

### Playtest inside Discord

- [ ] In the test server’s voice channel, open Discord’s **App Launcher** using the rocket icon. Search for the staging app and launch it. In **My rooms**, choose **Open Activity room**. The first player to open it hosts a four-seat lobby and can change setup before starting.
- [ ] Choose **Invite in Discord**. Each tester joins that running Activity, chooses **Open Activity room**, claims a seat, and marks ready. If needed, use **Copy room code** and have a teammate enter it in the staging browser app after signing in.
- [ ] Start a four-player match. Check the board, action panel, hand, and log at normal and narrow widths on Discord desktop and web. Finish setup, resolve a turn response, then continue to victory or turn 20.
- [ ] Rejoin after everyone closes the Activity. Discord creates a new instance, so use **My rooms** to reopen the previous match. Confirm the same seat, hand, and log also appear in a browser signed into the same Discord account.
- [ ] Check that profile pictures appear and sign-out ends access. Have an approved Discord App Tester whose ID is outside the Worker allowlist try to enter a room. SUDO should reject them.

For automated deployment, `CLOUDFLARE_API_TOKEN` belongs in the GitHub **staging** environment. It authorizes GitHub Actions to deploy the Worker. The manual Wrangler setup above uses your local Cloudflare login. [Release runbook](RELEASE.md#environments)

The Worker verifies the OAuth profile before issuing its partitioned Activity session. It checks Discord instance membership before opening the shared room and when an Activity player claims a seat. The existing SQLite stores retain the instance-to-room binding and each player’s room membership until expiry. The Activity SDK uses the Discord access token for its handshake. SUDO stores its own session credential. [Discord setup](https://docs.discord.com/developers/activities/building-an-activity) · [Proxy and cookies](https://docs.discord.com/developers/activities/development-guides/networking) · [Instance membership](https://docs.discord.com/developers/activities/development-guides/multiplayer-experience)

Use the [release runbook](RELEASE.md) to promote the tested build. Enable Activities and configure the corresponding URL mappings and credentials in the separate production Discord app. Keep the Activity private while testing production launch. To disable the Activity Worker routes, set `DISCORD_ACTIVITY_ENABLED` to `false`. Existing room records remain available through browser sign-in. Enable public discovery after both environments pass. [Discord discovery](https://docs.discord.com/developers/discovery/enabling-discovery)

## Verify on staging

Run `node web/tests/discord.mjs` after installing the CI versions of Wrangler and Playwright and building the web assets. The test exercises the Worker, Durable Object persistence, and Chromium against a simulated Discord provider. Before enabling production, sign in on staging, claim a seat, and sign back in from a fresh browser using the same account. Verify that the profile picture appears, the seat recovers, and sign-out blocks access until the next sign-in.
