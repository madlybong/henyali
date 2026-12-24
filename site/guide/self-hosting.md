# Self-Host Henyali for Free (Personal, Teams & Organizations)

Henyali is **100% free and open source under Apache-2.0**. You can deploy it for yourself (2–3 PCs), your team, or your entire company with **zero license fees**.

Choose the setup that matches your workflow:

---

## Option A — Free Cloud Auth Broker (Deno Deploy + Neon Postgres, 0 Credit Card)

Ideal for individuals and teams who want 1-click **"Continue with Google"**, a linked device revocation portal (`/account`), and browser emergency unlock (`/vault`) — while keeping every encrypted vault strictly inside each user's own Google Drive.

1. **Create a free Neon Postgres DB** at [neon.tech](https://neon.tech/) (no credit card). Run migrations once:
   ```bash
   DATABASE_URL="postgres://..." cd apps/cloud-auth && deno task migrate
   ```
2. **Create a free Google Cloud OAuth 2.0 Web Client** (no billing account required):
   * Enable **Google Drive API**.
   * Add scopes: `openid`, `email`, `profile`, `https://www.googleapis.com/auth/drive.appdata`.
   * Redirect URI: `https://<your-project>.deno.dev/auth/google/callback`.
   * For personal/team use (up to 100 Gmail accounts), keep status in **Testing** and add your team's emails under Test Users — zero Google review required!
3. **Deploy `apps/cloud-auth/main.ts` to [Deno Deploy](https://dash.deno.com/)** (no credit card) with these environment variables:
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
4. **Connect `henyali-desktop.exe`:** Open **Settings → Advanced → Henyali Cloud Auth Server** and paste `https://<your-project>.deno.dev` (or bake it in at build time with `-DHENYALI_DEFAULT_CLOUD_AUTH_URL=...`).

> **Strict Invite-Only Default:** `ALLOW_PUBLIC_SIGNUP` defaults to `false`. Any Google account not listed in `ALLOWED_EMAILS` or `ALLOWED_DOMAINS` is rejected with `403 INVITE_ONLY` before creating any database record.

---

## Option B — Self-Hosted Linux Server (`henyali-server` on Debian / Ubuntu / Docker)

Ideal for organizations running their own Debian 12/13 or Ubuntu 22.04/24.04 server:

* Single-user zero-knowledge C++20 relay + static SPA server (`systemd`, `.deb` package, Nginx/Caddy TLS, and Dockerfile included in `packaging/`).
* See [`docs/DEPLOYMENT.md`](https://github.com/madlybong/henyali/blob/main/docs/DEPLOYMENT.md) for the step-by-step hardening guide.

---

## Option C — Serverless Desktop Only (BYO Google OAuth JSON)

No server at all! Create your own Desktop OAuth client in Google Cloud Console, download `client_secret_*.json`, and drag-and-drop it into **Settings → Advanced → Custom Google OAuth App**. It is encrypted immediately on your PC using Windows DPAPI.
