<script setup lang="ts">
import {
  IconArrowRight,
  IconArrowUpRight,
  IconBeer,
  IconBell,
  IconBrandGithub,
  IconCheck,
  IconCloudCheck,
  IconDeviceDesktop,
  IconDownload,
  IconKeyboard,
  IconKey,
  IconMinus,
  IconQrcode,
  IconServer,
  IconShieldCheck,
  IconTerminal2,
} from '@tabler/icons-vue'
import HeroWorkspaceDemo from './HeroWorkspaceDemo.vue'
import CryptoEnvelopeExplorer from './CryptoEnvelopeExplorer.vue'

const stats = [
  { value: '~820 KB', label: 'Native C++20 desktop binary (zero Electron)' },
  { value: '0 bytes', label: 'Vault data stored on any Henyali server' },
  { value: 'AES-256-GCM', label: 'Argon2id + HKDF, C++ / WebCrypto parity' },
  { value: 'Apache-2.0', label: 'Free for personal, team & commercial use' },
]

const comparison = [
  { tool: 'Henyali (Beta)', blocks: 'yes', native: 'yes', e2ee: 'yes', drive: 'yes', teams: 'yes' },
  { tool: 'Notion', blocks: 'yes', native: 'no', e2ee: 'no', drive: 'no', teams: 'paid' },
  { tool: 'KeePassXC', blocks: 'no', native: 'yes', e2ee: 'yes', drive: 'manual', teams: 'yes' },
  { tool: 'Bitwarden', blocks: 'limited', native: 'no', e2ee: 'yes', drive: 'no', teams: 'paid' },
]
</script>

<template>
  <div class="hy-page">
    <!-- 1. Asymmetric Split Hero (strictly 4 left-column elements) -->
    <section class="hy-hero">
      <div class="hy-container hy-hero__grid">
        <div class="hy-hero__copy">
          <span class="hy-eyebrow hy-hero__badge">
            Public Beta · v0.2.0-beta.1 · Apache-2.0
          </span>
          <h1 class="hy-hero__h1">
            Your calm, zero-knowledge vault for keys &amp; notes.
          </h1>
          <p class="hy-hero__sub">
            Henyali (হেঁয়ালি) — ~820 KB native C++20 workspace encrypted locally and backed up straight to your Google Drive.
          </p>
          <div class="hy-hero__ctas">
            <a href="/henyali/download" class="hy-btn hy-btn--primary">
              <IconDownload :size="17" :stroke="1.9" />
              Download Beta
            </a>
            <a href="/henyali/guide/getting-started" class="hy-btn hy-btn--secondary">
              Read the Guide
              <IconArrowRight :size="16" :stroke="1.8" />
            </a>
          </div>
        </div>

        <div class="hy-hero__visual">
          <HeroWorkspaceDemo />
        </div>
      </div>
    </section>

    <!-- 2. Proof Strip (below the hero) -->
    <section class="hy-proof">
      <div class="hy-container hy-proof__grid">
        <div v-for="s in stats" :key="s.label" class="hy-proof__item">
          <div class="hy-proof__val hy-mono">{{ s.value }}</div>
          <div class="hy-proof__label">{{ s.label }}</div>
        </div>
      </div>
    </section>

    <!-- 3. Asymmetric 5-Cell Bento Grid (2+3 split, zero empty cells) -->
    <section class="hy-section">
      <div class="hy-container">
        <span class="hy-eyebrow">Built for Everyday Calm</span>
        <h2 class="hy-h2">Power-user security without the spreadsheet feel.</h2>
        <p class="hy-lead">
          Designed for developers, founders, designers, and teams who keep API keys, passwords, and private notes close at hand.
        </p>

        <div class="hy-bento">
          <!-- Row 1: 7 / 5 -->
          <article class="hy-bento__card hy-bento__c7">
            <span class="hy-bento__icon"><IconKey :size="20" :stroke="1.75" /></span>
            <h3>Notion-calm pages, masked secrets &amp; .env tables</h3>
            <p>
              Organize logins, API keys, checklists, and syntax-highlighted snippets with a slash menu. Press <kbd>Ctrl</kbd>+<kbd>K</kbd> to copy any secret directly without opening its page. Copied secrets are excluded from Windows Clipboard History (<kbd>Win</kbd>+<kbd>V</kbd>) and auto-clear automatically.
            </p>
            <div class="hy-bento__chips">
              <span>Masked Secret Cards</span>
              <span>CSPRNG Generator</span>
              <span>.env Import / Export</span>
              <span>CodeMirror 6</span>
            </div>
          </article>

          <article class="hy-bento__card hy-bento__c5">
            <span class="hy-bento__icon"><IconKeyboard :size="20" :stroke="1.75" /></span>
            <h3>Lives quietly in your system tray</h3>
            <p>
              Closing hides to tray after flushing saves. Enable optional Start with Windows (<code class="hy-inline">--background</code>) and summon from anywhere with customizable global hotkeys.
            </p>
            <div class="hy-bento__keys">
              <div><kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>H</kbd><span>Summon &amp; Quick Find</span></div>
              <div><kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Alt</kbd>+<kbd>L</kbd><span>Instant Lock</span></div>
            </div>
          </article>

          <!-- Row 2: 4 / 4 / 4 -->
          <article class="hy-bento__card hy-bento__c4">
            <span class="hy-bento__icon"><IconCloudCheck :size="20" :stroke="1.75" /></span>
            <h3>Visual 6-state Local &harr; Drive sync</h3>
            <p>
              Compare This PC against your Google Drive <code>appDataFolder</code> side-by-side with SHA-256 verification, <code>If-Match</code> locking, and deterministic 3-way merge.
            </p>
          </article>

          <article class="hy-bento__card hy-bento__c4">
            <span class="hy-bento__icon"><IconQrcode :size="20" :stroke="1.75" /></span>
            <h3>Dead-PC recovery &amp; Web Vault</h3>
            <p>
              Print an offline SVG QR Emergency Recovery Card. If a PC dies, sign in on a new computer or decrypt directly in browser memory via <code>/vault</code>.
            </p>
          </article>

          <article class="hy-bento__card hy-bento__c4">
            <span class="hy-bento__icon"><IconBell :size="20" :stroke="1.75" /></span>
            <h3>Calm native OS notifications</h3>
            <p>
              Quiet Windows 10/11 alerts only for sync conflicts, errors, revoked devices, and lock events — never routine save spam, and never secret values.
            </p>
          </article>
        </div>
      </div>
    </section>

    <!-- 4. Interactive AVLT v1 Zero-Knowledge Inspector -->
    <section class="hy-section">
      <div class="hy-container">
        <span class="hy-eyebrow">Zero-Knowledge Architecture</span>
        <h2 class="hy-h2">Inspect every byte of <code>vault.v1.enc</code>.</h2>
        <p class="hy-lead">
          Don't take our word for it. Select any region of the binary envelope to inspect how your data is sealed before leaving your device.
        </p>
        <CryptoEnvelopeExplorer />
      </div>
    </section>

    <!-- 5. Honest Comparison & Free Self-Hosting -->
    <section class="hy-section">
      <div class="hy-container hy-split-2">
        <div>
          <span class="hy-eyebrow">No Hype</span>
          <h2 class="hy-h2">How Henyali compares.</h2>
          <p class="hy-lead">
            Built to fill one specific gap: a calm, native workspace for secrets and notes that you actually own.
          </p>

          <div class="hy-table-wrap">
            <table class="hy-table">
              <thead>
                <tr>
                  <th>Tool</th>
                  <th>Secret blocks</th>
                  <th>Native &lt;2 MB</th>
                  <th>E2EE</th>
                  <th>Your Drive</th>
                  <th>Free Teams</th>
                </tr>
              </thead>
              <tbody>
                <tr v-for="row in comparison" :key="row.tool" :class="{ 'is-henyali': row.tool.startsWith('Henyali') }">
                  <td><strong>{{ row.tool }}</strong></td>
                  <td>
                    <IconCheck v-if="row.blocks === 'yes'" :size="15" :stroke="2.2" class="hy-ok" />
                    <span v-else-if="row.blocks === 'limited'" class="hy-muted">Limited</span>
                    <IconMinus v-else :size="15" :stroke="2" class="hy-muted" />
                  </td>
                  <td>
                    <IconCheck v-if="row.native === 'yes'" :size="15" :stroke="2.2" class="hy-ok" />
                    <IconMinus v-else :size="15" :stroke="2" class="hy-muted" />
                  </td>
                  <td>
                    <IconCheck v-if="row.e2ee === 'yes'" :size="15" :stroke="2.2" class="hy-ok" />
                    <IconMinus v-else :size="15" :stroke="2" class="hy-muted" />
                  </td>
                  <td>
                    <IconCheck v-if="row.drive === 'yes'" :size="15" :stroke="2.2" class="hy-ok" />
                    <span v-else-if="row.drive === 'manual'" class="hy-muted">Manual</span>
                    <IconMinus v-else :size="15" :stroke="2" class="hy-muted" />
                  </td>
                  <td>
                    <IconCheck v-if="row.teams === 'yes'" :size="15" :stroke="2.2" class="hy-ok" />
                    <span v-else class="hy-muted">Paid</span>
                  </td>
                </tr>
              </tbody>
            </table>
          </div>
        </div>

        <div class="hy-deploy-stack">
          <div class="hy-deploy-card">
            <IconDeviceDesktop :size="18" :stroke="1.75" class="hy-accent-ico" />
            <div>
              <h3>Local Offline PC</h3>
              <p>Zero account, zero server. Just unzip <code>henyali-desktop.exe</code> and keep your vault encrypted locally.</p>
            </div>
          </div>
          <div class="hy-deploy-card">
            <IconServer :size="18" :stroke="1.75" class="hy-accent-ico" />
            <div>
              <h3>Free Team Broker (Deno + Neon)</h3>
              <p>Deploy <code>apps/cloud-auth</code> with zero credit card, locked invite-only with <code>ALLOW_PUBLIC_SIGNUP=false</code>.</p>
            </div>
          </div>
          <div class="hy-deploy-card">
            <IconTerminal2 :size="18" :stroke="1.75" class="hy-accent-ico" />
            <div>
              <h3>Debian / Ubuntu / Docker</h3>
              <p>Run the single-user C++20 <code>henyali-server</code> relay inside your own infrastructure with full systemd hardening.</p>
            </div>
          </div>
          <a href="/henyali/guide/self-hosting" class="hy-btn hy-btn--secondary hy-deploy-cta">
            Explore Self-Hosting Guide
            <IconArrowRight :size="16" :stroke="1.8" />
          </a>
        </div>
      </div>
    </section>

    <!-- 6. Origin Story & GitHub Sponsors (Zero Trackers) -->
    <section class="hy-section hy-footer-band">
      <div class="hy-container hy-sponsor-grid">
        <div class="hy-origin">
          <span class="hy-eyebrow">Origin Story</span>
          <h2 class="hy-h2">Why <em>Henyali</em> (হেঁয়ালি)?</h2>
          <p class="hy-lead">
            In Bengali, <strong>হেঁয়ালি</strong> means a <strong>riddle, enigma, or cipher</strong>. The <code>n</code> preserves the nasal <em>chandrabindu</em> (<code>ঁ</code>) sound so anyone can read and pronounce it naturally as one word.
          </p>
          <p class="hy-lead">
            Everything here is open source under Apache-2.0 — free for your personal PC, your team, or your company. No tracking, no ads, no license gates.
          </p>
          <div class="hy-origin__links">
            <a href="https://github.com/madlybong/henyali" class="hy-btn hy-btn--secondary">
              <IconBrandGithub :size="17" :stroke="1.8" />
              Star on GitHub
            </a>
            <a href="/henyali/architecture" class="hy-btn hy-btn--secondary">
              <IconShieldCheck :size="17" :stroke="1.8" />
              Security Spec
            </a>
          </div>
        </div>

        <div class="hy-sponsor-card">
          <div class="hy-sponsor-card__head">
            <span class="hy-sponsor-card__icon"><IconBeer :size="22" :stroke="1.75" /></span>
            <div>
              <h3>Free forever — buy me a beer</h3>
              <p>Direct zero-tracker link to GitHub Sponsors</p>
            </div>
          </div>

          <ul class="hy-milestones">
            <li>
              <span class="hy-ms-dot" />
              <div>
                <strong>Windows Code-Signing Certificate</strong>
                <small>Removes the SmartScreen "Unknown publisher" warning on beta installers.</small>
              </div>
            </li>
            <li>
              <span class="hy-ms-dot" />
              <div>
                <strong>macOS Native Build &amp; Notarization</strong>
                <small>Apple Developer signing so Mac users get the same native speed.</small>
              </div>
            </li>
            <li>
              <span class="hy-ms-dot" />
              <div>
                <strong>Phase 2 Hardware Key Slots</strong>
                <small>Windows Hello, TPM 2.0, and YubiKey FIDO2 PRF unlock support.</small>
              </div>
            </li>
          </ul>

          <a
            href="https://github.com/sponsors/madlybong"
            target="_blank"
            rel="noopener noreferrer"
            class="hy-btn hy-btn--primary hy-sponsor-btn"
          >
            <IconBeer :size="17" :stroke="1.9" />
            Sponsor on GitHub
            <IconArrowUpRight :size="16" :stroke="1.9" />
          </a>
        </div>
      </div>
    </section>
  </div>
</template>

<style scoped>
/* Hero */
.hy-hero {
  min-height: calc(100dvh - 64px);
  display: flex;
  align-items: center;
  padding: 48px 0 56px;
  background: radial-gradient(60% 50% at 78% 36%, var(--hy-accent-soft) 0%, transparent 72%);
}
.hy-hero__grid {
  display: grid;
  grid-template-columns: minmax(0, 0.92fr) minmax(0, 1.08fr);
  gap: 48px;
  align-items: center;
}
.hy-hero__copy {
  display: flex;
  flex-direction: column;
  align-items: flex-start;
  gap: 20px;
}
.hy-hero__badge {
  margin-bottom: 0;
  padding: 5px 12px;
  border-radius: 999px;
  border: 1px solid var(--hy-accent-border);
  background: var(--hy-accent-soft);
}
.hy-hero__h1 {
  margin: 0;
  font-size: clamp(36px, 4.4vw, 54px);
  line-height: 1.05;
  letter-spacing: -0.035em;
  font-weight: 700;
  color: var(--hy-text);
  max-width: 14ch;
}
.hy-hero__sub {
  margin: 0;
  font-size: 16.5px;
  line-height: 1.6;
  color: var(--hy-text-2);
  max-width: 44ch;
}
.hy-hero__ctas {
  display: flex;
  flex-wrap: wrap;
  gap: 12px;
  padding-top: 4px;
}
.hy-hero__visual {
  width: 100%;
  min-width: 0;
}

/* Proof strip */
.hy-proof {
  border-top: 1px solid var(--hy-border);
  background: color-mix(in srgb, var(--hy-panel) 70%, var(--hy-bg));
}
.hy-proof__grid {
  display: grid;
  grid-template-columns: repeat(4, 1fr);
}
.hy-proof__item {
  padding: 28px 20px;
  border-right: 1px solid var(--hy-border);
}
.hy-proof__item:last-child { border-right: none; }
.hy-proof__val {
  font-size: 20px;
  font-weight: 700;
  letter-spacing: -0.02em;
  color: var(--hy-text);
}
.hy-proof__label {
  margin-top: 4px;
  font-size: 12.5px;
  line-height: 1.45;
  color: var(--hy-text-2);
}

/* Asymmetric 5-cell Bento Grid */
.hy-bento {
  margin-top: 40px;
  display: grid;
  grid-template-columns: repeat(12, 1fr);
  gap: 16px;
}
.hy-bento__c7 { grid-column: span 7; }
.hy-bento__c5 { grid-column: span 5; }
.hy-bento__c4 { grid-column: span 4; }
.hy-bento__card {
  display: flex;
  flex-direction: column;
  gap: 12px;
  padding: 26px;
  border-radius: var(--hy-radius-lg);
  border: 1px solid var(--hy-border);
  background: var(--hy-panel);
  transition: border-color 0.16s ease, transform 0.16s ease;
}
.hy-bento__card:hover {
  border-color: var(--hy-border-strong);
  transform: translateY(-2px);
}
.hy-bento__icon {
  display: grid;
  place-items: center;
  width: 38px;
  height: 38px;
  border-radius: var(--hy-radius-sm);
  border: 1px solid var(--hy-accent-border);
  background: var(--hy-accent-soft);
  color: var(--hy-accent);
}
.hy-bento__card h3 {
  margin: 0;
  font-size: 18px;
  font-weight: 600;
  letter-spacing: -0.02em;
  color: var(--hy-text);
}
.hy-bento__card p {
  margin: 0;
  font-size: 14px;
  line-height: 1.65;
  color: var(--hy-text-2);
}
.hy-bento__card code, .hy-inline {
  font-family: var(--vp-font-family-mono);
  font-size: 12px;
  padding: 1px 5px;
  border-radius: 5px;
  background: var(--hy-elevated);
  border: 1px solid var(--hy-border);
}
.hy-bento__chips {
  margin-top: auto;
  padding-top: 8px;
  display: flex;
  flex-wrap: wrap;
  gap: 8px;
}
.hy-bento__chips span {
  padding: 4px 10px;
  border-radius: 999px;
  font-size: 11.5px;
  font-weight: 500;
  color: var(--hy-text-2);
  background: var(--hy-elevated);
  border: 1px solid var(--hy-border);
}
.hy-bento__keys {
  margin-top: auto;
  padding-top: 8px;
  display: flex;
  flex-direction: column;
  gap: 10px;
  font-size: 12.5px;
  color: var(--hy-text-2);
}
.hy-bento__keys > div {
  display: flex;
  align-items: center;
  flex-wrap: wrap;
  gap: 4px;
}
.hy-bento__keys > div span { margin-left: 8px; }

/* Comparison + Deploy split */
.hy-split-2 {
  display: grid;
  grid-template-columns: 1.15fr 0.85fr;
  gap: 40px;
  align-items: start;
}
.hy-table-wrap {
  margin-top: 24px;
  overflow-x: auto;
  border-radius: var(--hy-radius-md);
  border: 1px solid var(--hy-border);
  background: var(--hy-panel);
}
.hy-table {
  width: 100%;
  border-collapse: collapse;
  font-size: 13px;
}
.hy-table th, .hy-table td {
  padding: 13px 14px;
  text-align: left;
  border-bottom: 1px solid var(--hy-border);
  white-space: nowrap;
}
.hy-table tr:last-child td { border-bottom: none; }
.hy-table th {
  font-family: var(--vp-font-family-mono);
  font-size: 11px;
  text-transform: uppercase;
  letter-spacing: 0.04em;
  color: var(--hy-text-3);
  background: var(--hy-elevated);
}
.hy-table tr.is-henyali { background: var(--hy-accent-soft); }
.hy-ok { color: var(--hy-accent); }
.hy-muted { color: var(--hy-text-3); font-size: 12px; }

.hy-deploy-stack {
  display: flex;
  flex-direction: column;
  gap: 12px;
  padding-top: 12px;
}
.hy-deploy-card {
  display: flex;
  align-items: flex-start;
  gap: 14px;
  padding: 18px 20px;
  border-radius: var(--hy-radius-md);
  border: 1px solid var(--hy-border);
  background: var(--hy-panel);
}
.hy-accent-ico { color: var(--hy-accent); flex-shrink: 0; margin-top: 2px; }
.hy-deploy-card h3 { margin: 0 0 4px; font-size: 15px; font-weight: 600; color: var(--hy-text); }
.hy-deploy-card p { margin: 0; font-size: 13px; line-height: 1.55; color: var(--hy-text-2); }
.hy-deploy-card code { font-family: var(--vp-font-family-mono); font-size: 11.5px; }
.hy-deploy-cta { align-self: flex-start; margin-top: 6px; }

/* Origin + Sponsor */
.hy-footer-band { padding-bottom: 96px; }
.hy-sponsor-grid {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 48px;
  align-items: center;
}
.hy-origin__links {
  display: flex;
  flex-wrap: wrap;
  gap: 12px;
  margin-top: 24px;
}
.hy-sponsor-card {
  padding: 28px;
  border-radius: var(--hy-radius-lg);
  border: 1px solid var(--hy-accent-border);
  background: var(--hy-panel);
  box-shadow: var(--hy-shadow-md);
}
.hy-sponsor-card__head {
  display: flex;
  align-items: center;
  gap: 14px;
  margin-bottom: 20px;
}
.hy-sponsor-card__icon {
  display: grid;
  place-items: center;
  width: 44px;
  height: 44px;
  border-radius: var(--hy-radius-md);
  background: var(--hy-accent-soft);
  color: var(--hy-accent);
  border: 1px solid var(--hy-accent-border);
  flex-shrink: 0;
}
.hy-sponsor-card__head h3 { margin: 0; font-size: 18px; font-weight: 700; color: var(--hy-text); }
.hy-sponsor-card__head p { margin: 2px 0 0; font-size: 12.5px; color: var(--hy-text-3); }
.hy-milestones {
  list-style: none;
  margin: 0 0 22px;
  padding: 0;
  display: flex;
  flex-direction: column;
  gap: 14px;
}
.hy-milestones li {
  display: flex;
  align-items: flex-start;
  gap: 12px;
}
.hy-ms-dot {
  width: 8px;
  height: 8px;
  border-radius: 999px;
  background: var(--hy-accent);
  margin-top: 6px;
  flex-shrink: 0;
}
.hy-milestones strong { display: block; font-size: 13.5px; color: var(--hy-text); }
.hy-milestones small { display: block; margin-top: 2px; font-size: 12.5px; color: var(--hy-text-2); line-height: 1.45; }
.hy-sponsor-btn { width: 100%; }

@media (max-width: 1024px) {
  .hy-hero { min-height: auto; padding-top: 40px; }
  .hy-hero__grid { grid-template-columns: 1fr; gap: 36px; }
  .hy-hero__h1 { max-width: none; }
  .hy-proof__grid { grid-template-columns: repeat(2, 1fr); }
  .hy-proof__item:nth-child(2) { border-right: none; }
  .hy-proof__item:nth-child(-n+2) { border-bottom: 1px solid var(--hy-border); }
  .hy-bento__c7, .hy-bento__c5, .hy-bento__c4 { grid-column: span 12; }
  .hy-split-2, .hy-sponsor-grid { grid-template-columns: 1fr; }
}
@media (max-width: 640px) {
  .hy-proof__grid { grid-template-columns: 1fr; }
  .hy-proof__item { border-right: none; border-bottom: 1px solid var(--hy-border); }
  .hy-proof__item:last-child { border-bottom: none; }
}
</style>
