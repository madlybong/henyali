import { Hono } from 'hono'
import type { CloudAuthConfig } from '../config.ts'

function layout(title: string, body: string, appBaseUrl: string): string {
  return `<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1" />
  <title>${title}: Henyali</title>
  <link rel="icon" type="image/svg+xml" href="/favicon.svg" />
  <style>
    :root {
      --bg: #0a0a0c; --panel: #141417; --elev: #1c1c21; --border: rgba(255,255,255,0.08);
      --text: #f5f5f7; --muted: #a1a1a6; --accent: #f43f5e; --accent-fill: #c8102e; --accent-ink: #ffffff;
    }
    @media (prefers-color-scheme: light) {
      :root {
        --bg: #fbfbfd; --panel: #ffffff; --elev: #f5f5f7; --border: rgba(0,0,0,0.08);
        --text: #1d1d1f; --muted: #6e6e73; --accent: #be123c; --accent-fill: #c8102e; --accent-ink: #ffffff;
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
    .btn-primary { background: var(--accent-fill); color: var(--accent-ink); border-color: var(--accent-fill); }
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
    <a class="brand" href="/"><svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1024 1024" width="28" height="28" aria-hidden="true"><defs><linearGradient id="hc" x1="0" y1="0" x2="0" y2="1"><stop offset="0%" stop-color="#d41434"/><stop offset="100%" stop-color="#960c22"/></linearGradient></defs><rect x="16" y="16" width="992" height="992" rx="224" fill="url(#hc)"/><g transform="translate(512 512) scale(0.74) translate(-512 -512)" fill="#fbfbfd"><path d="M244.11,101.07c189.48-18.64,381.18-16.91,570.49,3.7,7.84,1.06,16.45,1.15,25.15,3.99,21.68,6.95,28.98,26.73,25.55,47.62-51.25,265.85-63.37,538.86-35.79,807.95-86.08-8.62-174.68-19.74-261.1-18.83-15.48.15-32.25.74-47.62,1.77-65.66,4.5-132.18,16.56-198.87,19.76-38.07,1.83-76.57.75-114.26-5.9-11.19-2.23-21.29-3.48-32.53-8.08-16.98-6.66-31.12-21.21-36.11-39.37-3.26-11.6-3.08-21.16-2.47-32.01,1.96-41.55,5.7-85.19,10.03-126.59,9.09-83.23,22.14-170.69,32.68-253.72,7.93-64.26,14.79-129.68,17.02-194.4.35-7.42.6-16.7.61-24.11.15-7.31.43-28.72.15-36.06-.31-8.93-.5-29.11-.76-38.01.03-3.51.18-7.8,1.05-13.12,3.7-24.28,21.75-44.23,47.06-48.67,8.89-1.5,12.8-1.23,19.93-1.37,7.49-.16,29.58-.29,37.46-.42,124.56-1.28,250.03-.44,374.63,2.1,17.96-.01,37.66,5.85,50.15,21.42,7.93,9.27,12.33,23.17,12.51,34.49.14,6.92-.2,17.29-.3,24.22-2.98,165.1-7.14,367.02-10.95,532.18-.31,9.84-1,18.84-5.09,29.27-6.71,17.81-22.91,31.24-41.1,35.59-14.19,3.67-27.89,2.29-41.93,1.96-66-1.94-157.8-5.06-223.97-7.16-8.04-.33-29.53-.92-37.37-1.23-6.06-.38-12.44-.45-19.37-2.12-21.72-4.53-38.57-20.71-44.29-42.2-2.03-7-2.69-13.66-3.07-20.2-1.78-88.09-1.39-175.72.29-263.73,1.48-73.89,4.2-147.91,7.97-221.72,47.62-13.93,96.59-24.44,146.06-28.53,31.85-2.78,63.97-3.35,95.9-1.68,12.98.29,27.57,3.44,36.96,14.44,5.87,6.53,8.72,15.12,9.6,22.66.83,7.23.41,15.98.57,23.14.13,20.61.01,41.23-.11,61.84-.92,109.85-5.56,219.67-13.98,329.19,0,0-.91,11.81-.91,11.81,0,0-10.87,1.91-10.87,1.91-28.08,4.95-56.55,7-85,6.13-4.73-.13-9.45-.37-14.17-.67-7.48-.32-18.93-1.73-25.96-7.28-13.31-9.75-13.07-26.52-12.39-41.12,2.29-73.21,5.74-174.53,8.59-247.73.04-4.76,1.15-9.52,3.03-13.86,2.81-6.47,9.58-17.26,17.85-13.55,1.04.55,1.91,1.33,2.7,2.16-2.41-2.44-6.21-3.23-9.18-1.32-6.53,4.35-9.53,12.55-10.8,19.99-.71,4.18.29,15.92.32,20.35,2.71,70.44,6.09,170.48,8.29,240.77.09,4.55.85,11.49,2.97,14.23,1.33,1.69,2.36,2.04,4.64,2.66,2.6.63,6.34.79,10.8.78,13.34.07,26.7-.53,39.97-1.8,17.68-1.73,35.21-4.61,52.43-8.63,0,0-11.77,13.72-11.77,13.72,2.27-109.04,1.47-218.13-2.47-327.1-.83-23.22-1.98-48.17-3.07-71.43,0,0-.24-4.92-.24-4.92-.08-1.33-.2-2.27-.29-2.73-.09-.43-.18-.33.05.39.22.73.87,2.17,2.05,3.51,1.13,1.35,2.53,2.34,3.39,2.8.88.48,1.24.55,1.08.55-2.96-.25-12.21-.16-15.61-.19-65.58.3-131.08,10.63-193.54,30.54,0,0,21.04-27.37,21.04-27.37-1.7,132.21-.38,264.49,4.17,396.62.72,19.86,1.39,41.19,2.35,60.78.1,1.4.25,2.46.38,3.24.13.81.27,1.19.29,1.13-.61-2.05-1.58-3.43-3.5-5.45-1.59-1.94-5.16-3.72-6.85-4.23,2.51.19,14.6.21,17.79.27,82.78.8,183.82,2.14,266.52,3.02,1.29-.02,2.16-.1,2.66-.16.46-.06.57-.12-.11.02-.64.14-1.97.52-3.82,1.54-1.84.99-4.14,2.76-5.99,4.9-1.92,2.21-3.2,4.58-3.82,6.15-.64,1.6-.76,2.44-.79,2.52-.02.09.04-.56.07-1.72.04-1.15.04-3.97.05-5.16,1.08-171.24,3.06-377.71,4.97-548.39.57,10.78,8.98,22.19,19.27,26.23,3.01,1.21,4.51,1.3,4.82,1.38-15.7-.26-59.16-.84-75.91-1.02-111.62-1.16-223.38-1.12-335.02.08,0,0-5.72.07-5.72.07-1.12,0-.94.12.82-.19,12.3-2.25,22.36-13.95,23.61-24.06.17,13.5.74,33.13.86,46.34-.23,10.39-.47,31.62-.69,41.79-.4,11.74-1.54,32.91-2.04,44.79-2.14,31-4.72,64.16-8.21,95.04-16.52,151.96-46.83,301.85-55.74,454.03-.03.87-.05,1.3-.05,1.97-.01.04-.02-.16-.09-.49-.53-2.71-1.38-4.73-3.49-7.97-2.1-3.28-5.74-6.04-8.2-7.07-.31-.1.03.06.87.31.85.25,2.2.59,4.14,1,3.34.65,7.49,1.73,10.8,2.25,93.78,17.22,186.81-3.56,281.44-8.59,12.86-.84,26.09-1.2,38.95-1.44,51.36-.82,102.58,2.98,153.48,8.4,33.54,3.64,66.72,8.02,99.64,12.38l-38.17,36.6c-15.96-259.7,7.23-521.45,68.34-774.09.4-1.61.71-3.03.98-4.37.62-3.02.68-5.07.71-6.53,0,0,.53.62.53.62.27.25.6.44.59.37,0-.05-.32-.29-.99-.57-2.41-1.26-14.4-2.76-17.95-3.41,0,0-21.51-3.41-21.51-3.41-179.89-27.7-362.16-39.16-544.15-36.17h0Z"/></g></svg>Henyali</a>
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
