<script setup lang="ts">
import { ref, watch } from 'vue'
import { Bell, Cloud, Download, ExternalLink, KeyRound, Keyboard, Moon, ShieldCheck, Sun, Upload, X } from 'lucide-vue-next'
import { DialogClose, DialogContent, DialogOverlay, DialogPortal, DialogRoot, DialogTitle } from 'reka-ui'
import { useVaultStore } from '@/stores/vaultStore'
import { useUiStore } from '@/stores/uiStore'

const vault = useVaultStore()
const ui = useUiStore()

const activeTab = ref<'general' | 'desktop' | 'security' | 'advanced'>('general')
const newPassword = ref('')
const confirmPassword = ref('')
const newRecoveryKey = ref('')
const fileInput = ref<HTMLInputElement | null>(null)

const brokerUrlInput = ref('')
const hotkeySummonInput = ref('Ctrl+Alt+H')
const hotkeyLockInput = ref('Ctrl+Shift+Alt+L')

watch(
  () => ui.settingsOpen,
  (isOpen) => {
    if (isOpen && vault.desktopPrefs) {
      brokerUrlInput.value = vault.desktopPrefs.cloud_auth_url
      hotkeySummonInput.value = vault.desktopPrefs.hotkey_summon
      hotkeyLockInput.value = vault.desktopPrefs.hotkey_lock
    }
  },
  { immediate: true },
)

async function toggleDesktopPref(
  key: 'native_notifications' | 'close_to_tray' | 'launch_at_startup' | 'global_hotkeys_enabled',
  val: boolean,
): Promise<void> {
  try {
    await vault.updateDesktopPrefs({ [key]: val })
  } catch (e) {
    ui.toast('Could not update desktop setting', 'error', e instanceof Error ? e.message : String(e))
  }
}

async function saveHotkeys(): Promise<void> {
  try {
    await vault.updateDesktopPrefs({
      hotkey_summon: hotkeySummonInput.value.trim(),
      hotkey_lock: hotkeyLockInput.value.trim(),
    })
    const conflict =
      vault.hotkeyStatus.summon === 'conflict' || vault.hotkeyStatus.lock === 'conflict'
    ui.toast(
      conflict ? 'Shortcut conflict detected' : 'Global shortcuts saved',
      conflict ? 'warning' : 'success',
      conflict ? 'Another Windows app is using one of those combinations.' : undefined,
    )
  } catch (e) {
    ui.toast('Invalid shortcut', 'error', e instanceof Error ? e.message : String(e))
  }
}

async function saveBrokerUrl(): Promise<void> {
  try {
    await vault.updateDesktopPrefs({ cloud_auth_url: brokerUrlInput.value.trim() })
    ui.toast('Cloud Auth server updated', 'success')
  } catch (e) {
    ui.toast('Invalid server URL', 'error', e instanceof Error ? e.message : String(e))
  }
}

async function openManageDevices(): Promise<void> {
  const base = vault.auth.broker_url || vault.desktopPrefs?.cloud_auth_url
  if (!base) return
  await vault.openExternalUrl(`${base.replace(/\/+$/, '')}/account`)
}

async function handleConnectGoogle(): Promise<void> {
  ui.settingsOpen = false
  const outcome = await vault.startGoogleLogin()
  if (outcome === 'needs_setup') {
    ui.googleSetupOpen = true
  }
}

async function handleRotatePassword(): Promise<void> {
  if (newPassword.value.length < 8 || newPassword.value !== confirmPassword.value) {
    ui.toast('Passphrases must match and be at least 8 characters', 'error')
    return
  }
  try {
    await vault.rotatePassword(newPassword.value)
    newPassword.value = ''
    confirmPassword.value = ''
    ui.toast('Vault Passphrase updated', 'success')
  } catch (e) {
    ui.toast('Could not update passphrase', 'error', e instanceof Error ? e.message : String(e))
  }
}

async function handleRotateRecovery(): Promise<void> {
  try {
    newRecoveryKey.value = await vault.rotateRecoveryKey()
    ui.toast('New Recovery Card key created', 'warning', 'Previous key is now retired.')
  } catch (e) {
    ui.toast('Could not regenerate key', 'error', e instanceof Error ? e.message : String(e))
  }
}

async function handleExport(): Promise<void> {
  try {
    const { bytes, filename } = await vault.exportEncryptedBackup()
    const copy = new Uint8Array(bytes.byteLength)
    copy.set(bytes)
    const blob = new Blob([copy.buffer], { type: 'application/octet-stream' })
    const url = URL.createObjectURL(blob)
    const a = document.createElement('a')
    a.href = url
    a.download = filename
    a.click()
    URL.revokeObjectURL(url)
    ui.toast('Saved encrypted backup file', 'success', filename)
  } catch (e) {
    ui.toast('Export failed', 'error', e instanceof Error ? e.message : String(e))
  }
}

async function handleImport(ev: Event): Promise<void> {
  const input = ev.target as HTMLInputElement
  const file = input.files?.[0]
  if (!file) return
  try {
    const bytes = new Uint8Array(await file.arrayBuffer())
    await vault.importEncryptedBackup(bytes)
    ui.settingsOpen = false
    ui.toast('Backup imported', 'success', 'Enter your Vault Passphrase to unlock.')
  } catch (e) {
    ui.toast('Import failed', 'error', e instanceof Error ? e.message : String(e))
  } finally {
    input.value = ''
  }
}
</script>

<template>
  <DialogRoot v-model:open="ui.settingsOpen">
    <DialogPortal>
      <DialogOverlay class="fixed inset-0 z-50 bg-black/50 backdrop-blur-xs" />
      <DialogContent
        class="fixed left-1/2 top-1/2 z-50 max-h-[86vh] w-[92vw] max-w-xl -translate-x-1/2 -translate-y-1/2 overflow-y-auto rounded-2xl border border-border-strong bg-bg-panel p-6 shadow-2xl"
      >
        <div class="mb-4 flex items-center justify-between">
          <DialogTitle class="text-lg font-semibold text-text-primary">Settings</DialogTitle>
          <DialogClose class="rounded-lg p-1.5 text-text-muted hover:bg-bg-hover hover:text-text-primary cursor-pointer">
            <X class="h-4 w-4" />
          </DialogClose>
        </div>

        <!-- Tabs -->
        <div class="mb-5 grid grid-cols-4 gap-1 rounded-xl bg-bg-elevated p-1 text-xs font-medium">
          <button
            v-for="tab in ([
              { id: 'general', label: 'General' },
              { id: 'desktop', label: 'Desktop' },
              { id: 'security', label: 'Security' },
              { id: 'advanced', label: 'Advanced' },
            ] as const)"
            :key="tab.id"
            type="button"
            class="rounded-lg py-1.5 transition cursor-pointer"
            :class="activeTab === tab.id ? 'bg-bg-panel text-text-primary shadow-xs' : 'text-text-secondary hover:text-text-primary'"
            @click="activeTab = tab.id"
          >
            {{ tab.label }}
          </button>
        </div>

        <!-- General & Backup Tab -->
        <div v-if="activeTab === 'general'" class="space-y-5 text-sm">
          <section class="rounded-xl border border-border-subtle bg-bg-elevated p-4">
            <div class="flex items-center justify-between gap-3">
              <div class="min-w-0">
                <div class="flex items-center gap-2 text-xs font-semibold text-text-primary">
                  <Cloud class="h-4 w-4 text-accent" />
                  Google Drive Backup
                </div>
                <p class="mt-0.5 truncate text-xs text-text-secondary">
                  {{
                    vault.auth.authenticated
                      ? `Connected as ${vault.auth.user?.email}`
                      : 'Not connected — backups are currently saved on this PC only.'
                  }}
                </p>
              </div>
              <button
                v-if="vault.auth.authenticated"
                type="button"
                class="rounded-lg border border-border-strong bg-bg-panel px-3 py-1.5 text-xs font-medium text-text-secondary hover:text-danger cursor-pointer"
                @click="vault.logout()"
              >
                Disconnect
              </button>
              <button
                v-else
                type="button"
                class="rounded-lg bg-accent-fill px-3 py-1.5 text-xs font-semibold text-white hover:bg-accent-fill-hover cursor-pointer"
                @click="handleConnectGoogle"
              >
                Connect
              </button>
            </div>
          </section>

          <section class="flex items-center justify-between rounded-xl border border-border-subtle bg-bg-elevated p-4">
            <div>
              <div class="text-xs font-semibold text-text-primary">Appearance</div>
              <div class="text-xs text-text-secondary">Matches your Windows theme on startup.</div>
            </div>
            <button
              type="button"
              class="inline-flex items-center gap-1.5 rounded-lg border border-border-strong bg-bg-panel px-3 py-1.5 text-xs font-medium text-text-primary hover:bg-bg-hover cursor-pointer"
              @click="ui.toggleTheme()"
            >
              <Sun v-if="ui.isDark" class="h-3.5 w-3.5" />
              <Moon v-else class="h-3.5 w-3.5" />
              {{ ui.isDark ? 'Dark' : 'Light' }}
            </button>
          </section>

          <section class="grid grid-cols-2 gap-3">
            <label class="text-xs text-text-secondary">
              Auto-lock when idle (minutes)
              <input
                v-model.number="vault.autoLockMinutes"
                type="number"
                min="0"
                max="240"
                class="mt-1 w-full rounded-lg border border-border-strong bg-bg-elevated px-3 py-2 text-xs text-text-primary"
              />
            </label>
            <label class="text-xs text-text-secondary">
              Clear copied secrets (seconds)
              <input
                v-model.number="vault.clipboardClearSeconds"
                type="number"
                min="5"
                max="300"
                class="mt-1 w-full rounded-lg border border-border-strong bg-bg-elevated px-3 py-2 text-xs text-text-primary"
              />
            </label>
            <label class="col-span-2 flex items-center gap-2 text-xs text-text-secondary cursor-pointer">
              <input v-model="vault.includeValuesInSearch" type="checkbox" class="accent-accent" />
              Include hidden secret values when searching
            </label>
          </section>
        </div>

        <!-- Desktop Behavior, Notifications, Tray & Hotkeys Tab -->
        <div v-else-if="activeTab === 'desktop'" class="space-y-4 text-xs">
          <template v-if="vault.mode === 'desktop' && vault.desktopPrefs">
            <section class="space-y-3 rounded-xl border border-border-subtle bg-bg-elevated p-4">
              <div class="flex items-center gap-2 font-semibold text-text-primary">
                <Bell class="h-4 w-4 text-accent" />
                System Tray &amp; Notifications
              </div>
              <label class="flex items-center justify-between gap-3 cursor-pointer">
                <div>
                  <div class="font-medium text-text-primary">Native Windows Notifications</div>
                  <div class="text-[11px] text-text-muted">Alerts for sync conflicts, errors, sign-in &amp; lock (never includes secrets).</div>
                </div>
                <input
                  type="checkbox"
                  class="h-4 w-4 accent-accent"
                  :checked="vault.desktopPrefs.native_notifications"
                  @change="toggleDesktopPref('native_notifications', ($event.target as HTMLInputElement).checked)"
                />
              </label>
              <label class="flex items-center justify-between gap-3 cursor-pointer">
                <div>
                  <div class="font-medium text-text-primary">Keep running in system tray when closed</div>
                  <div class="text-[11px] text-text-muted">Clicking X hides Henyali cleanly. Use Tray &rarr; Quit or Ctrl+Q to exit.</div>
                </div>
                <input
                  type="checkbox"
                  class="h-4 w-4 accent-accent"
                  :checked="vault.desktopPrefs.close_to_tray"
                  @change="toggleDesktopPref('close_to_tray', ($event.target as HTMLInputElement).checked)"
                />
              </label>
              <label class="flex items-center justify-between gap-3 cursor-pointer">
                <div>
                  <div class="font-medium text-text-primary">Start Henyali in background with Windows</div>
                  <div class="text-[11px] text-text-muted">Starts quietly hidden in the tray when you log in (no admin required).</div>
                </div>
                <input
                  type="checkbox"
                  class="h-4 w-4 accent-accent"
                  :checked="vault.desktopPrefs.launch_at_startup"
                  @change="toggleDesktopPref('launch_at_startup', ($event.target as HTMLInputElement).checked)"
                />
              </label>
            </section>

            <section class="space-y-3 rounded-xl border border-border-subtle bg-bg-elevated p-4">
              <div class="flex items-center justify-between">
                <div class="flex items-center gap-2 font-semibold text-text-primary">
                  <Keyboard class="h-4 w-4 text-accent" />
                  Global Windows Shortcuts
                </div>
                <label class="flex items-center gap-1.5 text-[11px] text-text-secondary cursor-pointer">
                  <input
                    type="checkbox"
                    class="accent-accent"
                    :checked="vault.desktopPrefs.global_hotkeys_enabled"
                    @change="toggleDesktopPref('global_hotkeys_enabled', ($event.target as HTMLInputElement).checked)"
                  />
                  Enabled
                </label>
              </div>
              <div class="grid grid-cols-1 gap-2.5 sm:grid-cols-2">
                <label class="text-[11px] text-text-secondary">
                  Show &amp; Quick Find
                  <input
                    v-model="hotkeySummonInput"
                    type="text"
                    placeholder="Ctrl+Alt+H"
                    class="mt-1 w-full rounded-lg border border-border-strong bg-bg-panel px-2.5 py-1.5 font-mono text-xs text-text-primary"
                  />
                  <span
                    class="mt-0.5 block text-[10px]"
                    :class="vault.hotkeyStatus.summon === 'registered' ? 'text-accent' : vault.hotkeyStatus.summon === 'conflict' || vault.hotkeyStatus.summon === 'invalid' ? 'text-danger' : 'text-text-muted'"
                  >
                    Status: {{ vault.hotkeyStatus.summon }}
                  </span>
                </label>
                <label class="text-[11px] text-text-secondary">
                  Lock Vault Instantly
                  <input
                    v-model="hotkeyLockInput"
                    type="text"
                    placeholder="Ctrl+Shift+Alt+L"
                    class="mt-1 w-full rounded-lg border border-border-strong bg-bg-panel px-2.5 py-1.5 font-mono text-xs text-text-primary"
                  />
                  <span
                    class="mt-0.5 block text-[10px]"
                    :class="vault.hotkeyStatus.lock === 'registered' ? 'text-accent' : vault.hotkeyStatus.lock === 'conflict' || vault.hotkeyStatus.lock === 'invalid' ? 'text-danger' : 'text-text-muted'"
                  >
                    Status: {{ vault.hotkeyStatus.lock }}
                  </span>
                </label>
              </div>
              <div class="flex items-center justify-between">
                <button
                  type="button"
                  class="rounded-lg bg-accent-fill px-3 py-1.5 text-xs font-semibold text-white hover:bg-accent-fill-hover cursor-pointer"
                  @click="saveHotkeys"
                >
                  Apply Shortcuts
                </button>
                <button
                  type="button"
                  class="text-[11px] text-text-secondary underline hover:text-text-primary cursor-pointer"
                  @click="ui.settingsOpen = false; ui.shortcutsOpen = true"
                >
                  View all shortcuts (Ctrl+/)
                </button>
              </div>
            </section>
          </template>
          <section v-else class="space-y-3 rounded-xl border border-border-subtle bg-bg-elevated p-4">
            <label class="flex items-center justify-between gap-3 cursor-pointer">
              <div>
                <div class="font-medium text-text-primary">Browser Notifications</div>
                <div class="text-[11px] text-text-muted">Notify on sync conflicts or errors when this tab is in the background.</div>
              </div>
              <input
                type="checkbox"
                class="h-4 w-4 accent-accent"
                :checked="vault.browserNotificationsEnabled"
                @change="vault.toggleBrowserNotifications(($event.target as HTMLInputElement).checked)"
              />
            </label>
          </section>
        </div>

        <!-- Security & Recovery Tab -->
        <div v-else-if="activeTab === 'security'" class="space-y-5 text-sm">
          <section class="space-y-2.5">
            <h3 class="text-xs font-semibold uppercase tracking-wider text-text-muted">Change Vault Passphrase</h3>
            <div class="grid grid-cols-2 gap-2">
              <input
                v-model="newPassword"
                type="password"
                placeholder="New passphrase"
                class="rounded-lg border border-border-strong bg-bg-elevated px-3 py-2 text-xs text-text-primary focus:border-accent focus:outline-none"
              />
              <input
                v-model="confirmPassword"
                type="password"
                placeholder="Confirm passphrase"
                class="rounded-lg border border-border-strong bg-bg-elevated px-3 py-2 text-xs text-text-primary focus:border-accent focus:outline-none"
              />
            </div>
            <button
              type="button"
              class="rounded-lg bg-accent-fill px-3.5 py-1.5 text-xs font-semibold text-white hover:bg-accent-fill-hover cursor-pointer"
              @click="handleRotatePassword"
            >
              Update Passphrase
            </button>
          </section>

          <section class="space-y-2 border-t border-border-subtle pt-4">
            <h3 class="text-xs font-semibold uppercase tracking-wider text-text-muted">Emergency Recovery Card</h3>
            <button
              type="button"
              class="rounded-lg border border-warning/50 bg-warning-soft px-3 py-1.5 text-xs font-medium text-text-primary hover:opacity-90 cursor-pointer"
              @click="handleRotateRecovery"
            >
              Generate New Recovery Key
            </button>
            <div
              v-if="newRecoveryKey"
              class="rounded-xl border border-border-strong bg-bg-elevated p-3 font-mono text-xs text-text-primary select-all break-all"
            >
              {{ newRecoveryKey }}
            </div>
          </section>

          <section class="flex flex-wrap gap-2 border-t border-border-subtle pt-4">
            <button
              type="button"
              class="inline-flex items-center gap-1.5 rounded-lg border border-border-strong bg-bg-elevated px-3 py-1.5 text-xs font-medium text-text-primary hover:bg-bg-hover cursor-pointer"
              @click="handleExport"
            >
              <Download class="h-3.5 w-3.5" />
              Save Encrypted Backup File
            </button>
            <button
              type="button"
              class="inline-flex items-center gap-1.5 rounded-lg border border-border-strong bg-bg-elevated px-3 py-1.5 text-xs font-medium text-text-primary hover:bg-bg-hover cursor-pointer"
              @click="fileInput?.click()"
            >
              <Upload class="h-3.5 w-3.5" />
              Restore from Backup File
            </button>
            <input ref="fileInput" type="file" accept=".enc,application/octet-stream" class="hidden" @change="handleImport" />
          </section>
        </div>

        <!-- Encryption & Advanced Tab -->
        <div v-else class="space-y-4 text-xs">
          <section class="rounded-xl border border-border-subtle bg-bg-elevated p-4">
            <div class="mb-2 flex items-center gap-2 font-semibold text-text-primary">
              <ShieldCheck class="h-4 w-4 text-accent" />
              Zero-Knowledge Envelope (AES-256-GCM + Argon2id)
            </div>
            <p class="text-text-secondary leading-relaxed">
              Your data is encrypted locally before leaving your device. Google Drive and self-hosted servers only store unreadable ciphertext.
            </p>
            <ul class="mt-3 space-y-1.5">
              <li
                v-for="slot in vault.keySlots"
                :key="slot.slot_id"
                class="flex items-center justify-between rounded-lg border border-border-subtle bg-bg-panel px-3 py-2"
              >
                <span class="flex items-center gap-2 font-medium text-text-primary">
                  <KeyRound class="h-3.5 w-3.5 text-accent" />
                  {{ slot.label }}
                </span>
                <span class="font-mono text-[10px] text-text-muted">{{ slot.type }} &bull; {{ slot.kdf }}</span>
              </li>
            </ul>
            <p class="mt-2.5 text-[11px] text-text-muted">
              Hardware security keys (Windows Hello, TPM 2.0, YubiKey FIDO2 PRF, PKCS#11) plug in here in Phase 2 with zero migration.
            </p>
          </section>

          <section v-if="vault.mode === 'desktop'" class="space-y-3 rounded-xl border border-border-subtle bg-bg-elevated p-4">
            <div class="flex items-center justify-between gap-2">
              <div>
                <div class="font-semibold text-text-primary">Henyali Cloud Auth Server</div>
                <div class="mt-0.5 text-text-secondary">
                  Enables 1-click Google Sign-In, linked device tracking, and remote revocation without storing your vault.
                </div>
              </div>
              <button
                v-if="vault.auth.broker_url || vault.desktopPrefs?.cloud_auth_url"
                type="button"
                class="inline-flex shrink-0 items-center gap-1 rounded-lg border border-border-strong bg-bg-panel px-2.5 py-1.5 font-medium text-text-primary hover:bg-bg-hover cursor-pointer"
                @click="openManageDevices"
              >
                <ExternalLink class="h-3 w-3" />
                Devices
              </button>
            </div>
            <div class="flex gap-2">
              <input
                v-model="brokerUrlInput"
                type="url"
                placeholder="https://your-henyali.deno.dev"
                class="min-w-0 flex-1 rounded-lg border border-border-strong bg-bg-panel px-3 py-1.5 font-mono text-xs text-text-primary"
              />
              <button
                type="button"
                class="rounded-lg bg-accent-fill px-3 py-1.5 font-semibold text-white hover:bg-accent-fill-hover cursor-pointer"
                @click="saveBrokerUrl"
              >
                Save
              </button>
            </div>
          </section>

          <section v-if="vault.mode === 'desktop'" class="rounded-xl border border-border-subtle bg-bg-elevated p-4">
            <div class="flex items-center justify-between gap-2">
              <div>
                <div class="font-semibold text-text-primary">Custom Google OAuth App (BYO Fallback)</div>
                <div class="mt-0.5 text-text-secondary">
                  {{
                    vault.auth.client_id_preview
                      ? `Configured (${vault.auth.client_id_preview})`
                      : 'Optional — only needed if not using a Henyali Cloud Auth server.'
                  }}
                </div>
              </div>
              <button
                type="button"
                class="rounded-lg border border-border-strong bg-bg-panel px-3 py-1.5 font-medium text-text-primary hover:bg-bg-hover cursor-pointer"
                @click="ui.settingsOpen = false; ui.googleSetupOpen = true"
              >
                Configure
              </button>
            </div>
          </section>
        </div>
      </DialogContent>
    </DialogPortal>
  </DialogRoot>
</template>
