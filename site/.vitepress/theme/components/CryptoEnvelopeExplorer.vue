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
    spec: 'Magic "AVLT" (4 B) + Version u16 (2 B) + Header Length u32 (4 B)',
    details:
      'Rejects corrupt, truncated, or wrong-format files before allocating memory or running Argon2id.',
    parity: 'Identical big-endian DataView / C++20 wire framing.',
  },
  {
    id: 'header',
    label: 'AAD Header & Key Slots',
    size: 'JSON · Auth',
    flex: 3,
    title: 'Authenticated Header & Multi-Slot DEK Wrapping',
    spec: 'Argon2id (m=64 MiB, t=3, p=1) + HKDF-SHA-256 recovery slot',
    details:
      'Both your passphrase slot and your Emergency Recovery Key slot independently wrap the same 256-bit random DEK. Rotating your passphrase never re-encrypts the vault body.',
    parity: 'Verified bit-for-bit across OpenSSL 3.5 & hash-wasm Argon2id WASM.',
  },
  {
    id: 'payload',
    label: 'AES-256-GCM Ciphertext',
    size: 'gzip · Encrypted',
    flex: 4.5,
    title: 'Compressed Encrypted Vault Body',
    spec: 'AES-256-GCM · 96-bit CSPRNG IV per save · 64 MiB zip-bomb guard',
    details:
      'All Notion-style pages, masked secrets, .env tables, checklists, folders, and history are gzip-compressed and sealed with a unique HKDF-SHA-256 payload subkey.',
    parity: 'Matches SubtleCrypto AES-GCM output (ciphertext || tag) directly.',
  },
  {
    id: 'tag',
    label: 'GCM Tag',
    size: '16 B',
    flex: 1.3,
    title: '128-Bit Authentication Tag',
    spec: 'Authenticated over BOTH header bytes (AAD) and ciphertext',
    details:
      'Flipping even a single bit anywhere in vault.v1.enc causes decryption to fail immediately — protecting against silent disk corruption or tampering.',
    parity: 'Enforced identically by OpenSSL EVP & browser WebCrypto.',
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
        <IconShieldLock :size="18" :stroke="1.8" class="hy-crypto__accent" />
        <strong>{{ selected.title }}</strong>
        <code class="hy-crypto__spec hy-mono">{{ selected.spec }}</code>
      </div>
      <p class="hy-crypto__desc">{{ selected.details }}</p>
      <div class="hy-crypto__parity">Cross-language parity: {{ selected.parity }}</div>
    </div>

    <div class="hy-crypto__trust">
      <div class="hy-crypto__trust-card">
        <div class="hy-crypto__trust-title">
          <IconDeviceDesktop :size="16" :stroke="1.8" class="hy-crypto__accent" />
          Your PC / Browser
        </div>
        <p>Plaintext exists only in locked RAM (<code>VirtualLock</code> + <code>OPENSSL_cleanse</code>). Wiped on lock, Windows lock, or quit.</p>
      </div>
      <div class="hy-crypto__trust-card">
        <div class="hy-crypto__trust-title">
          <IconBrandGoogleDrive :size="16" :stroke="1.8" class="hy-crypto__accent" />
          Your Google Drive
        </div>
        <p>Stores opaque <code>vault.v1.enc</code> + <code>vault.v1.prev.enc</code> strictly in your hidden <code>appDataFolder</code>. Direct client HTTPS.</p>
      </div>
      <div class="hy-crypto__trust-card">
        <div class="hy-crypto__trust-title">
          <IconServer :size="16" :stroke="1.8" class="hy-crypto__accent" />
          Optional Self-Hosted Broker
        </div>
        <p>Zero vault bytes ever pass through. Handles only invite-only OAuth tokens, device revocation, and revision heartbeats.</p>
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
  gap: 6px;
  width: 100%;
}
.hy-crypto__seg {
  display: flex;
  flex-direction: column;
  align-items: flex-start;
  justify-content: center;
  gap: 3px;
  padding: 13px 14px;
  border-radius: var(--hy-radius-md);
  border: 1px solid var(--hy-border-strong);
  background: var(--hy-panel);
  color: var(--hy-text-2);
  text-align: left;
  cursor: pointer;
  min-width: 0;
  transition: border-color 0.15s ease, background 0.15s ease, transform 0.12s ease;
}
.hy-crypto__seg:hover { border-color: var(--hy-accent-border); color: var(--hy-text); }
.hy-crypto__seg.is-active {
  background: var(--hy-accent-soft);
  border-color: var(--hy-accent);
  color: var(--hy-text);
  transform: translateY(-1px);
}
.hy-crypto__seg-label {
  font-size: 12.5px;
  font-weight: 600;
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
  width: 100%;
}
.hy-crypto__seg-size {
  font-size: 10.5px;
  color: var(--hy-text-3);
}
.hy-crypto__seg.is-active .hy-crypto__seg-size { color: var(--hy-accent); }
.hy-crypto__panel {
  padding: 20px 22px;
  border-radius: var(--hy-radius-md);
  border: 1px solid var(--hy-border);
  background: var(--hy-panel);
}
.hy-crypto__panel-head {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 10px;
}
.hy-crypto__accent { color: var(--hy-accent); flex-shrink: 0; }
.hy-crypto__panel-head strong { font-size: 15px; color: var(--hy-text); }
.hy-crypto__spec {
  margin-left: auto;
  padding: 3px 9px;
  border-radius: 6px;
  font-size: 11px;
  background: var(--hy-elevated);
  border: 1px solid var(--hy-border);
  color: var(--hy-text-2);
}
.hy-crypto__desc {
  margin: 10px 0 12px;
  font-size: 14px;
  line-height: 1.6;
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
  gap: 12px;
}
.hy-crypto__trust-card {
  padding: 16px;
  border-radius: var(--hy-radius-md);
  border: 1px solid var(--hy-border);
  background: var(--hy-panel);
}
.hy-crypto__trust-title {
  display: flex;
  align-items: center;
  gap: 7px;
  font-size: 13px;
  font-weight: 600;
  color: var(--hy-text);
  margin-bottom: 6px;
}
.hy-crypto__trust-card p {
  margin: 0;
  font-size: 12.5px;
  line-height: 1.55;
  color: var(--hy-text-2);
}
.hy-crypto__trust-card code {
  font-size: 11px;
  padding: 1px 4px;
  border-radius: 4px;
  background: var(--hy-elevated);
}

@media (max-width: 768px) {
  .hy-crypto__bar { flex-direction: column; }
  .hy-crypto__spec { margin-left: 0; }
  .hy-crypto__trust { grid-template-columns: 1fr; }
}
</style>
