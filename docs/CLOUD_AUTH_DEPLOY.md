# Henyali Cloud Auth & Security Broker Deployment Guide (Zero Credit Card)

This guide deploys **Henyali's central Security & OAuth Broker** (`apps/cloud-auth`) for **\$0/month with zero credit card required** using:

* **Deno Deploy** — Free tier (1M requests/mo, 20 GB egress/mo, up to 5 custom domains, no non-commercial restriction).
* **Neon Postgres** — Free tier (1 GB standard PostgreSQL, 100 CU-hours/mo, scales to zero, zero 7-day auto-pause lock).
* **Google Cloud OAuth 2.0** — Free (\$0, no billing account or credit card required).

> **Zero-Knowledge Guarantee:** Your server never receives or stores Vault Passphrases, Emergency Recovery Keys, DEKs, plaintext secrets, or `vault.v1.enc` bytes. Encrypted vaults stay **100% inside each user's own Google Drive `appDataFolder`**.

---

## Step 1: Create Your Free Neon Postgres Database (No Card)

1. Sign up at [neon.tech](https://neon.tech/) (free tier, no credit card).
2. Create a new project named `henyali-auth`.
3. Copy your pooled PostgreSQL **Connection String** (`DATABASE_URL`).
4. Apply the schema once from your machine:
   ```powershell
   $env:DATABASE_URL="postgres://user:pass@ep-xxxx.neon.tech/neondb?sslmode=require"
   cd apps/cloud-auth
   deno task migrate
   ```

---

## Step 2: Create a Free Google Cloud OAuth 2.0 Web Client (No Card)

> Do **not** activate billing or add a credit card — OAuth credentials are 100% free.

1. Go to [Google Cloud Console](https://console.cloud.google.com/) and create a new project: **Henyali**.
2. Open **Google Auth Platform** (or **APIs & Services → OAuth consent screen**):
   * User Type: **External**.
   * App Name: `Henyali`, Support Email: your email.
   * Scopes: add `openid`, `email`, `profile`, and `https://www.googleapis.com/auth/drive.appdata`.
   * While using `*.deno.dev` (before attaching a custom domain), leave publishing status as **Testing** and add up to **100 Test Users** by Gmail address.
3. Open **APIs & Services → Library** and enable **Google Drive API** (free).
4. Open **Clients / Credentials → + Create Client → OAuth client ID**:
   * Application type: **Web application**.
   * Authorized JavaScript origins: `https://<your-project>.deno.dev` (and `http://127.0.0.1:8787` for local testing).
   * Authorized redirect URIs:
     * `https://<your-project>.deno.dev/auth/google/callback`
     * `http://127.0.0.1:8787/auth/google/callback`
5. Save your **Client ID** and **Client Secret**.

---

## Step 3: Deploy `apps/cloud-auth` to Deno Deploy (No Card)

1. Generate two random 32-byte keys locally:
   ```powershell
   deno eval "console.log(btoa(String.fromCharCode(...crypto.getRandomValues(new Uint8Array(32)))).replaceAll('+','-').replaceAll('/','_').replace(/=+$/,''))"
   ```
   Run twice — once for `TOKEN_ENCRYPTION_KEY`, once for `SESSION_SIGNING_SECRET`.
2. Build the Vue 3 SPA so Deno Deploy can serve `/account` and `/vault`:
   ```powershell
   cd web
   pnpm build
   ```
3. Push your repository to GitHub (make sure `.env` and secrets are NOT committed!).
4. Sign up at [dash.deno.com](https://dash.deno.com/) (free, no credit card).
5. Create a project linked to your GitHub repo:
   * Root / Entrypoint: `apps/cloud-auth/main.ts`
   * Add these **Environment Variables**:
     * `APP_BASE_URL` = `https://<your-project>.deno.dev`
     * `DATABASE_URL` = your Neon Postgres connection string
     * `GOOGLE_CLIENT_ID` = from Step 2
     * `GOOGLE_CLIENT_SECRET` = from Step 2
     * `TOKEN_ENCRYPTION_KEY` = random 32-byte base64url key
     * `SESSION_SIGNING_SECRET` = random 32-byte base64url key
     * `WEB_DIST_DIR` = `../../web/dist`
6. Verify deployment:
   * `https://<your-project>.deno.dev/healthz` → `{"ok":true,"service":"henyali-cloud-auth"}`
   * `https://<your-project>.deno.dev/` → Public Homepage
   * `https://<your-project>.deno.dev/privacy` → Privacy Policy
   * `https://<your-project>.deno.dev/account` → Security Account Portal
   * `https://<your-project>.deno.dev/vault` → Zero-Knowledge Emergency Web Vault

---

## Step 4: Build `henyali-desktop.exe` Connected to Your Broker

Pass `-DHENYALI_DEFAULT_CLOUD_AUTH_URL` at CMake configure time (the desktop binary contains **zero** `GOOGLE_CLIENT_SECRET`!):

```cmd
cmake -B build/windows-msvc-release -DHENYALI_DEFAULT_CLOUD_AUTH_URL="https://<your-project>.deno.dev"
```

Users who download `henyali-desktop.exe` can now simply click **Continue with Google** — no Google Cloud setup required! Users can also override this URL under **Settings → Advanced → Henyali Cloud Auth Server**.

---

## Step 5: Going Public Beyond 100 Users (Google Sensitive Scope Verification Checklist)

Because `https://www.googleapis.com/auth/drive.appdata` is classified by Google as a **Sensitive scope** (free review — no paid CASA audit required), complete this once you attach a custom domain:

1. **Attach Custom Domain to Deno Deploy:** Add e.g. `henyali.app` under Deno Deploy → Settings → Domains (up to 5 custom domains free).
2. **Verify Ownership in Google Search Console:** Verify `henyali.app` via DNS TXT record using the same Google account as your Cloud Console project.
3. **Flip 1 Env Var + OAuth Redirect URI:**
   * Update `APP_BASE_URL` on Deno Deploy to `https://henyali.app`.
   * Add `https://henyali.app/auth/google/callback` and `https://henyali.app` to your Google OAuth Web Client.
   * Update **Authorized domains**, **Application homepage** (`https://henyali.app`), **Privacy Policy** (`https://henyali.app/privacy`), and **Terms** (`https://henyali.app/terms`) in Google Auth Platform.
4. **Submit OAuth Verification Center Review (`drive.appdata`):**
   * **Justification text:**
     > "Henyali is a zero-knowledge encrypted note and credential vault. It requests `https://www.googleapis.com/auth/drive.appdata` strictly to save, read, and rotate its own client-side encrypted backup files (`vault.v1.enc` and `vault.v1.prev.enc`) in the user's hidden application data folder. Henyali never accesses any other files in the user's Google Drive and never receives decryption keys or plaintext."
   * **Unlisted YouTube demo video script (60–90 seconds):**
     1. Start on `https://henyali.app` homepage.
     2. Click **Continue with Google** and show the full browser address bar + OAuth consent screen displaying `Henyali` and `drive.appdata`.
     3. Approve access → land on `/account` showing the linked device.
     4. Open `/vault` (or `henyali-desktop.exe`), create a vault, save a sample non-secret page, show **Synced with Drive** status in the sidebar popover.
     5. Refresh/open `/vault` in another tab and unlock the synced encrypted vault.
5. Once approved, click **Publish App** — unlimited public users and long-lived refresh tokens are enabled at \$0!

---

## Step 6: Migrating to a Commercial Host Later

When you are ready to move to a dedicated VPS or commercial cloud:

1. Export Neon Postgres with standard tooling:
   ```bash
   pg_dump "$DATABASE_URL" -Fc -f henyali_auth.dump
   pg_restore -d "$NEW_COMMERCIAL_POSTGRES_URL" henyali_auth.dump
   ```
2. Build & run the portable container:
   ```bash
   docker build -f apps/cloud-auth/Dockerfile -t henyali-cloud-auth:latest .
   docker run -p 8080:8080 --env-file .env henyali-cloud-auth:latest
   ```
3. Point DNS at the new host — desktop users keep working with zero re-installation or vault migration.
