import { Hono } from 'hono'
import type { CloudAuthConfig } from '../config.ts'

function layout(title: string, body: string, appBaseUrl: string): string {
  return `<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1" />
  <title>${title} — Henyali</title>
  <style>
    :root {
      --bg: #111317; --panel: #181b21; --elev: #1f232b; --border: #2c313c;
      --text: #eceef2; --muted: #9aa3b2; --accent: #3ecf8e; --accent-ink: #071b12;
    }
    @media (prefers-color-scheme: light) {
      :root {
        --bg: #faf9f7; --panel: #ffffff; --elev: #f3f1ec; --border: #dfd9cf;
        --text: #18181b; --muted: #5b5e66; --accent: #189865; --accent-ink: #ffffff;
      }
    }
    * { box-sizing: border-box; }
    body {
      margin: 0; font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", system-ui, sans-serif;
      background: var(--bg); color: var(--text); line-height: 1.65;
    }
    a { color: var(--accent); text-decoration: none; }
    a:hover { text-decoration: underline; }
    header, main, footer { max-width: 920px; margin: 0 auto; padding: 24px; }
    header { display: flex; align-items: center; justify-content: space-between; gap: 16px; border-bottom: 1px solid var(--border); }
    .brand { display: flex; align-items: center; gap: 10px; font-weight: 700; font-size: 16px; color: var(--text); }
    .badge { width: 28px; height: 28px; border-radius: 8px; background: color-mix(in srgb, var(--accent) 18%, transparent); color: var(--accent); display: grid; place-items: center; font-weight: 800; font-size: 14px; }
    nav { display: flex; gap: 18px; font-size: 13px; color: var(--muted); }
    nav a { color: var(--muted); }
    .hero { padding: 48px 0 32px; }
    h1 { font-size: clamp(28px, 4.5vw, 42px); line-height: 1.15; letter-spacing: -0.02em; margin: 0 0 16px; }
    .lead { font-size: 17px; color: var(--muted); max-width: 640px; margin: 0 0 28px; }
    .actions { display: flex; flex-wrap: wrap; gap: 12px; }
    .btn {
      display: inline-flex; align-items: center; justify-content: center;
      padding: 11px 18px; border-radius: 10px; font-size: 14px; font-weight: 600;
      border: 1px solid var(--border); background: var(--panel); color: var(--text); text-decoration: none;
    }
    .btn-primary { background: var(--accent); color: var(--accent-ink); border-color: var(--accent); }
    .btn:hover { opacity: 0.92; text-decoration: none; }
    .grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(240px, 1fr)); gap: 16px; margin-top: 28px; }
    .card { background: var(--panel); border: 1px solid var(--border); border-radius: 14px; padding: 20px; }
    .card h2, .card h3 { margin: 0 0 8px; font-size: 16px; }
    .card p { margin: 0; font-size: 14px; color: var(--muted); }
    .doc { background: var(--panel); border: 1px solid var(--border); border-radius: 16px; padding: 32px; margin-top: 20px; }
    .doc h1 { font-size: 28px; }
    .doc h2 { font-size: 18px; margin-top: 28px; }
    .doc p, .doc li { color: var(--muted); font-size: 14.5px; }
    footer { border-top: 1px solid var(--border); margin-top: 48px; display: flex; flex-wrap: wrap; justify-content: space-between; gap: 12px; font-size: 12.5px; color: var(--muted); }
    code { font-family: ui-monospace, SFMono-Regular, Menlo, monospace; background: var(--elev); padding: 2px 6px; border-radius: 6px; font-size: 12.5px; }
  </style>
</head>
<body>
  <header>
    <a class="brand" href="/"><span class="badge">H</span>Henyali</a>
    <nav>
      <a href="/security">Security</a>
      <a href="/privacy">Privacy</a>
      <a href="/terms">Terms</a>
      <a href="/account">Account</a>
    </nav>
  </header>
  <main>${body}</main>
  <footer>
    <span>Henyali — Zero-Knowledge Encrypted Vault</span>
    <span>Origin: <code>${appBaseUrl}</code> &middot; <a href="/privacy">Privacy Policy</a> &middot; <a href="/terms">Terms</a></span>
  </footer>
</body>
</html>`
}

export function createPublicRoutes(config: CloudAuthConfig): Hono {
  const app = new Hono()

  app.get('/', (c) => {
    const html = layout(
      'Private Encrypted Notes & Secrets',
      `<section class="hero">
        <h1>Your private vault, encrypted locally and backed up to your own Google Drive.</h1>
        <p class="lead">Henyali lets developers, founders, and creators organize API keys, passwords, and sensitive notes in a calm workspace. Your encrypted vault never touches our servers — only your device and your private Google Drive app folder.</p>
        <div class="actions">
          <a class="btn btn-primary" href="/auth/google/start?next=/account">Continue with Google</a>
          <a class="btn" href="/auth/google/start?next=/vault">Open Emergency Web Vault</a>
          <a class="btn" href="/security">How Zero-Knowledge Works</a>
        </div>
      </section>
      <section class="grid">
        <div class="card">
          <h3>Zero-Knowledge Encryption</h3>
          <p>Everything is sealed on your PC or browser with AES-256-GCM and Argon2id before anything leaves your device.</p>
        </div>
        <div class="card">
          <h3>Stored in Your Google Drive</h3>
          <p>Encrypted backups (<code>vault.v1.enc</code>) live exclusively inside your own hidden Drive <code>appDataFolder</code>. We never store vault files.</p>
        </div>
        <div class="card">
          <h3>Instant Device Control</h3>
          <p>Track active computers, inspect sign-in history, and revoke a lost laptop in one click from your Security Portal.</p>
        </div>
        <div class="card">
          <h3>Dead-PC Recovery</h3>
          <p>Sign in with Google on any new computer or browser and unlock directly from your Drive using your passphrase or Emergency Recovery Card.</p>
        </div>
      </section>`,
      config.appBaseUrl,
    )
    return c.html(html)
  })

  app.get('/privacy', (c) => {
    const html = layout(
      'Privacy Policy',
      `<article class="doc">
        <h1>Privacy Policy</h1>
        <p><strong>Effective date:</strong> December 2026</p>
        <p>Henyali is designed as a zero-knowledge encrypted vault. This policy explains exactly what data Henyali accesses, why it is needed, and how you can revoke or delete it at any time.</p>

        <h2>1. Google Account &amp; Drive Scopes We Request</h2>
        <ul>
          <li><code>openid email profile</code> — Used solely to identify your Henyali account, display your email in the Security Portal, and link your authorized devices.</li>
          <li><code>https://www.googleapis.com/auth/drive.appdata</code> — Used solely to read, write, and rotate Henyali's own encrypted backup files (<code>vault.v1.enc</code> and <code>vault.v1.prev.enc</code>) inside your hidden Google Drive application data folder. Henyali cannot view, read, modify, or delete any other file in your Google Drive.</li>
        </ul>

        <h2>2. Google API Limited Use Disclosure</h2>
        <p>Henyali's use and transfer to any other app of information received from Google APIs adheres to the Google API Services User Data Policy, including the Limited Use requirements. We never sell Google user data, never use it for advertising, and never share it with third-party data brokers.</p>

        <h2>3. Zero-Knowledge Vault Data</h2>
        <p>Your Vault Passphrase, Emergency Recovery Key, decryption keys, plaintext notes, passwords, API keys, and encrypted vault files (<code>vault.v1.enc</code>) are <strong>never</strong> transmitted to or stored on Henyali's cloud authentication service. Encrypted vault backups travel directly between your device (or browser) and Google Drive over HTTPS.</p>

        <h2>4. Minimal Security Metadata We Store</h2>
        <p>To enable 1-click Google sign-in without shipping client secrets in desktop binaries, and to let you revoke lost computers, our authentication service stores only:</p>
        <ul>
          <li>Your Google subject ID (<code>sub</code>), email address, display name, optional recovery email, and avatar URL.</li>
          <li>Your Google OAuth refresh token encrypted at rest with AES-256-GCM.</li>
          <li>Linked device names, platform, app version, hashed client IP, region code, and last-seen timestamps.</li>
          <li>Non-sensitive vault sync health metadata (Drive file ID, revision number, ciphertext SHA-256 checksum, byte size, and backup timestamp).</li>
          <li>Security audit events (sign-ins, device revocations, sync heartbeats).</li>
        </ul>

        <h2>5. Revocation &amp; Account Deletion</h2>
        <p>You can disconnect Google access or permanently delete your Henyali account metadata at any time from the <a href="/account">Account Security Portal</a>. Deleting your account immediately revokes your Google OAuth token and permanently removes all account, device, session, and audit records. You may also revoke Henyali directly in your Google Account permissions page.</p>
      </article>`,
      config.appBaseUrl,
    )
    return c.html(html)
  })

  app.get('/terms', (c) => {
    const html = layout(
      'Terms of Service',
      `<article class="doc">
        <h1>Terms of Service</h1>
        <p><strong>Effective date:</strong> December 2026</p>
        <p>Henyali is provided to help you store and sync end-to-end encrypted notes, credentials, and key-value secrets in your own Google Drive account.</p>
        <h2>Zero-Knowledge Responsibility</h2>
        <p>Because Henyali never receives your Vault Passphrase or Emergency Recovery Card key, we cannot reset your passphrase or recover your encrypted vault if you lose both. Always keep a copy of your Emergency Recovery Card stored safely offline.</p>
        <h2>Acceptable Use</h2>
        <p>Do not abuse authentication endpoints, attempt unauthorized access to other accounts, or use the service to violate applicable laws. You may stop using Henyali and delete your account metadata at any time.</p>
        <h2>Availability</h2>
        <p>Your local encrypted vault works completely offline. Cloud authentication and sync features are provided on a best-effort basis; maintain periodic offline encrypted exports for critical records.</p>
      </article>`,
      config.appBaseUrl,
    )
    return c.html(html)
  })

  app.get('/security', (c) => {
    const html = layout(
      'Security Architecture',
      `<article class="doc">
        <h1>Zero-Knowledge Security Architecture</h1>
        <ul>
          <li><strong>Local Encryption:</strong> Every vault uses AES-256-GCM authenticated encryption with Argon2id key derivation (and HKDF-SHA-256 subkeys) wrapped in multi-slot headers.</li>
          <li><strong>Direct Google Drive Transfer:</strong> Desktop (<code>henyali-desktop.exe</code>) and Emergency Web Vault (<code>/vault</code>) read and write <code>vault.v1.enc</code> directly to Google Drive's hidden <code>appDataFolder</code> with optimistic concurrency locking (<code>If-Match</code>) and automatic rollback backup rotation (<code>vault.v1.prev.enc</code>).</li>
          <li><strong>Protected OAuth Broker:</strong> Google OAuth <code>client_secret</code> stays strictly on the server. Desktop clients use PKCE S256 with a 60-second single-use authorization code exchange and Windows DPAPI-protected device session tokens.</li>
          <li><strong>Instant Remote Revocation:</strong> Every short-lived Google Drive access token is minted on demand only for non-revoked devices. Revoking a lost PC cuts off its sync access immediately.</li>
          <li><strong>Rollback Detection:</strong> Non-sensitive revision and SHA-256 checksums let Henyali warn you if a remote Drive copy appears older than your last verified backup.</li>
        </ul>
      </article>`,
      config.appBaseUrl,
    )
    return c.html(html)
  })

  return app
}
