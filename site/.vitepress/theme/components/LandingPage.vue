<script setup lang="ts">
import { onBeforeUnmount, onMounted, ref } from 'vue'
import { withBase } from 'vitepress'
import {
  IconArrowUpRight,
  IconChevronRight,
  IconDeviceDesktop,
  IconHeart,
  IconKey,
  IconLayoutGrid,
  IconServer,
  IconShieldLock,
} from '@tabler/icons-vue'
import CryptoEnvelopeExplorer from './CryptoEnvelopeExplorer.vue'

const rootRef = ref<HTMLElement | null>(null)
let observer: IntersectionObserver | null = null

const metrics = [
  {
    value: '991 KB',
    label: 'Native Windows C++20 executable (henyali-desktop.exe)',
  },
  {
    value: '5.6 MB',
    label: 'Complete portable ZIP with OpenSSL 3, libcurl, and WebView2 UI',
  },
  {
    value: '0 bytes',
    label: 'Vault plaintext or ciphertext stored on our servers',
  },
  {
    value: 'Apache-2.0',
    label: 'Free for personal, team, and commercial self-hosting',
  },
]

const runModes = [
  {
    icon: IconDeviceDesktop,
    title: 'Offline Windows Desktop',
    meta: '991 KB exe, 5.6 MB portable ZIP',
    body: 'Extract and launch with no installer and no account required. Vaults stay in %LOCALAPPDATA%\\Henyali\\vault.v1.enc with Win+V clipboard history exclusion.',
    href: '/download',
    cta: 'Download beta',
  },
  {
    icon: IconKey,
    title: 'Invite-Only Cloud Broker',
    meta: 'Deno Deploy + Neon Postgres',
    body: 'Run a zero-credit-card OAuth broker for yourself or your team with ALLOW_PUBLIC_SIGNUP=false. Encrypted backups still travel straight to each user Google Drive.',
    href: '/guide/self-hosting',
    cta: 'Broker setup',
  },
  {
    icon: IconServer,
    title: 'Self-Hosted Linux Server',
    meta: '627 KB native binary or Docker',
    body: 'Deploy henyali-server on Debian or Ubuntu behind Nginx or Caddy for internal team networks. Zero telemetry, zero external runtime dependencies.',
    href: '/guide/self-hosting',
    cta: 'Server guide',
  },
]

onMounted(() => {
  if (typeof window === 'undefined' || !rootRef.value) return
  const targets = rootRef.value.querySelectorAll('.hy-reveal')
  if (window.matchMedia('(prefers-reduced-motion: reduce)').matches || !('IntersectionObserver' in window)) {
    targets.forEach((el) => el.classList.add('is-visible'))
    return
  }
  observer = new IntersectionObserver(
    (entries) => {
      for (const entry of entries) {
        if (entry.isIntersecting) {
          entry.target.classList.add('is-visible')
          observer?.unobserve(entry.target)
        }
      }
    },
    { threshold: 0.12, rootMargin: '0px 0px -36px 0px' },
  )
  targets.forEach((el) => observer?.observe(el))
})

onBeforeUnmount(() => {
  observer?.disconnect()
  observer = null
})
</script>

<template>
  <main ref="rootRef" class="hy-landing">
    <!-- Section 1: Keynote Hero -->
    <section class="hy-hero">
      <div class="hy-container hy-hero__copy">
        <h1 class="hy-hero__title">Private by architecture.</h1>
        <p class="hy-hero__sub">
          Henyali is an open-source encrypted workspace for API keys, credentials, and private notes.
          Encrypted locally on your machine, backed up directly to your Google Drive.
        </p>
        <div class="hy-hero__actions">
          <a :href="withBase('/download')" class="hy-btn hy-btn--primary">
            Download Beta
          </a>
          <a :href="withBase('/guide/getting-started')" class="hy-link-chevron">
            Read the guide
            <IconChevronRight :size="16" :stroke="2" aria-hidden="true" />
          </a>
        </div>
        <p class="hy-hero__note">
          Public Beta v0.2.0-beta.1 for Windows x64, Debian, and Ubuntu
        </p>
      </div>

      <div class="hy-hero__stage">
        <div class="hy-hero__frame">
          <img
            :src="withBase('/images/hero-vault.png')"
            alt="Precision-machined dark anodized titanium and smoked glass monolithic vault block on matte obsidian surface"
            loading="eager"
            decoding="async"
          />
        </div>
      </div>
    </section>

    <!-- Section 2: Measured Engineering Strip -->
    <section class="hy-section hy-reveal" aria-label="Measured build specifications">
      <div class="hy-container">
        <div class="hy-metrics">
          <div v-for="item in metrics" :key="item.value" class="hy-metric">
            <div class="hy-metric__value hy-mono">{{ item.value }}</div>
            <p class="hy-metric__label">{{ item.label }}</p>
          </div>
        </div>
      </div>
    </section>

    <!-- Section 3: Asymmetric 4-Cell Editorial Bento -->
    <section class="hy-section hy-reveal">
      <div class="hy-container">
        <div class="hy-section__head">
          <h2 class="hy-section__title">Designed to disappear behind your work.</h2>
          <p class="hy-section__sub">
            Native desktop integration, clear sync telemetry, and offline recovery without running a bloated browser runtime.
          </p>
        </div>

        <div class="hy-bento">
          <!-- Row 1 Left (7 cols, image-led) -->
          <article class="hy-tile hy-tile--wide hy-tile--media">
            <div class="hy-tile__image">
              <img
                :src="withBase('/images/studio-sync.png')"
                alt="Two parallel translucent smoked frosted-glass plates aligned above dark anodized aluminum with soft cool optical reflection"
                loading="lazy"
                decoding="async"
              />
            </div>
            <div class="hy-tile__body">
              <h3>Stored in your Google Drive.</h3>
              <p>
                Encrypted snapshots (<code>vault.v1.enc</code> and <code>vault.v1.prev.enc</code>) write directly
                to your hidden <code>drive.appdata</code> folder over HTTPS. Inspect six live sync states,
                compare local and remote SHA-256 checksums, and rely on automatic 5-minute background sync.
              </p>
              <a :href="withBase('/guide/sync-and-backup')" class="hy-link-chevron hy-tile__link">
                Explore sync states
                <IconChevronRight :size="15" :stroke="2" aria-hidden="true" />
              </a>
            </div>
          </article>

          <!-- Row 1 Right (5 cols, tonal tile) -->
          <article class="hy-tile hy-tile--narrow hy-tile--tonal">
            <div class="hy-tile__icon" aria-hidden="true">
              <IconShieldLock :size="20" :stroke="1.75" />
            </div>
            <h3>Always ready. Never in the way.</h3>
            <p>
              Henyali stays quiet in the Windows system tray with a single-instance guard and optional
              login startup. Copy actions exclude Windows Clipboard History (<code>Win+V</code>) and clear
              automatically after 30 seconds.
            </p>
            <div class="hy-key-list">
              <div class="hy-key-row">
                <span class="hy-key-group">
                  <kbd>Ctrl</kbd><kbd>Alt</kbd><kbd>H</kbd>
                </span>
                <span>Summon or hide vault</span>
              </div>
              <div class="hy-key-row">
                <span class="hy-key-group">
                  <kbd>Ctrl</kbd><kbd>Shift</kbd><kbd>Alt</kbd><kbd>L</kbd>
                </span>
                <span>Lock and clear memory</span>
              </div>
              <div class="hy-key-row">
                <span class="hy-key-group">
                  <kbd>Ctrl</kbd><kbd>K</kbd>
                </span>
                <span>Search pages and keys</span>
              </div>
            </div>
            <a :href="withBase('/guide/desktop-power-features')" class="hy-link-chevron hy-tile__link">
              Desktop controls
              <IconChevronRight :size="15" :stroke="2" aria-hidden="true" />
            </a>
          </article>

          <!-- Row 2 Left (5 cols, tonal tile) -->
          <article class="hy-tile hy-tile--narrow hy-tile--tonal">
            <div class="hy-tile__icon" aria-hidden="true">
              <IconLayoutGrid :size="20" :stroke="1.75" />
            </div>
            <h3>Structured pages, not flat lists.</h3>
            <p>
              Organize credentials the way you already think. Group workspaces into folders, pair masked
              secret cards with <code>.env</code> key-value tables and Markdown runbooks, and rely on
              atomic 600ms local auto-save.
            </p>
            <dl class="hy-mini-specs">
              <div>
                <dt>Auto-save</dt>
                <dd class="hy-mono">600 ms local write</dd>
              </div>
              <div>
                <dt>Clipboard clear</dt>
                <dd class="hy-mono">30 s countdown</dd>
              </div>
              <div>
                <dt>Formats</dt>
                <dd class="hy-mono">Cards, .env, Markdown</dd>
              </div>
            </dl>
            <a :href="withBase('/guide/everyday-workspace')" class="hy-link-chevron hy-tile__link">
              Workspace guide
              <IconChevronRight :size="15" :stroke="2" aria-hidden="true" />
            </a>
          </article>

          <!-- Row 2 Right (7 cols, image-led) -->
          <article class="hy-tile hy-tile--wide hy-tile--media">
            <div class="hy-tile__image">
              <img
                :src="withBase('/images/studio-recovery.png')"
                alt="Solid brushed dark-titanium precision hardware plate resting on matte obsidian surface"
                loading="lazy"
                decoding="async"
              />
            </div>
            <div class="hy-tile__body">
              <h3>Built to outlive your hardware.</h3>
              <p>
                Every vault includes a printable offline SVG QR Emergency Recovery Card backed by an
                independent <code>HKDF-SHA-256</code> 56-character Crockford Base32 key slot. Recover
                from any browser via <code>/vault</code> without installing desktop software, and revoke
                lost PCs immediately from <code>/account</code>.
              </p>
              <a :href="withBase('/guide/recovery-and-security')" class="hy-link-chevron hy-tile__link">
                Recovery architecture
                <IconChevronRight :size="15" :stroke="2" aria-hidden="true" />
              </a>
            </div>
          </article>
        </div>
      </div>
    </section>

    <!-- Section 4: Interactive AVLT v1 Byte Architecture -->
    <section class="hy-section hy-reveal">
      <div class="hy-container">
        <div class="hy-section__head">
          <h2 class="hy-section__title">Inspect every byte before it leaves your machine.</h2>
          <p class="hy-section__sub">
            Select a region of the <code>AVLT</code> v1 binary envelope to see how OpenSSL 3 and browser WebCrypto verify identical golden vectors.
          </p>
        </div>
        <CryptoEnvelopeExplorer />
      </div>
    </section>

    <!-- Section 5: Three Ways to Run -->
    <section class="hy-section hy-reveal">
      <div class="hy-container">
        <div class="hy-section__head">
          <h2 class="hy-section__title">Three ways to run. Same vault format.</h2>
          <p class="hy-section__sub">
            Start locally with zero accounts, connect an invite-only broker for your devices, or run a native server on internal infrastructure.
          </p>
        </div>

        <div class="hy-modes">
          <article v-for="mode in runModes" :key="mode.title" class="hy-mode">
            <div class="hy-mode__icon" aria-hidden="true">
              <component :is="mode.icon" :size="20" :stroke="1.75" />
            </div>
            <h3>{{ mode.title }}</h3>
            <p class="hy-mode__meta hy-mono">{{ mode.meta }}</p>
            <p class="hy-mode__body">{{ mode.body }}</p>
            <a :href="withBase(mode.href)" class="hy-link-chevron">
              {{ mode.cta }}
              <IconChevronRight :size="15" :stroke="2" aria-hidden="true" />
            </a>
          </article>
        </div>
      </div>
    </section>

    <!-- Section 6: Origin & GitHub Sponsors -->
    <section class="hy-section hy-section--last hy-reveal">
      <div class="hy-container">
        <div class="hy-origin-grid">
          <div class="hy-origin">
            <div class="hy-origin__brand">
              <img
                :src="withBase('/logo-mark.svg')"
                alt=""
                width="36"
                height="36"
                class="hy-origin__mark"
                aria-hidden="true"
              />
              <div class="hy-origin__glyph" lang="bn">হেঁয়ালি</div>
            </div>
            <h2>Named after the Bengali word for cipher.</h2>
            <p>
              Pronounced <em>hen-ya-li</em>, the word carries the meaning of a riddle kept strictly between those who hold the key.
              Henyali is released under Apache-2.0 with zero telemetry, zero ads, and 39 automated tests passing across C++20 Catch2, browser Vitest, and Deno.
            </p>
          </div>

          <div class="hy-sponsor">
            <div class="hy-sponsor__head">
              <span class="hy-sponsor__icon" aria-hidden="true">
                <IconHeart :size="18" :stroke="1.8" />
              </span>
              <h3>Sponsor on GitHub</h3>
            </div>
            <p>
              Henyali is free for personal, team, and commercial use. Sponsorship directly funds three public engineering milestones:
            </p>
            <ul class="hy-sponsor__list">
              <li>Windows Authenticode code-signing certificate</li>
              <li>Native macOS arm64 and x64 desktop build</li>
              <li>Phase 2 hardware security key (FIDO2) unlock</li>
            </ul>
            <a
              href="https://github.com/sponsors/madlybong"
              target="_blank"
              rel="noopener noreferrer"
              class="hy-btn hy-btn--secondary"
            >
              Sponsor on GitHub
              <IconArrowUpRight :size="15" :stroke="2" aria-hidden="true" />
            </a>
          </div>
        </div>
      </div>
    </section>
  </main>
</template>

<style scoped>
.hy-landing {
  background: var(--hy-canvas);
  color: var(--hy-text);
  overflow-x: clip;
}

.hy-container {
  width: 100%;
  max-width: 1120px;
  margin: 0 auto;
  padding: 0 24px;
}

/* Section 1: Hero */
.hy-hero {
  padding: 84px 0 40px;
}

.hy-hero__copy {
  max-width: 780px;
  text-align: center;
  margin: 0 auto;
}

.hy-hero__title {
  margin: 0;
  font-size: clamp(2.75rem, 6.2vw, 4.75rem);
  font-weight: 600;
  letter-spacing: -0.042em;
  line-height: 1.04;
  color: var(--hy-text);
}

.hy-hero__sub {
  margin: 22px auto 0;
  max-width: 600px;
  font-size: clamp(1.05rem, 1.8vw, 1.25rem);
  line-height: 1.5;
  letter-spacing: -0.012em;
  color: var(--hy-text-2);
}

.hy-hero__actions {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  justify-content: center;
  gap: 22px;
  margin-top: 32px;
}

.hy-hero__note {
  margin: 18px 0 0;
  font-size: 13px;
  color: var(--hy-text-3);
}

.hy-hero__stage {
  max-width: 1180px;
  margin: 48px auto 0;
  padding: 0 24px;
}

.hy-hero__frame {
  border-radius: var(--hy-radius-xl);
  overflow: hidden;
  background: #0a0a0c;
  border: 1px solid var(--hy-hairline);
}

.hy-hero__frame img {
  display: block;
  width: 100%;
  height: auto;
  aspect-ratio: 16 / 9;
  object-fit: cover;
}

/* Shared Buttons & Links */
.hy-btn {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  gap: 7px;
  height: 44px;
  padding: 0 24px;
  border-radius: 999px;
  font-size: 14.5px;
  font-weight: 500;
  letter-spacing: -0.01em;
  text-decoration: none !important;
  transition: background-color 160ms ease, border-color 160ms ease, transform 160ms ease;
}

.hy-btn--primary {
  background: var(--hy-accent-fill);
  color: #ffffff !important;
}

.hy-btn--primary:hover {
  background: var(--hy-accent-fill-hover);
  transform: translateY(-1px);
}

.hy-btn--secondary {
  background: var(--hy-surface-2);
  color: var(--hy-text) !important;
  border: 1px solid var(--hy-hairline);
}

.hy-btn--secondary:hover {
  background: var(--hy-surface-hover);
  border-color: var(--hy-accent-ring);
}

.hy-link-chevron {
  display: inline-flex;
  align-items: center;
  gap: 3px;
  font-size: 14.5px;
  font-weight: 500;
  letter-spacing: -0.01em;
  color: var(--hy-accent) !important;
  text-decoration: none !important;
  transition: color 150ms ease, gap 150ms ease;
}

.hy-link-chevron:hover {
  color: var(--hy-accent-hover) !important;
  gap: 6px;
}

/* Sections */
.hy-section {
  padding: 88px 0;
}

.hy-section--last {
  padding-bottom: 112px;
}

.hy-section__head {
  max-width: 680px;
  margin-bottom: 40px;
}

.hy-section__title {
  margin: 0;
  font-size: clamp(1.85rem, 3.6vw, 2.75rem);
  font-weight: 600;
  letter-spacing: -0.035em;
  line-height: 1.1;
  color: var(--hy-text);
}

.hy-section__sub {
  margin: 14px 0 0;
  font-size: 16.5px;
  line-height: 1.55;
  color: var(--hy-text-2);
}

.hy-section__sub code {
  font-family: var(--vp-font-family-mono);
  font-size: 0.9em;
  padding: 2px 6px;
  border-radius: 6px;
  background: var(--hy-surface);
  color: var(--hy-text);
}

/* Section 2: Measured Engineering Strip */
.hy-metrics {
  display: grid;
  grid-template-columns: repeat(4, 1fr);
  gap: 14px;
}

.hy-metric {
  padding: 24px;
  border-radius: var(--hy-radius-lg);
  background: var(--hy-surface);
}

.hy-metric__value {
  font-size: clamp(1.45rem, 2.4vw, 1.9rem);
  font-weight: 600;
  letter-spacing: -0.03em;
  color: var(--hy-text);
}

.hy-metric__label {
  margin: 10px 0 0;
  font-size: 13px;
  line-height: 1.5;
  color: var(--hy-text-2);
}

/* Section 3: Asymmetric 4-Cell Editorial Bento */
.hy-bento {
  display: grid;
  grid-template-columns: repeat(12, 1fr);
  gap: 16px;
}

.hy-tile {
  border-radius: var(--hy-radius-xl);
  background: var(--hy-surface);
  overflow: hidden;
  display: flex;
  flex-direction: column;
}

.hy-tile--wide {
  grid-column: span 7;
}

.hy-tile--narrow {
  grid-column: span 5;
}

.hy-tile--media .hy-tile__image {
  background: #0a0a0c;
  overflow: hidden;
}

.hy-tile--media img {
  display: block;
  width: 100%;
  height: auto;
  aspect-ratio: 4 / 3;
  object-fit: cover;
  max-height: 330px;
}

.hy-tile__body {
  padding: 28px 30px 30px;
  display: flex;
  flex-direction: column;
  flex: 1;
}

.hy-tile--tonal {
  padding: 30px;
  justify-content: flex-start;
}

.hy-tile__icon {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  width: 40px;
  height: 40px;
  border-radius: 12px;
  background: var(--hy-accent-soft);
  color: var(--hy-accent);
  margin-bottom: 20px;
}

.hy-tile h3 {
  margin: 0;
  font-size: 1.35rem;
  font-weight: 600;
  letter-spacing: -0.025em;
  line-height: 1.22;
  color: var(--hy-text);
}

.hy-tile p {
  margin: 12px 0 0;
  font-size: 14.5px;
  line-height: 1.6;
  color: var(--hy-text-2);
}

.hy-tile p code {
  font-family: var(--vp-font-family-mono);
  font-size: 0.88em;
  padding: 1px 5px;
  border-radius: 5px;
  background: var(--hy-surface-2);
  color: var(--hy-text);
}

.hy-tile__link {
  margin-top: auto;
  padding-top: 22px;
}

/* Keycap list inside tonal tile */
.hy-key-list {
  display: flex;
  flex-direction: column;
  gap: 12px;
  margin-top: 24px;
  padding-top: 20px;
  border-top: 1px solid var(--hy-hairline);
}

.hy-key-row {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
  font-size: 13px;
  color: var(--hy-text-2);
}

.hy-key-group {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  flex-shrink: 0;
}

.hy-key-group kbd {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  min-width: 26px;
  height: 24px;
  padding: 0 7px;
  border-radius: 7px;
  font-family: var(--vp-font-family-mono);
  font-size: 11px;
  font-weight: 500;
  color: var(--hy-text);
  background: var(--hy-surface-2);
  border: 1px solid var(--hy-hairline);
}

/* Mini specs inside tonal tile */
.hy-mini-specs {
  margin: 24px 0 0;
  padding-top: 20px;
  border-top: 1px solid var(--hy-hairline);
  display: flex;
  flex-direction: column;
  gap: 12px;
}

.hy-mini-specs > div {
  display: flex;
  justify-content: space-between;
  gap: 12px;
  font-size: 13px;
}

.hy-mini-specs dt {
  color: var(--hy-text-3);
}

.hy-mini-specs dd {
  margin: 0;
  color: var(--hy-text);
  font-weight: 500;
}

/* Section 5: Three Ways to Run (hairline-top typographic columns) */
.hy-modes {
  display: grid;
  grid-template-columns: repeat(3, 1fr);
  gap: 32px;
}

.hy-mode {
  padding-top: 24px;
  border-top: 1px solid var(--hy-hairline);
  display: flex;
  flex-direction: column;
  align-items: flex-start;
}

.hy-mode__icon {
  color: var(--hy-accent);
  margin-bottom: 16px;
}

.hy-mode h3 {
  margin: 0;
  font-size: 1.2rem;
  font-weight: 600;
  letter-spacing: -0.02em;
  color: var(--hy-text);
}

.hy-mode__meta {
  margin: 6px 0 0;
  font-size: 12px;
  color: var(--hy-text-3);
}

.hy-mode__body {
  margin: 14px 0 22px;
  font-size: 14.5px;
  line-height: 1.62;
  color: var(--hy-text-2);
  flex: 1;
}

/* Section 6: Origin & Sponsors */
.hy-origin-grid {
  display: grid;
  grid-template-columns: 1.1fr 0.9fr;
  gap: 36px;
  align-items: center;
  padding-top: 48px;
  border-top: 1px solid var(--hy-hairline);
}

.hy-origin__brand {
  display: flex;
  align-items: center;
  gap: 12px;
  margin-bottom: 12px;
}

.hy-origin__mark {
  display: block;
  width: 36px;
  height: 36px;
  flex-shrink: 0;
}

.hy-origin__glyph {
  font-size: 2rem;
  font-weight: 600;
  color: var(--hy-accent);
  line-height: 1;
}

.hy-origin h2 {
  margin: 0;
  font-size: clamp(1.6rem, 2.8vw, 2.15rem);
  font-weight: 600;
  letter-spacing: -0.03em;
  line-height: 1.15;
  color: var(--hy-text);
}

.hy-origin p {
  margin: 14px 0 0;
  font-size: 15px;
  line-height: 1.65;
  color: var(--hy-text-2);
  max-width: 520px;
}

.hy-sponsor {
  padding: 30px;
  border-radius: var(--hy-radius-xl);
  background: var(--hy-surface);
  border: 1px solid var(--hy-hairline);
}

.hy-sponsor__head {
  display: flex;
  align-items: center;
  gap: 10px;
}

.hy-sponsor__icon {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  width: 32px;
  height: 32px;
  border-radius: 10px;
  background: var(--hy-accent-soft);
  color: var(--hy-accent);
}

.hy-sponsor h3 {
  margin: 0;
  font-size: 1.15rem;
  font-weight: 600;
  letter-spacing: -0.02em;
  color: var(--hy-text);
}

.hy-sponsor p {
  margin: 12px 0 14px;
  font-size: 14px;
  line-height: 1.6;
  color: var(--hy-text-2);
}

.hy-sponsor__list {
  margin: 0 0 22px;
  padding-left: 18px;
  display: flex;
  flex-direction: column;
  gap: 6px;
  font-size: 13.5px;
  color: var(--hy-text);
}

/* Responsive */
@media (max-width: 960px) {
  .hy-metrics {
    grid-template-columns: repeat(2, 1fr);
  }

  .hy-tile--wide,
  .hy-tile--narrow {
    grid-column: span 12;
  }

  .hy-modes {
    grid-template-columns: 1fr;
    gap: 28px;
  }

  .hy-origin-grid {
    grid-template-columns: 1fr;
  }
}

@media (max-width: 767px) {
  .hy-container,
  .hy-hero__stage {
    padding: 0 18px;
  }

  .hy-hero {
    padding: 56px 0 24px;
  }

  .hy-hero__stage {
    margin-top: 32px;
  }

  .hy-hero__frame {
    border-radius: var(--hy-radius-lg);
  }

  .hy-section {
    padding: 56px 0;
  }

  .hy-section--last {
    padding-bottom: 72px;
  }

  .hy-metrics {
    grid-template-columns: 1fr;
  }

  .hy-tile__body,
  .hy-tile--tonal,
  .hy-sponsor {
    padding: 24px;
  }

  .hy-key-row {
    flex-direction: column;
    align-items: flex-start;
    gap: 6px;
  }
}
</style>
