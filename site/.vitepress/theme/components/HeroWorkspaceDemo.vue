<script setup lang="ts">
import { computed, onBeforeUnmount, ref } from 'vue'
import {
  IconCheck,
  IconCloudCheck,
  IconCopy,
  IconEye,
  IconEyeOff,
  IconFileText,
  IconKey,
  IconLock,
  IconSearch,
  IconServer,
  IconShieldCheck,
  IconArrowsLeftRight,
} from '@tabler/icons-vue'

interface SampleSecret {
  id: string
  label: string
  value: string
  masked: boolean
}

interface SamplePage {
  id: string
  title: string
  folder: string
  icon: 'key' | 'file' | 'server'
  note: string
  secrets: SampleSecret[]
}

const pages: SamplePage[] = [
  {
    id: 'stripe',
    title: 'Stripe Production',
    folder: 'Billing',
    icon: 'key',
    note: 'Keys for checkout webhooks & billing portal. Rotate quarterly.',
    secrets: [
      { id: 's1', label: 'SECRET_KEY', value: 'sk_demo_9f8a2e41c7b0d55e1a', masked: true },
      { id: 's2', label: 'WEBHOOK_SECRET', value: 'whsec_demo_41c2f7b8e9a0', masked: true },
    ],
  },
  {
    id: 'launch',
    title: 'Client Launch Brief',
    folder: 'Projects',
    icon: 'file',
    note: 'Staging credentials shared before Friday handoff.',
    secrets: [
      { id: 'l1', label: 'STAGING_PASSWORD', value: 'cedar-harbor-demo-84', masked: true },
      { id: 'l2', label: 'PREVIEW_URL', value: 'https://staging.example.test', masked: false },
    ],
  },
  {
    id: 'server',
    title: 'Home Server',
    folder: 'Infra',
    icon: 'server',
    note: 'Local Debian box in closet rack. SSH key auth only.',
    secrets: [
      { id: 'h1', label: 'DB_ROOT_PASS', value: 'kestrel-demo-0924-vault', masked: true },
      { id: 'h2', label: 'BACKUP_HOST', value: 'nas.local:2222', masked: false },
    ],
  },
]

const activePageId = ref('stripe')
const revealed = ref<Record<string, boolean>>({})
const copiedId = ref('')
const countdown = ref(0)
const showSyncPopover = ref(false)
const showQuickFind = ref(false)
const qfQuery = ref('')

let timer: ReturnType<typeof setInterval> | null = null

const activePage = computed(() => pages.find((p) => p.id === activePageId.value) ?? pages[0]!)

const allSecrets = computed(() =>
  pages.flatMap((p) => p.secrets.map((s) => ({ ...s, pageTitle: p.title, pageId: p.id }))),
)

const filteredQuickSecrets = computed(() => {
  const q = qfQuery.value.trim().toLowerCase()
  if (!q) return allSecrets.value
  return allSecrets.value.filter(
    (s) => s.label.toLowerCase().includes(q) || s.pageTitle.toLowerCase().includes(q),
  )
})

function toggleReveal(id: string): void {
  revealed.value[id] = !revealed.value[id]
}

function triggerCopy(secret: { id: string; label: string; value: string }): void {
  if (typeof navigator !== 'undefined' && navigator.clipboard?.writeText) {
    void navigator.clipboard.writeText(secret.value).catch(() => {})
  }
  copiedId.value = secret.id
  countdown.value = 30
  showQuickFind.value = false
  if (timer) globalThis.clearInterval(timer)
  timer = globalThis.setInterval(() => {
    countdown.value = Math.max(0, countdown.value - 1)
    if (countdown.value === 0) {
      copiedId.value = ''
      if (timer) {
        globalThis.clearInterval(timer)
        timer = null
      }
    }
  }, 1000)
}

onBeforeUnmount(() => {
  if (timer) globalThis.clearInterval(timer)
})
</script>

<template>
  <div class="hy-demo" role="region" aria-label="Interactive Henyali desktop workspace preview">
    <!-- Native Window Chrome -->
    <div class="hy-demo__bar">
      <div class="hy-demo__brand">
        <IconShieldCheck :size="14" :stroke="1.9" class="hy-demo__brand-icon" />
        <span>Henyali</span>
        <span class="hy-demo__pill">Interactive preview</span>
      </div>
      <div class="hy-demo__bar-right">
        <span class="hy-demo__hotkey"><kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>H</kbd></span>
      </div>
    </div>

    <div class="hy-demo__shell">
      <!-- Sidebar -->
      <aside class="hy-demo__side">
        <button
          type="button"
          class="hy-demo__qf-btn"
          @click="showQuickFind = !showQuickFind; showSyncPopover = false"
        >
          <IconSearch :size="13" :stroke="1.75" />
          <span>Quick Find</span>
          <kbd class="hy-demo__mini-kbd">Ctrl+K</kbd>
        </button>

        <div class="hy-demo__nav-label">Pages</div>
        <button
          v-for="p in pages"
          :key="p.id"
          type="button"
          class="hy-demo__nav-item"
          :class="{ 'is-active': activePageId === p.id }"
          @click="activePageId = p.id; showQuickFind = false"
        >
          <IconKey v-if="p.icon === 'key'" :size="14" :stroke="1.75" />
          <IconFileText v-else-if="p.icon === 'file'" :size="14" :stroke="1.75" />
          <IconServer v-else :size="14" :stroke="1.75" />
          <span>{{ p.title }}</span>
        </button>

        <div class="hy-demo__side-spacer" />

        <!-- Live Visual Drive Sync Card -->
        <button
          type="button"
          class="hy-demo__sync-card"
          @click="showSyncPopover = !showSyncPopover; showQuickFind = false"
        >
          <div class="hy-demo__sync-row">
            <span class="hy-demo__sync-left">
              <IconCloudCheck :size="14" :stroke="1.85" class="hy-demo__emerald" />
              Google Drive
            </span>
            <span class="hy-demo__dot" />
          </div>
          <div class="hy-demo__sync-sub">Synced · Just now</div>
        </button>
      </aside>

      <!-- Main Canvas -->
      <div class="hy-demo__canvas">
        <div class="hy-demo__crumb">
          <span>{{ activePage.folder }}</span>
          <span class="hy-demo__slash">/</span>
          <span>{{ activePage.title }}</span>
        </div>

        <h3 class="hy-demo__title">{{ activePage.title }}</h3>
        <p class="hy-demo__note">{{ activePage.note }}</p>

        <div class="hy-demo__secrets">
          <div v-for="s in activePage.secrets" :key="s.id" class="hy-demo__secret-card">
            <div class="hy-demo__secret-meta">
              <span class="hy-demo__secret-label">{{ s.label }}</span>
              <span class="hy-demo__secret-val hy-mono">
                {{ s.masked && !revealed[s.id] ? '••••••••••••••••••••' : s.value }}
              </span>
            </div>
            <div class="hy-demo__secret-actions">
              <button
                v-if="s.masked"
                type="button"
                class="hy-demo__icon-btn"
                :aria-label="revealed[s.id] ? 'Hide secret' : 'Reveal secret'"
                @click="toggleReveal(s.id)"
              >
                <IconEyeOff v-if="revealed[s.id]" :size="14" :stroke="1.75" />
                <IconEye v-else :size="14" :stroke="1.75" />
              </button>
              <button
                type="button"
                class="hy-demo__copy-btn"
                :class="{ 'is-copied': copiedId === s.id }"
                @click="triggerCopy(s)"
              >
                <IconCheck v-if="copiedId === s.id" :size="13" :stroke="2" />
                <IconCopy v-else :size="13" :stroke="1.75" />
                <span>{{ copiedId === s.id ? 'Copied' : 'Copy' }}</span>
              </button>
            </div>
          </div>
        </div>

        <div class="hy-demo__foot">
          <IconLock :size="12" :stroke="1.8" class="hy-demo__emerald" />
          <span>Encrypted locally · AES-256-GCM</span>
          <span v-if="countdown > 0" class="hy-demo__countdown">
            Win+V excluded · clears in {{ countdown }}s
          </span>
        </div>

        <!-- Local <-> Drive Comparison Popover -->
        <div v-if="showSyncPopover" class="hy-demo__popover">
          <div class="hy-demo__popover-head">
            <span>Local Vault</span>
            <IconArrowsLeftRight :size="13" :stroke="1.85" class="hy-demo__emerald" />
            <span>Google Drive</span>
          </div>
          <div class="hy-demo__popover-grid">
            <div>
              <div class="hy-demo__pop-k">This PC</div>
              <div class="hy-demo__pop-v hy-mono">Rev #14 · 42.4 KB</div>
            </div>
            <div>
              <div class="hy-demo__pop-k">appDataFolder</div>
              <div class="hy-demo__pop-v hy-mono">Rev #14 · 42.4 KB</div>
            </div>
          </div>
          <div class="hy-demo__pop-badges">
            <span>SHA-256 match</span>
            <span>vault.v1.prev.enc ready</span>
          </div>
        </div>

        <!-- Quick Find Overlay -->
        <div v-if="showQuickFind" class="hy-demo__qf-overlay">
          <input
            v-model="qfQuery"
            type="text"
            placeholder="Copy a secret without opening its page..."
            class="hy-demo__qf-input"
          />
          <div class="hy-demo__qf-list">
            <button
              v-for="item in filteredQuickSecrets"
              :key="item.id"
              type="button"
              class="hy-demo__qf-item"
              @click="triggerCopy(item)"
            >
              <span>
                <strong>{{ item.label }}</strong>
                <small>{{ item.pageTitle }}</small>
              </span>
              <span class="hy-demo__qf-act">Copy</span>
            </button>
          </div>
        </div>
      </div>
    </div>
  </div>
</template>

<style scoped>
.hy-demo {
  position: relative;
  border-radius: var(--hy-radius-lg);
  border: 1px solid var(--hy-border-strong);
  background: var(--hy-panel);
  box-shadow: var(--hy-shadow-lg);
  overflow: hidden;
  width: 100%;
}
.hy-demo__bar {
  display: flex;
  align-items: center;
  justify-content: space-between;
  height: 40px;
  padding: 0 14px;
  border-bottom: 1px solid var(--hy-border);
  background: var(--hy-elevated);
  font-size: 12px;
}
.hy-demo__brand {
  display: flex;
  align-items: center;
  gap: 7px;
  font-weight: 600;
  color: var(--hy-text);
}
.hy-demo__brand-icon { color: var(--hy-accent); }
.hy-demo__pill {
  padding: 2px 8px;
  border-radius: 999px;
  font-family: var(--vp-font-family-mono);
  font-size: 10px;
  font-weight: 500;
  color: var(--hy-accent);
  background: var(--hy-accent-soft);
  border: 1px solid var(--hy-accent-border);
}
.hy-demo__hotkey {
  display: inline-flex;
  align-items: center;
  gap: 3px;
  color: var(--hy-text-3);
  font-size: 11px;
}
.hy-demo__hotkey kbd {
  padding: 1px 5px;
  font-size: 10px;
}
.hy-demo__shell {
  display: grid;
  grid-template-columns: 178px 1fr;
  min-height: 356px;
}
.hy-demo__side {
  display: flex;
  flex-direction: column;
  gap: 4px;
  padding: 12px 10px;
  border-right: 1px solid var(--hy-border);
  background: color-mix(in srgb, var(--hy-elevated) 55%, var(--hy-panel));
}
.hy-demo__qf-btn {
  display: flex;
  align-items: center;
  gap: 6px;
  width: 100%;
  padding: 7px 9px;
  margin-bottom: 8px;
  border-radius: var(--hy-radius-sm);
  border: 1px solid var(--hy-border);
  background: var(--hy-panel);
  color: var(--hy-text-2);
  font-size: 11.5px;
  cursor: pointer;
}
.hy-demo__qf-btn:hover { border-color: var(--hy-accent-border); color: var(--hy-text); }
.hy-demo__mini-kbd {
  margin-left: auto;
  font-size: 9.5px;
  padding: 0 4px;
}
.hy-demo__nav-label {
  padding: 4px 8px 2px;
  font-size: 10px;
  font-weight: 600;
  text-transform: uppercase;
  letter-spacing: 0.06em;
  color: var(--hy-text-3);
}
.hy-demo__nav-item {
  display: flex;
  align-items: center;
  gap: 7px;
  width: 100%;
  padding: 7px 8px;
  border-radius: var(--hy-radius-sm);
  border: 1px solid transparent;
  background: transparent;
  color: var(--hy-text-2);
  font-size: 12px;
  font-weight: 500;
  text-align: left;
  cursor: pointer;
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}
.hy-demo__nav-item:hover { background: var(--hy-hover); color: var(--hy-text); }
.hy-demo__nav-item.is-active {
  background: var(--hy-accent-soft);
  border-color: var(--hy-accent-border);
  color: var(--hy-text);
}
.hy-demo__side-spacer { flex: 1; }
.hy-demo__sync-card {
  width: 100%;
  padding: 9px 10px;
  border-radius: var(--hy-radius-sm);
  border: 1px solid var(--hy-accent-border);
  background: var(--hy-panel);
  text-align: left;
  cursor: pointer;
}
.hy-demo__sync-card:hover { background: var(--hy-elevated); }
.hy-demo__sync-row {
  display: flex;
  align-items: center;
  justify-content: space-between;
  font-size: 11px;
  font-weight: 600;
  color: var(--hy-text);
}
.hy-demo__sync-left { display: inline-flex; align-items: center; gap: 5px; }
.hy-demo__emerald { color: var(--hy-accent); }
.hy-demo__dot {
  width: 7px;
  height: 7px;
  border-radius: 999px;
  background: var(--hy-accent);
}
.hy-demo__sync-sub {
  margin-top: 2px;
  font-size: 10.5px;
  color: var(--hy-text-2);
}
.hy-demo__canvas {
  position: relative;
  display: flex;
  flex-direction: column;
  padding: 20px 22px 16px;
  min-width: 0;
}
.hy-demo__crumb {
  display: flex;
  align-items: center;
  gap: 5px;
  font-size: 11px;
  color: var(--hy-text-3);
}
.hy-demo__slash { opacity: 0.5; }
.hy-demo__title {
  margin: 6px 0 4px;
  font-size: 20px;
  font-weight: 700;
  letter-spacing: -0.025em;
  color: var(--hy-text);
  border: none !important;
  padding: 0 !important;
}
.hy-demo__note {
  margin: 0 0 18px;
  font-size: 12.5px;
  line-height: 1.5;
  color: var(--hy-text-2);
}
.hy-demo__secrets {
  display: flex;
  flex-direction: column;
  gap: 10px;
}
.hy-demo__secret-card {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
  padding: 12px 13px;
  border-radius: var(--hy-radius-md);
  border: 1px solid var(--hy-border);
  background: var(--hy-elevated);
}
.hy-demo__secret-meta {
  display: flex;
  flex-direction: column;
  gap: 3px;
  min-width: 0;
}
.hy-demo__secret-label {
  font-family: var(--vp-font-family-mono);
  font-size: 10.5px;
  font-weight: 600;
  letter-spacing: 0.04em;
  color: var(--hy-text-3);
}
.hy-demo__secret-val {
  font-size: 12px;
  color: var(--hy-text);
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}
.hy-demo__secret-actions {
  display: flex;
  align-items: center;
  gap: 6px;
  flex-shrink: 0;
}
.hy-demo__icon-btn {
  display: grid;
  place-items: center;
  width: 28px;
  height: 28px;
  border-radius: var(--hy-radius-sm);
  border: 1px solid var(--hy-border);
  background: var(--hy-panel);
  color: var(--hy-text-2);
  cursor: pointer;
}
.hy-demo__icon-btn:hover { color: var(--hy-text); border-color: var(--hy-border-strong); }
.hy-demo__copy-btn {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  height: 28px;
  padding: 0 10px;
  border-radius: var(--hy-radius-sm);
  border: 1px solid var(--hy-border-strong);
  background: var(--hy-panel);
  color: var(--hy-text);
  font-size: 11.5px;
  font-weight: 600;
  cursor: pointer;
}
.hy-demo__copy-btn.is-copied {
  border-color: var(--hy-accent-border);
  background: var(--hy-accent-soft);
  color: var(--hy-accent);
}
.hy-demo__foot {
  margin-top: auto;
  padding-top: 16px;
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 6px;
  font-size: 11px;
  color: var(--hy-text-3);
}
.hy-demo__countdown {
  margin-left: auto;
  padding: 2px 8px;
  border-radius: 999px;
  font-family: var(--vp-font-family-mono);
  font-size: 10.5px;
  color: var(--hy-accent);
  background: var(--hy-accent-soft);
  border: 1px solid var(--hy-accent-border);
}
.hy-demo__popover {
  position: absolute;
  left: 12px;
  bottom: 12px;
  width: 268px;
  padding: 12px;
  border-radius: var(--hy-radius-md);
  border: 1px solid var(--hy-border-strong);
  background: var(--hy-panel);
  box-shadow: var(--hy-shadow-md);
  z-index: 5;
}
.hy-demo__popover-head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  font-size: 11.5px;
  font-weight: 600;
  color: var(--hy-text);
  margin-bottom: 8px;
}
.hy-demo__popover-grid {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 8px;
  padding: 8px;
  border-radius: var(--hy-radius-sm);
  background: var(--hy-elevated);
  font-size: 11px;
}
.hy-demo__pop-k { color: var(--hy-text-3); font-size: 10px; }
.hy-demo__pop-v { color: var(--hy-text); font-size: 10.5px; font-weight: 600; margin-top: 2px; }
.hy-demo__pop-badges {
  margin-top: 8px;
  display: flex;
  gap: 6px;
  font-size: 10px;
}
.hy-demo__pop-badges span {
  padding: 2px 7px;
  border-radius: 999px;
  background: var(--hy-accent-soft);
  color: var(--hy-accent);
  font-weight: 500;
}
.hy-demo__qf-overlay {
  position: absolute;
  inset: 14px;
  display: flex;
  flex-direction: column;
  padding: 12px;
  border-radius: var(--hy-radius-md);
  border: 1px solid var(--hy-border-strong);
  background: var(--hy-panel);
  box-shadow: var(--hy-shadow-lg);
  z-index: 6;
}
.hy-demo__qf-input {
  width: 100%;
  padding: 9px 11px;
  border-radius: var(--hy-radius-sm);
  border: 1px solid var(--hy-accent-border);
  background: var(--hy-elevated);
  color: var(--hy-text);
  font-size: 12.5px;
  outline: none;
}
.hy-demo__qf-list {
  margin-top: 8px;
  display: flex;
  flex-direction: column;
  gap: 4px;
  overflow-y: auto;
}
.hy-demo__qf-item {
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding: 8px 10px;
  border-radius: var(--hy-radius-sm);
  border: 1px solid transparent;
  background: transparent;
  color: var(--hy-text);
  font-size: 12px;
  text-align: left;
  cursor: pointer;
}
.hy-demo__qf-item:hover { background: var(--hy-elevated); border-color: var(--hy-border); }
.hy-demo__qf-item strong { display: block; font-family: var(--vp-font-family-mono); font-size: 11px; }
.hy-demo__qf-item small { color: var(--hy-text-3); font-size: 10.5px; }
.hy-demo__qf-act {
  font-size: 11px;
  font-weight: 600;
  color: var(--hy-accent);
}

@media (max-width: 640px) {
  .hy-demo__shell { grid-template-columns: 1fr; }
  .hy-demo__side {
    flex-direction: row;
    flex-wrap: wrap;
    border-right: none;
    border-bottom: 1px solid var(--hy-border);
  }
  .hy-demo__side-spacer, .hy-demo__nav-label { display: none; }
  .hy-demo__nav-item { width: auto; }
  .hy-demo__hotkey { display: none; }
}
</style>
