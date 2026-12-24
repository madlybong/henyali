<script setup lang="ts">
import { computed, onMounted, ref } from 'vue'
import {
  AlertTriangle,
  ArrowRight,
  CheckCircle2,
  Cloud,
  KeyRound,
  Laptop,
  LogOut,
  Monitor,
  ShieldAlert,
  ShieldCheck,
  Trash2,
} from 'lucide-vue-next'

interface AccountUser {
  sub: string
  email: string
  name: string
  picture?: string
  recovery_email?: string | null
  recovery_kit_confirmed_at?: string | null
}

interface DeviceItem {
  id: string
  device_name: string
  platform: string
  app_version: string
  last_region: string
  created_at: string
  last_seen_at: string
  revoked_at: string | null
  is_current: boolean
}

interface AuditItem {
  id: number
  event_type: string
  region: string
  details_json: Record<string, unknown>
  created_at: string
}

interface VaultHealth {
  recovery_kit_confirmed_at: string | null
  recovery_email: string | null
  vault_metadata: {
    drive_file_id: string
    last_revision: number
    last_ciphertext_sha256: string
    last_byte_size: number
    has_prev_backup: boolean
    last_sync_at: string | null
  } | null
}

const loading = ref(true)
const authenticated = ref(false)
const user = ref<AccountUser | null>(null)
const devices = ref<DeviceItem[]>([])
const audits = ref<AuditItem[]>([])
const health = ref<VaultHealth | null>(null)
const recoveryEmailInput = ref('')
const statusMessage = ref('')
const errorMessage = ref('')
const confirmingDelete = ref(false)

const activeDeviceCount = computed(() => devices.value.filter((d) => !d.revoked_at).length)

async function loadAll(): Promise<void> {
  loading.value = true
  errorMessage.value = ''
  try {
    const meRes = await fetch('/api/v1/auth/me', { credentials: 'include' })
    const me = (await meRes.json()) as { authenticated: boolean; user?: AccountUser }
    authenticated.value = me.authenticated
    if (!me.authenticated || !me.user) {
      user.value = null
      return
    }
    user.value = me.user
    const [devRes, audRes, hRes] = await Promise.all([
      fetch('/api/v1/account/devices', { credentials: 'include' }),
      fetch('/api/v1/account/audit?limit=30', { credentials: 'include' }),
      fetch('/api/v1/account/vault-health', { credentials: 'include' }),
    ])
    if (devRes.ok) devices.value = ((await devRes.json()) as { devices: DeviceItem[] }).devices
    if (audRes.ok) audits.value = ((await audRes.json()) as { events: AuditItem[] }).events
    if (hRes.ok) {
      health.value = (await hRes.json()) as VaultHealth
      recoveryEmailInput.value = health.value.recovery_email ?? ''
    }
  } catch (e) {
    errorMessage.value = e instanceof Error ? e.message : String(e)
  } finally {
    loading.value = false
  }
}

onMounted(loadAll)

async function revokeDevice(id: string): Promise<void> {
  errorMessage.value = ''
  const res = await fetch(`/api/v1/account/devices/${encodeURIComponent(id)}`, {
    method: 'DELETE',
    credentials: 'include',
  })
  if (res.ok) {
    statusMessage.value = 'Device revoked. It can no longer request Google Drive tokens.'
    await loadAll()
  } else {
    errorMessage.value = 'Could not revoke device.'
  }
}

async function signOutAllOther(): Promise<void> {
  const res = await fetch('/api/v1/account/revoke-all', {
    method: 'POST',
    credentials: 'include',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ keep_current: true }),
  })
  if (res.ok) {
    statusMessage.value = 'All other devices have been revoked.'
    await loadAll()
  }
}

async function saveRecoveryEmail(): Promise<void> {
  errorMessage.value = ''
  const res = await fetch('/api/v1/account/recovery-email', {
    method: 'PUT',
    credentials: 'include',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ recovery_email: recoveryEmailInput.value.trim() || null }),
  })
  if (res.ok) {
    statusMessage.value = 'Recovery email saved.'
    await loadAll()
  } else {
    const json = (await res.json().catch(() => ({}))) as { message?: string }
    errorMessage.value = json.message ?? 'Could not save recovery email.'
  }
}

async function disconnectGoogle(): Promise<void> {
  const res = await fetch('/api/v1/account/disconnect-google', {
    method: 'POST',
    credentials: 'include',
  })
  if (res.ok) {
    authenticated.value = false
    user.value = null
    statusMessage.value = 'Google Drive access revoked and all devices signed out.'
  }
}

async function deleteAccount(): Promise<void> {
  const res = await fetch('/api/v1/account', {
    method: 'DELETE',
    credentials: 'include',
  })
  if (res.ok) {
    authenticated.value = false
    user.value = null
    confirmingDelete.value = false
    statusMessage.value = 'Account metadata permanently deleted and Google access revoked.'
  }
}

async function logout(): Promise<void> {
  await fetch('/api/v1/auth/logout', { method: 'POST', credentials: 'include' })
  window.location.assign('/')
}

function formatDate(iso?: string | null): string {
  if (!iso) return 'Never'
  return new Date(iso).toLocaleString()
}

function formatEventLabel(ev: string): string {
  const map: Record<string, string> = {
    'device.linked': 'New device linked',
    'auth.login': 'Signed in',
    'auth.logout': 'Signed out',
    'device.revoked': 'Device revoked',
    'device.revoked_all': 'All devices signed out',
    'sync.heartbeat': 'Drive backup verified',
    'sync.rollback_warning': 'Rollback warning detected',
    'recovery.kit_confirmed': 'Recovery Card confirmed',
    'recovery.email_updated': 'Recovery email updated',
    'auth.google_disconnected': 'Google Drive disconnected',
  }
  return map[ev] ?? ev
}
</script>

<template>
  <div class="min-h-screen bg-bg-base text-text-primary">
    <header class="border-b border-border-subtle bg-bg-panel">
      <div class="mx-auto flex max-w-5xl items-center justify-between gap-4 px-6 py-4">
        <a href="/" class="flex items-center gap-2.5 text-sm font-semibold text-text-primary">
          <div class="flex h-8 w-8 items-center justify-center rounded-xl bg-accent-soft text-accent">
            <ShieldCheck class="h-4 w-4" />
          </div>
          Henyali Security Portal
        </a>
        <div v-if="authenticated" class="flex items-center gap-3 text-xs">
          <span class="hidden text-text-secondary sm:inline">{{ user?.email }}</span>
          <a
            href="/vault"
            class="inline-flex items-center gap-1.5 rounded-lg bg-accent px-3 py-1.5 font-semibold text-slate-950 transition hover:bg-accent-hover"
          >
            Open Web Vault
            <ArrowRight class="h-3.5 w-3.5" />
          </a>
          <button
            type="button"
            class="inline-flex items-center gap-1 rounded-lg border border-border-strong bg-bg-elevated px-2.5 py-1.5 text-text-secondary hover:text-text-primary cursor-pointer"
            @click="logout"
          >
            <LogOut class="h-3.5 w-3.5" />
            Sign Out
          </button>
        </div>
      </div>
    </header>

    <main class="mx-auto max-w-5xl space-y-6 px-6 py-8">
      <div v-if="loading" class="py-20 text-center text-sm text-text-secondary">
        Loading your security dashboard...
      </div>

      <div v-else-if="!authenticated" class="mx-auto max-w-md rounded-2xl border border-border-subtle bg-bg-panel p-8 text-center">
        <div class="mx-auto mb-4 flex h-12 w-12 items-center justify-center rounded-2xl bg-accent-soft text-accent">
          <ShieldCheck class="h-6 w-6" />
        </div>
        <h1 class="text-xl font-semibold">Sign in to Manage Security</h1>
        <p class="mt-2 text-sm text-text-secondary">
          Track linked computers, revoke lost devices, check Google Drive backup health, or open your vault from any browser.
        </p>
        <a
          href="/auth/google/start?next=/account"
          class="mt-6 flex w-full items-center justify-center gap-2 rounded-xl bg-accent px-4 py-3 text-sm font-semibold text-slate-950 transition hover:bg-accent-hover"
        >
          <Cloud class="h-4 w-4" />
          Continue with Google
        </a>
        <p v-if="statusMessage" class="mt-4 text-xs text-accent">{{ statusMessage }}</p>
      </div>

      <template v-else>
        <div v-if="statusMessage" class="rounded-xl border border-accent/40 bg-accent-soft px-4 py-2.5 text-xs text-accent">
          {{ statusMessage }}
        </div>
        <div v-if="errorMessage" class="rounded-xl border border-danger/40 bg-danger-soft px-4 py-2.5 text-xs text-danger">
          {{ errorMessage }}
        </div>

        <!-- Recovery Readiness Banner -->
        <section class="grid gap-4 md:grid-cols-3">
          <div class="rounded-2xl border border-border-subtle bg-bg-panel p-5">
            <div class="flex items-center gap-2 text-xs font-semibold text-text-primary">
              <KeyRound class="h-4 w-4" :class="health?.recovery_kit_confirmed_at ? 'text-accent' : 'text-warning'" />
              Recovery Card
            </div>
            <p class="mt-2 text-sm font-medium">
              {{ health?.recovery_kit_confirmed_at ? 'Confirmed saved' : 'Not yet confirmed' }}
            </p>
            <p class="mt-1 text-xs text-text-muted">
              {{
                health?.recovery_kit_confirmed_at
                  ? `Confirmed ${formatDate(health.recovery_kit_confirmed_at)}`
                  : 'Download and store your Emergency Recovery Card from Henyali Desktop or Web Vault.'
              }}
            </p>
          </div>

          <div class="rounded-2xl border border-border-subtle bg-bg-panel p-5">
            <div class="flex items-center gap-2 text-xs font-semibold text-text-primary">
              <Cloud class="h-4 w-4" :class="health?.vault_metadata?.last_sync_at ? 'text-accent' : 'text-text-muted'" />
              Google Drive Backup
            </div>
            <p class="mt-2 text-sm font-medium">
              {{
                health?.vault_metadata?.last_sync_at
                  ? `Revision #${health.vault_metadata.last_revision}`
                  : 'No sync recorded yet'
              }}
            </p>
            <p class="mt-1 text-xs text-text-muted">
              {{
                health?.vault_metadata?.last_sync_at
                  ? `Last verified ${formatDate(health.vault_metadata.last_sync_at)}`
                  : 'Stored solely in your hidden Google Drive appDataFolder.'
              }}
            </p>
          </div>

          <div class="rounded-2xl border border-border-subtle bg-bg-panel p-5">
            <div class="flex items-center gap-2 text-xs font-semibold text-text-primary">
              <Laptop class="h-4 w-4 text-accent" />
              Active Devices
            </div>
            <p class="mt-2 text-sm font-medium">{{ activeDeviceCount }} connected</p>
            <p class="mt-1 text-xs text-text-muted">
              Revoke any lost PC below to immediately cut off its Drive sync access.
            </p>
          </div>
        </section>

        <!-- Active Devices -->
        <section class="rounded-2xl border border-border-subtle bg-bg-panel p-6">
          <div class="mb-4 flex flex-wrap items-center justify-between gap-2">
            <div>
              <h2 class="text-base font-semibold">Linked Devices</h2>
              <p class="text-xs text-text-secondary">Your encrypted vault stays strictly in your Google Drive; we only track device sessions.</p>
            </div>
            <button
              type="button"
              class="rounded-lg border border-warning/50 bg-warning-soft px-3 py-1.5 text-xs font-medium text-warning hover:opacity-90 cursor-pointer"
              @click="signOutAllOther"
            >
              Sign Out All Other Devices
            </button>
          </div>

          <div class="divide-y divide-border-subtle">
            <div
              v-for="d in devices"
              :key="d.id"
              class="flex flex-wrap items-center justify-between gap-3 py-3 text-xs"
            >
              <div class="flex items-center gap-3">
                <div class="flex h-9 w-9 items-center justify-center rounded-xl bg-bg-elevated text-text-secondary">
                  <Monitor v-if="d.platform === 'windows-desktop'" class="h-4 w-4" />
                  <Cloud v-else class="h-4 w-4" />
                </div>
                <div>
                  <div class="flex items-center gap-2 font-semibold text-text-primary">
                    {{ d.device_name }}
                    <span v-if="d.is_current" class="rounded-full bg-accent-soft px-2 py-0.5 text-[10px] text-accent">
                      This device
                    </span>
                    <span v-if="d.revoked_at" class="rounded-full bg-danger-soft px-2 py-0.5 text-[10px] text-danger">
                      Revoked
                    </span>
                  </div>
                  <div class="mt-0.5 text-[11px] text-text-muted">
                    {{ d.platform }} &bull; Last active {{ formatDate(d.last_seen_at) }}
                    <span v-if="d.last_region"> &bull; {{ d.last_region }}</span>
                  </div>
                </div>
              </div>

              <button
                v-if="!d.revoked_at && !d.is_current"
                type="button"
                class="rounded-lg border border-danger/40 px-3 py-1 text-xs font-medium text-danger hover:bg-danger-soft cursor-pointer"
                @click="revokeDevice(d.id)"
              >
                Revoke
              </button>
            </div>
          </div>
        </section>

        <!-- Emergency Recovery Email & Security Audit Log -->
        <div class="grid gap-6 md:grid-cols-2">
          <section class="rounded-2xl border border-border-subtle bg-bg-panel p-6">
            <h2 class="text-base font-semibold">Emergency Recovery</h2>
            <p class="mt-1 text-xs text-text-secondary">
              If your computer dies, sign in with Google on any new Windows PC or open the <a href="/vault" class="text-accent underline">Web Vault</a> and unlock with your passphrase or Emergency Recovery Card.
            </p>
            <div class="mt-4 flex gap-2">
              <input
                v-model="recoveryEmailInput"
                type="email"
                placeholder="Optional backup contact email"
                class="min-w-0 flex-1 rounded-xl border border-border-strong bg-bg-elevated px-3 py-2 text-xs text-text-primary focus:border-accent focus:outline-none"
              />
              <button
                type="button"
                class="rounded-xl bg-accent px-4 py-2 text-xs font-semibold text-slate-950 hover:bg-accent-hover cursor-pointer"
                @click="saveRecoveryEmail"
              >
                Save
              </button>
            </div>

            <div class="mt-6 space-y-2 border-t border-border-subtle pt-4">
              <button
                type="button"
                class="flex w-full items-center justify-center gap-1.5 rounded-xl border border-border-strong bg-bg-elevated py-2 text-xs font-medium text-text-secondary hover:text-warning cursor-pointer"
                @click="disconnectGoogle"
              >
                <ShieldAlert class="h-3.5 w-3.5" />
                Disconnect Google &amp; Sign Out Everywhere
              </button>
              <button
                v-if="!confirmingDelete"
                type="button"
                class="flex w-full items-center justify-center gap-1.5 rounded-xl border border-danger/30 py-2 text-xs font-medium text-danger hover:bg-danger-soft cursor-pointer"
                @click="confirmingDelete = true"
              >
                <Trash2 class="h-3.5 w-3.5" />
                Delete Henyali Account Metadata
              </button>
              <div v-else class="rounded-xl border border-danger/40 bg-danger-soft p-3 text-xs">
                <p class="font-semibold text-danger">Delete all account, device, and audit records?</p>
                <p class="mt-1 text-text-secondary">Your encrypted backup file inside your own Google Drive will NOT be deleted.</p>
                <div class="mt-3 flex gap-2">
                  <button
                    type="button"
                    class="rounded-lg bg-danger px-3 py-1.5 font-semibold text-white cursor-pointer"
                    @click="deleteAccount"
                  >
                    Yes, Delete Permanently
                  </button>
                  <button
                    type="button"
                    class="rounded-lg border border-border-strong bg-bg-panel px-3 py-1.5 cursor-pointer"
                    @click="confirmingDelete = false"
                  >
                    Cancel
                  </button>
                </div>
              </div>
            </div>
          </section>

          <section class="rounded-2xl border border-border-subtle bg-bg-panel p-6">
            <h2 class="mb-3 text-base font-semibold">Security &amp; Sync Activity</h2>
            <div v-if="audits.length === 0" class="py-8 text-center text-xs text-text-muted">
              No events recorded yet.
            </div>
            <ul v-else class="max-h-72 space-y-2 overflow-y-auto pr-1 text-xs">
              <li
                v-for="ev in audits"
                :key="ev.id"
                class="flex items-start justify-between gap-2 rounded-lg bg-bg-elevated px-3 py-2"
              >
                <div class="flex items-center gap-2">
                  <AlertTriangle v-if="ev.event_type === 'sync.rollback_warning'" class="h-3.5 w-3.5 text-warning" />
                  <CheckCircle2 v-else class="h-3.5 w-3.5 text-accent" />
                  <span class="font-medium text-text-primary">{{ formatEventLabel(ev.event_type) }}</span>
                </div>
                <span class="shrink-0 font-mono text-[10px] text-text-muted">{{ formatDate(ev.created_at) }}</span>
              </li>
            </ul>
          </section>
        </div>
      </template>
    </main>
  </div>
</template>
