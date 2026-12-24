<script setup lang="ts">
import { computed, ref } from 'vue'
import { IconBrandGoogleDrive, IconDeviceDesktop, IconServer, IconShieldLock } from '@tabler/icons-vue'

interface EnvelopeSegment {
  id: string
  label: string
  size: string
  flex: number
  title: string
  spec: string
  details: string
  parity: string
}

const segments: EnvelopeSegment[] = [
  {
    id: 'prefix',
    label: 'AVLT v1',
    size: '10 B',
    flex: 1.2,
    title: 'Binary Format Prefix',
    spec: 'Magic "AVLT" (4 B) + Version u16 LE (2 B) + Header Length u32 LE (4 B)',
    details:
      'Rejects corrupt, truncated, or wrong-format files before allocating buffers or running Argon2id.',
    parity: 'Identical wire framing in C++20 and browser DataView.',
  },
  {
    id: 'header',
    label: 'AAD Header & Key Slots',
    size: 'JSON (Auth)',
    flex: 3,
    title: 'Authenticated Header and Dual Key Slots',
    spec: 'Argon2id (m=64 MiB, t=3, p=1) + HKDF-SHA-256 recovery slot',
    details:
      'Your passphrase slot and your Emergency Recovery Key slot independently wrap the same random 256-bit DEK. Changing your passphrase never re-encrypts the vault body.',
    parity: 'Verified bit-for-bit across OpenSSL 3 and hash-wasm Argon2id.',
  },
  {
    id: 'payload',
    label: 'AES-256-GCM Ciphertext',
    size: 'gzip (Encrypted)',
    flex: 4.5,
    title: 'Compressed Encrypted Vault Body',
    spec: 'AES-256-GCM, 96-bit CSPRNG IV per save, 64 MiB expansion guard',
    details:
      'Folders, secret cards, .env tables, Markdown notes, and revision history are gzip-compressed and sealed with a unique HKDF-SHA-256 payload subkey.',
    parity: 'Matches SubtleCrypto AES-GCM output directly.',
  },
  {
    id: 'tag',
    label: 'GCM Tag',
    size: '16 B',
    flex: 1.3,
    title: '128-Bit Authentication Tag',
    spec: 'Authenticated over both header bytes (AAD) and ciphertext',
    details:
      'Modifying a single bit anywhere in vault.v1.enc causes decryption to fail immediately, guarding against silent corruption or tampering.',
    parity: 'Enforced identically by OpenSSL EVP and browser WebCrypto.',
  },
]

const selectedId = ref('header')
const selected = computed(() => segments.find((s) => s.id === selectedId.value) ?? segments[1]!)
</script>

<template>
  <div class="hy-crypto">
    <div class="hy-crypto__bar" role="tablist" aria-label="AVLT v1 binary envelope layout">
      <button
        v-for="seg in segments"
        :key="seg.id"
        type="button"
        role="tab"
        :aria-selected="selectedId === seg.id"
        class="hy-crypto__seg"
        :class="{ 'is-active': selectedId === seg.id }"
        :style="{ flex: seg.flex }"
        @click="selectedId = seg.id"
      >
        <span class="hy-crypto__seg-label">{{ seg.label }}</span>
        <span class="hy-crypto__seg-size hy-mono">{{ seg.size }}</span>
      </button>
    </div>

    <div class="hy-crypto__panel">
      <div class="hy-crypto__panel-head">
        <span class="hy-crypto__icon-wrap" aria-hidden="true">
          <IconShieldLock :size="16" :stroke="1.8" />
        </span>
        <strong>{{ selected.title }}</strong>
        <code class="hy-crypto__spec hy-mono">{{ selected.spec }}</code>
      </div>
      <p class="hy-crypto__desc">{{ selected.details }}</p>
      <div class="hy-crypto__parity">{{ selected.parity }}</div>
    </div>

    <div class="hy-crypto__trust">
      <div class="hy-crypto__trust-card">
        <div class="hy-crypto__trust-title">
          <IconDeviceDesktop :size="16" :stroke="1.75" class="hy-crypto__accent" />
          <span>Your PC or Browser</span>
        </div>
        <p>Plaintext exists only in memory during unlock, cleared with <code>OPENSSL_cleanse</code> on lock, sleep, or exit.</p>
      </div>
      <div class="hy-crypto__trust-card">
        <div class="hy-crypto__trust-title">
          <IconBrandGoogleDrive :size="16" :stroke="1.75" class="hy-crypto__accent" />
          <span>Your Google Drive</span>
        </div>
        <p>Stores opaque <code>vault.v1.enc</code> and <code>vault.v1.prev.enc</code> inside your hidden <code>appDataFolder</code> via direct HTTPS.</p>
      </div>
      <div class="hy-crypto__trust-card">
        <div class="hy-crypto__trust-title">
          <IconServer :size="16" :stroke="1.75" class="hy-crypto__accent" />
          <span>Optional OAuth Broker</span>
        </div>
        <p>Zero vault bytes pass through. Handles only invite-only OAuth tokens, device revocation, and revision metadata.</p>
      </div>
    </div>
  </div>
</template>

<style scoped>
.hy-crypto {
  display: flex;
  flex-direction: column;
  gap: 14px;
  margin: 24px 0;
}

.hy-crypto__bar {
  display: flex;
  gap: 8px;
  width: 100%;
}

.hy-crypto__seg {
  display: flex;
  flex-direction: column;
  align-items: flex-start;
  justify-content: center;
  gap: 4px;
  padding: 15px 16px;
  border-radius: var(--hy-radius-md);
  border: 1px solid var(--hy-hairline);
  background: var(--hy-surface);
  color: var(--hy-text-2);
  text-align: left;
  cursor: pointer;
  min-width: 0;
  transition: background-color 160ms ease, border-color 160ms ease, color 160ms ease;
}

.hy-crypto__seg:hover {
  background: var(--hy-surface-hover);
  color: var(--hy-text);
}

.hy-crypto__seg.is-active {
  background: var(--hy-accent-soft);
  border-color: var(--hy-accent);
  color: var(--hy-text);
}

.hy-crypto__seg-label {
  font-size: 13px;
  font-weight: 600;
  letter-spacing: -0.01em;
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
  width: 100%;
}

.hy-crypto__seg-size {
  font-size: 11px;
  color: var(--hy-text-3);
}

.hy-crypto__seg.is-active .hy-crypto__seg-size {
  color: var(--hy-accent);
}

.hy-crypto__panel {
  padding: 24px 26px;
  border-radius: var(--hy-radius-lg);
  background: var(--hy-surface);
  border: 1px solid var(--hy-hairline);
}

.hy-crypto__panel-head {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 10px;
}

.hy-crypto__icon-wrap {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  width: 28px;
  height: 28px;
  border-radius: 9px;
  background: var(--hy-accent-soft);
  color: var(--hy-accent);
  flex-shrink: 0;
}

.hy-crypto__accent {
  color: var(--hy-accent);
  flex-shrink: 0;
}

.hy-crypto__panel-head strong {
  font-size: 16px;
  font-weight: 600;
  letter-spacing: -0.015em;
  color: var(--hy-text);
}

.hy-crypto__spec {
  margin-left: auto;
  padding: 4px 10px;
  border-radius: 8px;
  font-size: 11px;
  background: var(--hy-surface-2);
  border: 1px solid var(--hy-hairline);
  color: var(--hy-text-2);
}

.hy-crypto__desc {
  margin: 12px 0 14px;
  font-size: 14.5px;
  line-height: 1.65;
  color: var(--hy-text-2);
}

.hy-crypto__parity {
  font-family: var(--vp-font-family-mono);
  font-size: 11.5px;
  color: var(--hy-accent);
}

.hy-crypto__trust {
  display: grid;
  grid-template-columns: repeat(3, 1fr);
  gap: 14px;
}

.hy-crypto__trust-card {
  padding: 20px;
  border-radius: var(--hy-radius-lg);
  background: var(--hy-surface);
  border: 1px solid var(--hy-hairline-soft);
}

.hy-crypto__trust-title {
  display: flex;
  align-items: center;
  gap: 8px;
  font-size: 13.5px;
  font-weight: 600;
  letter-spacing: -0.01em;
  color: var(--hy-text);
  margin-bottom: 8px;
}

.hy-crypto__trust-card p {
  margin: 0;
  font-size: 13px;
  line-height: 1.6;
  color: var(--hy-text-2);
}

.hy-crypto__trust-card code {
  font-size: 11.5px;
  padding: 1px 5px;
  border-radius: 5px;
  background: var(--hy-surface-2);
  color: var(--hy-text);
}

@media (max-width: 767px) {
  .hy-crypto__bar {
    flex-direction: column;
  }

  .hy-crypto__spec {
    margin-left: 0;
  }

  .hy-crypto__trust {
    grid-template-columns: 1fr;
  }
}
</style>
