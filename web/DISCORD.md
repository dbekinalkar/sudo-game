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

For local development put those values in the ignored `web/.dev.vars` file. Use the same local origin for the callback, the browser, and Wrangler. The `Accounts` Durable Object is added by migration `v2` in each environment. Guest rooms continue to work while Discord configuration is absent. The browser flow requests the `identify` scope and uses a server-side code exchange with PKCE and one-time state. [Discord OAuth2](https://docs.discord.com/developers/topics/oauth2)

## Link and recover seats

- Choose **Account → Sign in with Discord** from the home page or a room. On first use, Discord links to the current guest profile if it has no Discord account, or creates a new profile if needed. During a match, **Account** is in **Help**.
- A Discord account that has signed in before opens its existing profile. If you were using a different guest profile in that browser, sign out to return to it.
- On another device, open the same invite and choose **Account → Sign in with Discord**. Active rooms retain the seven-day expiry. Invite discovery across devices is outside this flow.
- **Sign out** revokes only the current account session. The browser can still use its existing guest cookie if present. Account sessions expire 30 days after issuance.
- **Unlink Discord** revokes all account sessions and returns the current browser to the linked guest identity. If that browser already has a different guest identity, unlink from the original guest browser or a fresh browser. Existing guest cookies remain valid until their normal expiry.

The account store retains the Discord user ID, the username returned at sign-in, the corresponding internal player ID, and expiring hashed session tokens. Discord access and refresh tokens are discarded after identity verification. Room storage continues to use internal player IDs and never receives Discord credentials or profile details. Unlinking removes the provider association. Production and staging use separate account stores.

## Discord Activities foundation

The room API accepts the same internal player identity for guest and account credentials. The account store accepts a provider and a verified external ID. The Discord adapter handles code exchange and identifies the user through Discord. These boundaries let the existing game UI and room API serve a future Discord Activity.

An Activity integration will load the Embedded App SDK in the iframe, obtain an authorization code through the SDK, and send it to a dedicated server exchange endpoint. Have that endpoint issue an application session backed by the same account store. Validate the iframe proxy origin and browser storage behavior before enabling it. Keep Activity instance and channel identifiers as launch context. Seat access still requires the authenticated player's room membership. [How Discord Activities work](https://docs.discord.com/developers/activities/how-activities-work)

## Verify on staging

Run `node web/tests/discord.mjs` after installing the CI versions of Wrangler and Playwright and building the web assets. The test exercises the Worker, Durable Object persistence, and Chromium against a simulated Discord provider. Before enabling production, run a real staging sign-in from a guest match, open the invite in a fresh browser, compare the restored seat, then verify cancellation, sign-out, and unlinking.
