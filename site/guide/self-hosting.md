# Self-Host for Free

Henyali is open source under **Apache-2.0**. You can run it personally across multiple PCs, for a small team, or inside an organization with zero license fees.

## Option A: Free Cloud Auth Broker (Deno Deploy and Neon Postgres)

Best for individuals and teams who want one-click Google sign-in, device revocation (`/account`), and browser recovery (`/vault`) while keeping every encrypted vault inside each user's Google Drive. Neither Deno Deploy nor Neon Postgres requires a credit card for free tiers.

1. **Create a Neon Postgres database** at [neon.tech](https://neon.tech/) and run the schema migration once:

   ```bash
   DATABASE_URL="postgres://..." cd apps/cloud-auth && deno task migrate
   ```

2. **Create a Google Cloud OAuth 2.0 Web Client** (no billing account required):
   * Enable the **Google Drive API**.
   * Add scopes: `openid`, `email`, `profile`, and `https://www.googleapis.com/auth/drive.appdata`.
   * Set redirect URI to `https://<your-project>.deno.dev/auth/google/callback`.
   * For personal or team deployments (up to 100 Google accounts), leave the app in **Testing** status and list your users under Test Users. No Google verification review is required in Testing mode. Because `drive.appdata` is classified as a Sensitive scope rather than a Restricted scope, public verification also avoids paid CASA audits.

3. **Deploy `apps/cloud-auth/main.ts` to [Deno Deploy](https://dash.deno.com/)** with these environment variables:

   ```env
   APP_BASE_URL=https://<your-project>.deno.dev
   DATABASE_URL=postgres://...
   GOOGLE_CLIENT_ID=...
   GOOGLE_CLIENT_SECRET=...
   TOKEN_ENCRYPTION_KEY=<32-byte base64url>
   SESSION_SIGNING_SECRET=<32-byte base64url>
   ALLOW_PUBLIC_SIGNUP=false
   ALLOWED_EMAILS=you@gmail.com,teammate@company.com
   ALLOWED_DOMAINS=
   ```

4. **Point `henyali-desktop.exe` at your broker:** Open **Settings -> Advanced -> Henyali Cloud Auth Server** and enter `https://<your-project>.deno.dev` (or compile it in with `-DHENYALI_DEFAULT_CLOUD_AUTH_URL=...`).

::: tip Invite-Only by Default
`ALLOW_PUBLIC_SIGNUP` defaults to `false`. Any Google account missing from `ALLOWED_EMAILS` or `ALLOWED_DOMAINS` is rejected with `403 INVITE_ONLY` before any database record is created.
:::

## Option B: Native Linux Server (`henyali-server` on Debian, Ubuntu, or Docker)

Best for organizations hosting directly on internal Debian or Ubuntu servers:

* Standalone **627 KB** C++20 relay and static SPA server (`systemd` unit, `.deb` packaging, Nginx/Caddy TLS examples, and `Dockerfile` in `packaging/`).
* Follow [`docs/DEPLOYMENT.md`](https://github.com/madlybong/henyali/blob/main/docs/DEPLOYMENT.md) for deployment and reverse-proxy configuration.

## Option C: Serverless Desktop Only (Bring Your Own OAuth JSON)

No server required. Create a Desktop OAuth client in Google Cloud Console, download `client_secret_*.json`, and import it under **Settings -> Advanced -> Custom Google OAuth App**. The file is encrypted immediately using Windows DPAPI.
