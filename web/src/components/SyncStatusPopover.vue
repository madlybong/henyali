<script setup lang="ts">
import { computed, onBeforeUnmount, onMounted, ref } from 'vue'
import {
  AlertTriangle,
  ArrowLeftRight,
  CheckCircle2,
  Cloud,
  CloudOff,
  ExternalLink,
  HardDrive,
  RefreshCw,
  ShieldCheck,
  XCircle,
} from 'lucide-vue-next'
import { PopoverContent, PopoverPortal, PopoverRoot, PopoverTrigger } from 'reka-ui'
import { useVaultStore } from '@/stores/vaultStore'
import { useUiStore } from '@/stores/uiStore'

const vault = useVaultStore()
const ui = useUiStore()
const open = ref(false)
const nowTick = ref(Date.now())
let tickTimer: ReturnType<typeof setInterval> | null = null

onMounted(() => {
  tickTimer = globalThis.setInterval(() => {
    nowTick.value = Date.now()
  }, 30_000)
})

onBeforeUnmount(() => {
  if (tickTimer !== null) globalThis.clearInterval(tickTimer)
})

function formatRelative(iso?: string | null): string {
  if (!iso) return 'Never'
  const t = Date.parse(iso)
  if (!Number.isFinite(t)) return 'Unknown'
  const diffSec = Math.max(0, Math.floor((nowTick.value - t) / 1000))
  if (diffSec < 15) return 'Just now'
  if (diffSec < 60) return `${diffSec}s ago`
  const diffMin = Math.floor(diffSec / 60)
  if (diffMin < 60) return `${diffMin}m ago`
  const diffHr = Math.floor(diffMin / 60)
  if (diffHr < 24) return `${diffHr}h ago`
  const diffDay = Math.floor(diffHr / 24)
  return `${diffDay}d ago`
}

function formatBytes(n?: number): string {
  if (!n || n <= 0) return '—'
  if (n < 1024) return `${n} B`
  if (n < 1024 * 1024) return `${(n / 1024).toFixed(1)} KB`
  return `${(n / (1024 * 1024)).toFixed(2)} MB`
}

const cardUi = computed(() => {
  const s = vault.syncState
  const rel = formatRelative(vault.meta.last_sync_at)
  switch (s) {
    case 'synced':
      return {
        label: `Synced · ${rel}`,
        dotClass: 'bg-accent',
        icon: CheckCircle2,
        iconClass: 'text-accent',
        borderClass: 'border-accent/25',
      }
    case 'syncing':
      return {
        label: 'Syncing with Drive...',
        dotClass: 'bg-accent animate-pulse',
        icon: RefreshCw,
        iconClass: 'text-accent animate-spin',
        borderClass: 'border-accent/40',
      }
    case 'pending_local':
      return {
        label: 'Saved locally · Syncing soon',
        dotClass: 'bg-warning',
        icon: Cloud,
        iconClass: 'text-warning',
        borderClass: 'border-warning/30',
      }
    case 'offline':
      return {
        label: 'Offline · Saved locally',
        dotClass: 'bg-text-muted',
        icon: CloudOff,
        iconClass: 'text-text-muted',
        borderClass: 'border-border-subtle',
      }
    case 'conflict':
      return {
        label: 'Sync conflict · Review',
        dotClass: 'bg-warning',
        icon: AlertTriangle,
        iconClass: 'text-warning',
        borderClass: 'border-warning/50',
      }
    case 'error':
      return {
        label: 'Sync paused · Reconnect',
        dotClass: 'bg-danger',
        icon: XCircle,
        iconClass: 'text-danger',
        borderClass: 'border-danger/40',
      }
    case 'not_connected':
    default:
      return {
        label: 'Local only · Enable backup',
        dotClass: 'bg-text-muted/60',
        icon: Cloud,
        iconClass: 'text-text-muted',
        borderClass: 'border-border-subtle',
      }
  }
})

const hasHashes = computed(() => Boolean(vault.meta.local_sha256 && vault.meta.remote_sha256))
const hashesMatch = computed(
  () => hasHashes.value && vault.meta.local_sha256 === vault.meta.remote_sha256,
)

async function handleSyncClick(): Promise<void> {
  if (!vault.auth.authenticated) {
    open.value = false
    const outcome = await vault.startGoogleLogin()
    if (outcome === 'needs_setup') {
      ui.googleSetupOpen = true
    } else {
      ui.toast('Finish signing in in your browser', 'info')
    }
    return
  }
  try {
    const res = await vault.syncNow()
    ui.toast(
      'Synced with Google Drive',
      res.conflictCount ? 'warning' : 'success',
      res.conflictCount ? `${res.conflictCount} conflict copy saved for review` : undefined,
    )
  } catch (e) {
    ui.toast('Could not sync right now', 'error', e instanceof Error ? e.message : String(e))
  }
}

function openConflicts(): void {
  open.value = false
  vault.navFilter = { kind: 'conflicts' }
}

async function openAccountPortal(): Promise<void> {
  const base = vault.auth.broker_url || vault.desktopPrefs?.cloud_auth_url
  if (!base) {
    open.value = false
    ui.settingsOpen = true
    return
  }
  const url = `${base.replace(/\/+$/, '')}/account`
  open.value = false
  await vault.openExternalUrl(url)
}

function openFromExternal(): void {
  open.value = true
}

defineExpose({ openFromExternal })
</script>

<template>
  <PopoverRoot v-model:open="open">
    <PopoverTrigger as-child>
      <button
        type="button"
        class="w-full rounded-xl border bg-bg-elevated p-2.5 text-left transition hover:border-border-strong cursor-pointer"
        :class="cardUi.borderClass"
      >
        <div class="flex items-center justify-between gap-2 text-[11px]">
          <span class="flex min-w-0 items-center gap-1.5 font-medium text-text-primary">
            <component :is="cardUi.icon" class="h-3.5 w-3.5 shrink-0" :class="cardUi.iconClass" />
            <span class="truncate">{{ vault.auth.authenticated ? 'Google Drive' : 'Drive Backup' }}</span>
          </span>
          <span class="h-2 w-2 shrink-0 rounded-full" :class="cardUi.dotClass" />
        </div>
        <div class="mt-0.5 truncate text-[10.5px] font-medium text-text-secondary">
          {{ cardUi.label }}
        </div>
        <div v-if="vault.auth.authenticated && vault.auth.user?.email" class="mt-0.5 truncate text-[10px] text-text-muted">
          {{ vault.auth.user.email }}
        </div>
      </button>
    </PopoverTrigger>

    <PopoverPortal>
      <PopoverContent
        side="top"
        align="start"
        :side-offset="8"
        class="z-50 w-[340px] rounded-2xl border border-border-strong bg-bg-panel p-4 shadow-2xl"
      >
        <div class="mb-3 flex items-center justify-between">
          <div>
            <h3 class="text-xs font-semibold text-text-primary">Local Vault &harr; Google Drive</h3>
            <p class="text-[11px] text-text-muted">{{ cardUi.label }}</p>
          </div>
          <span
            v-if="vault.rollbackWarning"
            class="inline-flex items-center gap-1 rounded-full bg-warning-soft px-2 py-0.5 text-[10px] font-semibold text-warning"
          >
            <AlertTriangle class="h-3 w-3" />
            Rollback check
          </span>
        </div>

        <!-- Side-by-side comparison -->
        <div class="grid grid-cols-[1fr_auto_1fr] items-stretch gap-2 rounded-xl border border-border-subtle bg-bg-elevated p-3 text-[11px]">
          <div class="min-w-0 space-y-1">
            <div class="flex items-center gap-1.5 font-semibold text-text-primary">
              <HardDrive class="h-3.5 w-3.5 text-accent" />
              This PC
            </div>
            <div class="text-text-secondary">
              Rev #{{ vault.meta.local_revision ?? vault.doc?.revision ?? 0 }}
            </div>
            <div class="text-text-muted">{{ formatBytes(vault.meta.local_size_bytes) }}</div>
            <div class="text-[10px] text-text-muted">
              Saved {{ formatRelative(vault.meta.local_updated_at || vault.doc?.updated_at) }}
            </div>
          </div>

          <div class="flex items-center justify-center text-text-muted">
            <ArrowLeftRight
              class="h-4 w-4"
              :class="hashesMatch ? 'text-accent' : vault.syncState === 'conflict' ? 'text-warning' : 'text-text-muted'"
            />
          </div>

          <div class="min-w-0 space-y-1">
            <div class="flex items-center gap-1.5 font-semibold text-text-primary">
              <Cloud class="h-3.5 w-3.5" :class="vault.auth.authenticated ? 'text-accent' : 'text-text-muted'" />
              Drive
            </div>
            <template v-if="vault.auth.authenticated">
              <div class="text-text-secondary">
                Rev #{{ vault.meta.remote_revision ?? 0 }}
              </div>
              <div class="text-text-muted">{{ formatBytes(vault.meta.remote_size_bytes) }}</div>
              <div class="text-[10px] text-text-muted">
                Backed up {{ formatRelative(vault.meta.last_sync_at) }}
              </div>
            </template>
            <div v-else class="text-[10.5px] text-text-muted">Not connected</div>
          </div>
        </div>

        <!-- Integrity badges -->
        <div v-if="vault.auth.authenticated" class="mt-2.5 flex flex-wrap gap-1.5 text-[10px]">
          <span
            v-if="hasHashes"
            class="inline-flex items-center gap-1 rounded-full px-2 py-0.5 font-medium"
            :class="hashesMatch ? 'bg-accent-soft text-accent' : 'bg-warning-soft text-warning'"
          >
            <ShieldCheck class="h-3 w-3" />
            {{ hashesMatch ? 'Checksums match' : 'Local ahead of Drive' }}
          </span>
          <span
            v-if="vault.meta.has_prev_backup"
            class="inline-flex items-center gap-1 rounded-full bg-bg-elevated px-2 py-0.5 text-text-secondary"
          >
            Safety copy present
          </span>
        </div>

        <!-- Error message -->
        <div
          v-if="vault.lastSyncError"
          class="mt-2.5 rounded-lg border border-danger/30 bg-danger-soft px-2.5 py-1.5 text-[11px] text-danger"
        >
          {{ vault.lastSyncError }}
        </div>

        <!-- Recent activity -->
        <div v-if="vault.syncHistory.length > 0" class="mt-3 border-t border-border-subtle pt-2.5">
          <div class="mb-1.5 text-[10px] font-semibold uppercase tracking-wider text-text-muted">
            Recent Activity
          </div>
          <ul class="space-y-1">
            <li
              v-for="entry in vault.syncHistory.slice(0, 5)"
              :key="entry.id"
              class="flex items-center justify-between gap-2 text-[10.5px]"
            >
              <span
                class="truncate"
                :class="
                  entry.kind === 'error'
                    ? 'text-danger'
                    : entry.kind === 'conflict'
                    ? 'text-warning'
                    : 'text-text-secondary'
                "
              >
                {{ entry.message }}
              </span>
              <span class="shrink-0 font-mono text-[9.5px] text-text-muted">
                {{ formatRelative(entry.at) }}
              </span>
            </li>
          </ul>
        </div>

        <!-- Actions -->
        <div class="mt-3.5 flex flex-wrap gap-2">
          <button
            type="button"
            :disabled="vault.syncing"
            class="flex flex-1 items-center justify-center gap-1.5 rounded-lg bg-accent px-3 py-1.5 text-xs font-semibold text-slate-950 transition hover:bg-accent-hover disabled:opacity-50 cursor-pointer"
            @click="handleSyncClick"
          >
            <RefreshCw class="h-3.5 w-3.5" :class="{ 'animate-spin': vault.syncing }" />
            {{ vault.auth.authenticated ? 'Sync Now' : 'Connect Google Drive' }}
          </button>
          <button
            v-if="vault.stats.conflicts > 0"
            type="button"
            class="rounded-lg border border-warning/50 bg-warning-soft px-2.5 py-1.5 text-xs font-medium text-warning hover:opacity-90 cursor-pointer"
            @click="openConflicts"
          >
            Review
          </button>
        </div>

        <button
          v-if="vault.auth.authenticated && (vault.auth.broker_url || vault.desktopPrefs?.cloud_auth_url)"
          type="button"
          class="mt-2 flex w-full items-center justify-center gap-1.5 rounded-lg border border-border-subtle bg-bg-elevated py-1.5 text-[11px] font-medium text-text-secondary transition hover:bg-bg-hover hover:text-text-primary cursor-pointer"
          @click="openAccountPortal"
        >
          <ExternalLink class="h-3 w-3" />
          Manage Devices &amp; Security
        </button>
      </PopoverContent>
    </PopoverPortal>
  </PopoverRoot>
</template>
