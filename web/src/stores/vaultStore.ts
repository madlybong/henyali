import { defineStore } from 'pinia'
import { computed, ref } from 'vue'
import { generateUuidV4, utcNowIso8601 } from '@/crypto/primitives'
import type { KeySlot } from '@/crypto/vaultEnvelope'
import {
  buildFolderPath,
  cloneDoc,
  createBlock,
  ensureItemBlocks,
  pushItemHistory,
  type KvField,
  type PageBlock,
  type VaultDocument,
  type VaultFolder,
  type VaultItem,
} from '@/model/vaultDocument'
import { getTransport } from '@/transport'
import type {
  AuthStatus,
  ConfigureOAuthInput,
  DesktopActionEvent,
  DesktopPrefs,
  GoogleLoginEvent,
  HotkeyStatus,
  SyncActivityEntry,
  SyncStateKind,
  VaultMeta,
} from '@/transport/types'

export type NavFilter =
  | { kind: 'all' }
  | { kind: 'favorites' }
  | { kind: 'conflicts' }
  | { kind: 'trash' }
  | { kind: 'folder'; folderId: string }
  | { kind: 'tag'; tag: string }

export type PageStarter = 'blank' | 'login' | 'api_keys' | 'license' | 'checklist'
export type SaveStatus = 'saved' | 'saving' | 'error'
export type BackupStatus = 'idle' | 'backing_up' | 'backed_up' | 'offline' | 'error'

export interface QuickSecretEntry {
  id: string
  itemId: string
  pageTitle: string
  label: string
  value: string
  fieldKind: string
}

export function buildStarterBlocks(starter: PageStarter): {
  icon: string
  defaultTitle: string
  blocks: PageBlock[]
} {
  switch (starter) {
    case 'login':
      return {
        icon: 'key',
        defaultTitle: 'New Login',
        blocks: [
          createBlock('secret', { label: 'Website', value: 'https://', masked: false, field_kind: 'url' }),
          createBlock('secret', { label: 'Email / Username', value: '', masked: false, field_kind: 'email' }),
          createBlock('secret', { label: 'Password', value: '', masked: true, field_kind: 'password' }),
          createBlock('text', { text: '' }),
        ],
      }
    case 'api_keys':
      return {
        icon: 'terminal',
        defaultTitle: 'New API Keys',
        blocks: [
          createBlock('text', { text: '' }),
          createBlock('kv_table', {
            label: 'Environment Variables',
            kv_rows: [
              { id: generateUuidV4(), key: 'API_KEY', value: '', sensitive: true, note: '' },
              { id: generateUuidV4(), key: 'API_SECRET', value: '', sensitive: true, note: '' },
            ],
          }),
        ],
      }
    case 'license':
      return {
        icon: 'card',
        defaultTitle: 'New License / ID',
        blocks: [
          createBlock('secret', { label: 'Holder / Account', value: '', masked: false, field_kind: 'text' }),
          createBlock('secret', { label: 'Key / Number', value: '', masked: true, field_kind: 'secret' }),
          createBlock('secret', { label: 'Renewal / Expiry', value: '', masked: false, field_kind: 'text' }),
          createBlock('text', { text: '' }),
        ],
      }
    case 'checklist':
      return {
        icon: 'check',
        defaultTitle: 'New Checklist',
        blocks: [
          createBlock('checklist', {
            checklist_items: [
              { id: generateUuidV4(), text: '', checked: false },
            ],
          }),
        ],
      }
    case 'blank':
    default:
      return {
        icon: 'file',
        defaultTitle: 'Untitled Page',
        blocks: [],
      }
  }
}

export const useVaultStore = defineStore('vault', () => {
  const transport = getTransport()

  const initialized = ref(false)
  const mode = ref<'desktop' | 'web'>(transport.mode)
  const systemDark = ref(true)
  const auth = ref<AuthStatus>({
    authenticated: false,
    single_user: true,
    oauth_configured: false,
  })
  const meta = ref<VaultMeta>({ exists: false, key_slots: [] })
  const unlocked = ref(false)
  const busy = ref(false)
  const syncing = ref(false)
  const loginInProgress = ref(false)
  const needsOAuthSetup = ref(false)
  const cloudBackupDetected = ref(false)
  const lastError = ref('')
  const doc = ref<VaultDocument | null>(null)
  const keySlots = ref<KeySlot[]>([])
  const pendingRecoveryKey = ref<string | null>(null)

  const saveStatus = ref<SaveStatus>('saved')
  const backupStatus = ref<BackupStatus>('idle')
  const syncHistory = ref<SyncActivityEntry[]>([])
  const lastSyncError = ref('')
  const lastSyncErrorCode = ref('')
  const rollbackWarning = ref(false)
  const isOffline = ref(typeof navigator !== 'undefined' && navigator.onLine === false)
  const desktopPrefs = ref<DesktopPrefs | null>(null)
  const hotkeyStatus = ref<HotkeyStatus>({ summon: 'disabled', lock: 'disabled' })
  const browserNotificationsEnabled = ref(false)

  const navFilter = ref<NavFilter>({ kind: 'all' })
  const searchQuery = ref('')
  const selectedItemId = ref<string | null>(null)

  // Security preferences
  const autoLockMinutes = ref(15)
  const clipboardClearSeconds = ref(30)
  const includeValuesInSearch = ref(false)

  let idleTimer: ReturnType<typeof setTimeout> | null = null
  let autoSaveTimer: ReturnType<typeof setTimeout> | null = null
  let autoBackupTimer: ReturnType<typeof setTimeout> | null = null
  let pendingDraft: { item: VaultItem; recordHistory: boolean } | null = null
  let loginCallbacks: Array<(ev: GoogleLoginEvent) => void> = []
  let desktopActionCallbacks: Array<(ev: DesktopActionEvent) => void> = []

  const syncState = computed<SyncStateKind>(() => {
    if (!auth.value.authenticated) return 'not_connected'
    if (syncing.value || backupStatus.value === 'backing_up') return 'syncing'
    if (lastSyncErrorCode.value === 'DEVICE_REVOKED' || lastSyncErrorCode.value === 'GOOGLE_REAUTH_REQUIRED' || lastSyncErrorCode.value === 'AUTH_EXPIRED') {
      return 'error'
    }
    if (isOffline.value || backupStatus.value === 'offline') return 'offline'
    const hasConflicts = (doc.value?.items ?? []).some((i) => !i.deleted_at && i.tags.includes('sync-conflict'))
    if (hasConflicts) return 'conflict'
    if (
      meta.value.local_sha256 &&
      meta.value.remote_sha256 &&
      meta.value.local_sha256 !== meta.value.remote_sha256
    ) {
      return 'pending_local'
    }
    if (saveStatus.value === 'saving' || pendingDraft !== null) return 'pending_local'
    if (lastSyncError.value) return 'error'
    if (meta.value.last_sync_at) return 'synced'
    return 'pending_local'
  })

  function syncStateLabel(state: SyncStateKind): string {
    switch (state) {
      case 'synced':
        return meta.value.last_sync_at ? 'Synced with Drive' : 'Synced'
      case 'syncing':
        return 'Syncing with Drive...'
      case 'pending_local':
        return 'Pending backup'
      case 'offline':
        return 'Offline · Saved locally'
      case 'conflict':
        return 'Sync conflict'
      case 'error':
        return 'Sync paused · Reconnect'
      case 'not_connected':
      default:
        return 'Local only'
    }
  }

  function pushTrayStatus(): void {
    if (transport.updateTrayStatus) {
      const s = syncState.value
      void transport.updateTrayStatus(s, syncStateLabel(s)).catch(() => {})
    }
  }

  function recordSyncEvent(kind: SyncActivityEntry['kind'], message: string): void {
    syncHistory.value.unshift({
      id: generateUuidV4(),
      at: utcNowIso8601(),
      kind,
      message,
    })
    if (syncHistory.value.length > 10) {
      syncHistory.value = syncHistory.value.slice(0, 10)
    }
  }

  function notifyCalmAlert(
    title: string,
    body: string,
    severity: 'info' | 'warning' | 'error',
    action = 'open_sync_popover',
  ): void {
    if (transport.sendNativeNotification) {
      void transport.sendNativeNotification(title, body, severity, action).catch(() => {})
      return
    }
    if (
      browserNotificationsEnabled.value &&
      typeof Notification !== 'undefined' &&
      Notification.permission === 'granted' &&
      typeof document !== 'undefined' &&
      document.hidden
    ) {
      try {
        new Notification(title, { body })
      } catch {
        // Ignore browser notification errors
      }
    }
  }

  if (typeof window !== 'undefined') {
    window.addEventListener('online', () => {
      isOffline.value = false
      pushTrayStatus()
      if (unlocked.value && auth.value.authenticated && syncState.value === 'pending_local') {
        scheduleAutoBackup(1000)
      }
    })
    window.addEventListener('offline', () => {
      isOffline.value = true
      pushTrayStatus()
    })
  }

  if (transport.onVaultLockedExternally) {
    transport.onVaultLockedExternally(() => {
      clearUnlockedMemory()
      pushTrayStatus()
    })
  }

  if (transport.onDesktopAction) {
    transport.onDesktopAction((ev) => {
      if (ev.type === 'prepare_hide_to_tray') {
        void flushPendingSave()
      } else if (ev.type === 'background_sync') {
        if (unlocked.value && auth.value.authenticated && !syncing.value) {
          void syncNow({ silent: true }).catch(() => {})
        }
      }
      for (const cb of [...desktopActionCallbacks]) cb(ev)
    })
  }

  if (transport.onGoogleLoginEvent) {
    transport.onGoogleLoginEvent((ev) => {
      loginInProgress.value = false
      if (ev.type === 'completed') {
        auth.value = ev.status
        cloudBackupDetected.value = Boolean(ev.status.remote_exists)
        lastError.value = ''
        lastSyncError.value = ''
        lastSyncErrorCode.value = ''
        pushTrayStatus()
      } else if (ev.type === 'failed') {
        lastError.value = ev.message
      }
      for (const cb of [...loginCallbacks]) cb(ev)
    })
  }

  function onGoogleLoginOutcome(cb: (ev: GoogleLoginEvent) => void): () => void {
    loginCallbacks.push(cb)
    return () => {
      loginCallbacks = loginCallbacks.filter((x) => x !== cb)
    }
  }

  function onDesktopAction(cb: (ev: DesktopActionEvent) => void): () => void {
    desktopActionCallbacks.push(cb)
    return () => {
      desktopActionCallbacks = desktopActionCallbacks.filter((x) => x !== cb)
    }
  }

  function clearTimers(): void {
    if (idleTimer !== null) {
      globalThis.clearTimeout(idleTimer)
      idleTimer = null
    }
    if (autoSaveTimer !== null) {
      globalThis.clearTimeout(autoSaveTimer)
      autoSaveTimer = null
    }
    if (autoBackupTimer !== null) {
      globalThis.clearTimeout(autoBackupTimer)
      autoBackupTimer = null
    }
  }

  function clearUnlockedMemory(): void {
    clearTimers()
    pendingDraft = null
    unlocked.value = false
    doc.value = null
    selectedItemId.value = null
    searchQuery.value = ''
    pendingRecoveryKey.value = null
    saveStatus.value = 'saved'
    backupStatus.value = 'idle'
  }

  function touchActivity(): void {
    if (!unlocked.value || autoLockMinutes.value <= 0) return
    if (idleTimer !== null) globalThis.clearTimeout(idleTimer)
    idleTimer = globalThis.setTimeout(() => {
      void lock()
    }, autoLockMinutes.value * 60 * 1000)
  }

  async function bootstrap(): Promise<void> {
    busy.value = true
    lastError.value = ''
    try {
      const info = await transport.getAppInfo()
      if (typeof info.system_dark === 'boolean') {
        systemDark.value = info.system_dark
      }
      auth.value = await transport.getAuthStatus()
      if (transport.getDesktopPrefs) {
        try {
          const dp = await transport.getDesktopPrefs()
          desktopPrefs.value = dp.prefs
          hotkeyStatus.value = dp.hotkey_status
        } catch {
          // Optional on older hosts
        }
      }
      if (mode.value === 'desktop' || auth.value.authenticated) {
        meta.value = await transport.getVaultMeta()
      }
      pushTrayStatus()
    } catch (e) {
      lastError.value = e instanceof Error ? e.message : String(e)
    } finally {
      initialized.value = true
      busy.value = false
    }
  }

  async function updateDesktopPrefs(patch: Partial<DesktopPrefs>): Promise<void> {
    if (!transport.updateDesktopPrefs) return
    const res = await transport.updateDesktopPrefs(patch)
    desktopPrefs.value = res.prefs
    hotkeyStatus.value = res.hotkey_status
    if (patch.cloud_auth_url !== undefined) {
      auth.value = await transport.getAuthStatus()
    }
    pushTrayStatus()
  }

  async function quitDesktopApp(): Promise<void> {
    await flushPendingSave()
    if (transport.quitApp) {
      await transport.quitApp()
    }
  }

  async function confirmRecoveryKit(): Promise<boolean> {
    if (!transport.confirmRecoveryKit) return false
    return transport.confirmRecoveryKit()
  }

  async function toggleBrowserNotifications(enable: boolean): Promise<boolean> {
    if (!enable) {
      browserNotificationsEnabled.value = false
      return false
    }
    if (typeof Notification === 'undefined') return false
    const perm =
      Notification.permission === 'granted' ? 'granted' : await Notification.requestPermission()
    browserNotificationsEnabled.value = perm === 'granted'
    return browserNotificationsEnabled.value
  }

  async function configureGoogleOAuth(input: ConfigureOAuthInput): Promise<void> {
    const res = await transport.configureGoogleOAuth(input)
    auth.value = {
      ...auth.value,
      oauth_configured: res.oauth_configured,
      client_id_preview: res.client_id_preview,
    }
    needsOAuthSetup.value = false
  }

  async function startGoogleLogin(): Promise<'started' | 'needs_setup'> {
    lastError.value = ''
    needsOAuthSetup.value = false
    const res = await transport.startGoogleLogin()
    if (res.needs_oauth_setup) {
      needsOAuthSetup.value = true
      loginInProgress.value = false
      return 'needs_setup'
    }
    loginInProgress.value = res.started
    return 'started'
  }

  async function cancelGoogleLogin(): Promise<void> {
    loginInProgress.value = false
    await transport.cancelGoogleLogin()
  }

  async function logout(): Promise<void> {
    await flushPendingSave()
    await transport.logout()
    auth.value = {
      authenticated: false,
      single_user: true,
      oauth_configured: auth.value.oauth_configured,
      client_id_preview: auth.value.client_id_preview,
    }
    cloudBackupDetected.value = false
    backupStatus.value = 'idle'
  }

  async function openExternalUrl(url: string): Promise<void> {
    await transport.openExternalUrl(url)
  }

  async function createVault(password: string): Promise<string> {
    busy.value = true
    lastError.value = ''
    try {
      const res = await transport.createVault(password)
      doc.value = res.document
      keySlots.value = res.key_slots
      pendingRecoveryKey.value = res.recovery_key
      meta.value = res.meta ?? { ...meta.value, exists: true, key_slots: res.key_slots }
      unlocked.value = true
      pushTrayStatus()
      touchActivity()
      if (auth.value.authenticated) {
        scheduleAutoBackup(1500)
      }
      return res.recovery_key
    } catch (e) {
      lastError.value = e instanceof Error ? e.message : String(e)
      throw e
    } finally {
      busy.value = false
    }
  }

  async function unlock(secret: string, unlockMode: 'password' | 'recovery_key'): Promise<void> {
    busy.value = true
    lastError.value = ''
    try {
      const res = await transport.unlockVault(secret, unlockMode)
      doc.value = res.document
      keySlots.value = res.key_slots
      if (res.meta) meta.value = res.meta
      unlocked.value = true
      const firstActive = res.document.items.find((i) => !i.deleted_at)
      selectedItemId.value = firstActive?.id ?? null
      saveStatus.value = 'saved'
      backupStatus.value = meta.value.last_sync_at ? 'backed_up' : 'idle'
      pushTrayStatus()
      touchActivity()
    } catch (e) {
      lastError.value = e instanceof Error ? e.message : String(e)
      throw e
    } finally {
      busy.value = false
    }
  }

  async function pullFromCloud(): Promise<boolean> {
    busy.value = true
    lastError.value = ''
    try {
      const res = await transport.pullFromCloud()
      meta.value = await transport.getVaultMeta()
      return res.exists
    } catch (e) {
      lastError.value = e instanceof Error ? e.message : String(e)
      throw e
    } finally {
      busy.value = false
    }
  }

  async function lock(): Promise<void> {
    try {
      await flushPendingSave()
      await transport.lockVault()
    } finally {
      clearUnlockedMemory()
    }
  }

  function scheduleAutoBackup(delayMs = 3000): void {
    if (!unlocked.value || !auth.value.authenticated) return
    if (autoBackupTimer !== null) globalThis.clearTimeout(autoBackupTimer)
    autoBackupTimer = globalThis.setTimeout(() => {
      autoBackupTimer = null
      if (unlocked.value && auth.value.authenticated) {
        void syncNow({ silent: true }).catch(() => {
          backupStatus.value = 'offline'
        })
      }
    }, delayMs)
  }

  async function persist(): Promise<void> {
    if (!doc.value) return
    touchActivity()
    saveStatus.value = 'saving'
    try {
      if (transport.saveVaultWithMeta) {
        const res = await transport.saveVaultWithMeta(cloneDoc(doc.value))
        doc.value = res.document
        meta.value = {
          ...meta.value,
          local_sha256: res.local_sha256 ?? meta.value.local_sha256,
          local_size_bytes: res.local_size_bytes ?? meta.value.local_size_bytes,
          local_revision: res.local_revision ?? res.document.revision,
          local_updated_at: res.local_updated_at ?? res.document.updated_at,
        }
      } else {
        const saved = await transport.saveVault(cloneDoc(doc.value))
        doc.value = saved
      }
      saveStatus.value = 'saved'
      pushTrayStatus()
      scheduleAutoBackup(3000)
    } catch (e) {
      saveStatus.value = 'error'
      throw e
    }
  }

  function scheduleAutoSave(updated: VaultItem, recordHistory = true): void {
    if (!doc.value) return
    // Optimistically reflect edits in active doc immediately so UI stays snappy & never drops edits
    const idx = doc.value.items.findIndex((i) => i.id === updated.id)
    if (idx !== -1) {
      const prev = doc.value.items[idx]!
      const next = cloneDoc(updated)
      if (!pendingDraft && recordHistory) {
        pushItemHistory(prev)
        next.history = cloneDoc(prev.history)
      } else {
        next.history = cloneDoc(prev.history)
      }
      next.updated_at = utcNowIso8601()
      next.rev = prev.rev + 1
      next.device_id = mode.value
      doc.value.items[idx] = next
      pendingDraft = { item: cloneDoc(next), recordHistory: false }
    } else {
      pendingDraft = { item: cloneDoc(updated), recordHistory }
    }

    saveStatus.value = 'saving'
    if (autoSaveTimer !== null) globalThis.clearTimeout(autoSaveTimer)
    autoSaveTimer = globalThis.setTimeout(() => {
      autoSaveTimer = null
      void flushPendingSave()
    }, 600)
  }

  async function flushPendingSave(): Promise<void> {
    if (autoSaveTimer !== null) {
      globalThis.clearTimeout(autoSaveTimer)
      autoSaveTimer = null
    }
    if (!pendingDraft || !doc.value) return
    pendingDraft = null
    await persist()
  }

  async function selectItem(itemId: string | null): Promise<void> {
    if (selectedItemId.value === itemId) return
    await flushPendingSave()
    selectedItemId.value = itemId
  }

  async function syncNow(opts: { silent?: boolean } = {}): Promise<{ conflictCount: number }> {
    await flushPendingSave()
    syncing.value = true
    backupStatus.value = 'backing_up'
    lastSyncError.value = ''
    lastSyncErrorCode.value = ''
    pushTrayStatus()
    if (!opts.silent) lastError.value = ''
    try {
      const res = await transport.syncVault()
      doc.value = res.document
      if (res.meta) {
        meta.value = res.meta
      } else {
        meta.value = { ...meta.value, last_sync_at: res.last_sync_at }
      }
      isOffline.value = false
      rollbackWarning.value = Boolean(res.rollback_warning)
      backupStatus.value = 'backed_up'
      if (res.conflict_item_ids.length > 0) {
        recordSyncEvent('conflict', `Synced with ${res.conflict_item_ids.length} conflict copy`)
        notifyCalmAlert(
          'Sync Conflict Detected',
          `${res.conflict_item_ids.length} page needs review. Click to open Conflicts.`,
          'warning',
          'open_conflicts',
        )
      } else if (res.merged) {
        recordSyncEvent('merged', 'Merged changes from another device')
      } else if (res.pushed) {
        recordSyncEvent('pushed', `Backed up Rev #${res.document.revision} to Drive`)
      } else if (res.pulled) {
        recordSyncEvent('pulled', `Pulled Rev #${res.document.revision} from Drive`)
      } else {
        recordSyncEvent('pushed', 'Already up to date with Drive')
      }
      pushTrayStatus()
      return { conflictCount: res.conflict_item_ids.length }
    } catch (e) {
      const msg = e instanceof Error ? e.message : String(e)
      lastSyncError.value = msg
      if (msg.startsWith('DEVICE_REVOKED:')) {
        lastSyncErrorCode.value = 'DEVICE_REVOKED'
        auth.value = { ...auth.value, authenticated: false }
        recordSyncEvent('error', 'Device revoked — sign in again')
      } else if (msg.startsWith('GOOGLE_REAUTH_REQUIRED:') || msg.startsWith('AUTH_EXPIRED:')) {
        lastSyncErrorCode.value = 'GOOGLE_REAUTH_REQUIRED'
        recordSyncEvent('error', 'Google session expired — reconnect')
      } else {
        backupStatus.value = 'offline'
        recordSyncEvent('offline', 'Offline — saved locally')
        notifyCalmAlert(
          'Drive Sync Paused',
          'Your latest changes are safely saved on this PC. We will retry when back online.',
          'error',
          'open_sync_popover',
        )
      }
      pushTrayStatus()
      if (!opts.silent) lastError.value = msg
      throw e
    } finally {
      syncing.value = false
      pushTrayStatus()
    }
  }

  async function copySecret(text: string): Promise<void> {
    touchActivity()
    await transport.copySecret(text, clipboardClearSeconds.value)
  }

  async function rotatePassword(newPassword: string): Promise<void> {
    await flushPendingSave()
    keySlots.value = await transport.rotatePassword(newPassword)
  }

  async function rotateRecoveryKey(): Promise<string> {
    await flushPendingSave()
    const res = await transport.rotateRecoveryKey()
    keySlots.value = res.key_slots
    return res.recovery_key
  }

  async function exportEncryptedBackup(): Promise<{ bytes: Uint8Array; filename: string }> {
    await flushPendingSave()
    return transport.exportEncrypted()
  }

  async function importEncryptedBackup(bytes: Uint8Array): Promise<void> {
    await transport.importEncrypted(bytes)
    clearUnlockedMemory()
    meta.value = await transport.getVaultMeta()
  }

  // Folder & Page CRUD helpers
  async function createFolder(name: string, parentId: string | null = null): Promise<VaultFolder> {
    if (!doc.value) throw new Error('Vault locked')
    const folder: VaultFolder = {
      id: generateUuidV4(),
      parent_id: parentId,
      name: name.trim(),
      icon: 'folder',
      sort_order: doc.value.folders.length,
      updated_at: utcNowIso8601(),
      deleted_at: null,
    }
    doc.value.folders.push(folder)
    await persist()
    return folder
  }

  async function renameFolder(folderId: string, name: string): Promise<void> {
    if (!doc.value) return
    const f = doc.value.folders.find((x) => x.id === folderId)
    if (!f) return
    f.name = name.trim()
    f.updated_at = utcNowIso8601()
    await persist()
  }

  async function deleteFolder(folderId: string): Promise<void> {
    if (!doc.value) return
    const now = utcNowIso8601()
    const f = doc.value.folders.find((x) => x.id === folderId)
    if (!f) return
    f.deleted_at = now
    f.updated_at = now
    for (const item of doc.value.items) {
      if (item.folder_id === folderId) {
        item.folder_id = null
        item.updated_at = now
        item.rev += 1
      }
    }
    if (navFilter.value.kind === 'folder' && navFilter.value.folderId === folderId) {
      navFilter.value = { kind: 'all' }
    }
    await persist()
  }

  async function createPage(starter: PageStarter = 'blank', title?: string): Promise<VaultItem> {
    if (!doc.value) throw new Error('Vault locked')
    await flushPendingSave()
    const now = utcNowIso8601()
    const preset = buildStarterBlocks(starter)
    const activeFolderId = navFilter.value.kind === 'folder' ? navFilter.value.folderId : null
    const activeTags = navFilter.value.kind === 'tag' ? [navFilter.value.tag] : []
    const item: VaultItem = {
      id: generateUuidV4(),
      type: starter === 'api_keys' ? 'kv_set' : 'note',
      title: title?.trim() || preset.defaultTitle,
      icon: preset.icon,
      folder_id: activeFolderId,
      tags: activeTags,
      favorite: navFilter.value.kind === 'favorites',
      created_at: now,
      updated_at: now,
      rev: 1,
      device_id: mode.value,
      deleted_at: null,
      summary: '',
      kv_fields: [],
      note_content: '',
      note_format: 'markdown',
      note_language: 'markdown',
      blocks: preset.blocks,
      history: [],
    }
    doc.value.items.unshift(item)
    selectedItemId.value = item.id
    await persist()
    return item
  }

  async function createItem(type: 'kv_set' | 'note', title?: string): Promise<VaultItem> {
    return createPage(type === 'kv_set' ? 'api_keys' : 'blank', title)
  }

  async function updateItem(updated: VaultItem, recordHistory = true): Promise<void> {
    if (!doc.value) return
    const idx = doc.value.items.findIndex((i) => i.id === updated.id)
    if (idx === -1) return
    const prev = doc.value.items[idx]!
    const next = cloneDoc(updated)
    if (recordHistory) {
      pushItemHistory(prev)
      next.history = cloneDoc(prev.history)
    }
    next.updated_at = utcNowIso8601()
    next.rev = prev.rev + 1
    next.device_id = mode.value
    doc.value.items[idx] = next
    pendingDraft = null
    await persist()
  }

  async function toggleFavorite(itemId: string): Promise<void> {
    if (!doc.value) return
    const item = doc.value.items.find((i) => i.id === itemId)
    if (!item) return
    item.favorite = !item.favorite
    item.updated_at = utcNowIso8601()
    item.rev += 1
    await persist()
  }

  async function softDeleteItem(itemId: string): Promise<void> {
    if (!doc.value) return
    await flushPendingSave()
    const item = doc.value.items.find((i) => i.id === itemId)
    if (!item) return
    item.deleted_at = utcNowIso8601()
    item.updated_at = item.deleted_at
    item.rev += 1
    if (selectedItemId.value === itemId) {
      selectedItemId.value = null
    }
    await persist()
  }

  async function restoreItem(itemId: string): Promise<void> {
    if (!doc.value) return
    const item = doc.value.items.find((i) => i.id === itemId)
    if (!item) return
    item.deleted_at = null
    item.updated_at = utcNowIso8601()
    item.rev += 1
    await persist()
  }

  async function resolveConflictKeep(itemId: string): Promise<void> {
    if (!doc.value) return
    const item = doc.value.items.find((i) => i.id === itemId)
    if (!item) return
    item.tags = item.tags.filter((t) => t !== 'sync-conflict')
    item.title = item.title.replace(/\s*\(Conflict Copy\)$/, '')
    item.updated_at = utcNowIso8601()
    item.rev += 1
    await persist()
  }

  async function mergeKvFieldsIntoItem(itemId: string, fields: KvField[]): Promise<void> {
    if (!doc.value) return
    const item = doc.value.items.find((i) => i.id === itemId)
    if (!item) return
    const copy = cloneDoc(item)
    copy.kv_fields.push(...fields)
    await updateItem(copy, true)
  }

  // Derived collections
  const activeFolders = computed(() =>
    (doc.value?.folders ?? [])
      .filter((f) => !f.deleted_at)
      .sort((a, b) => a.sort_order - b.sort_order || a.name.localeCompare(b.name)),
  )

  const allTags = computed(() => {
    const counts = new Map<string, number>()
    for (const item of doc.value?.items ?? []) {
      if (item.deleted_at) continue
      for (const t of item.tags) {
        if (t === 'sync-conflict') continue
        counts.set(t, (counts.get(t) ?? 0) + 1)
      }
    }
    return Array.from(counts.entries())
      .map(([tag, count]) => ({ tag, count }))
      .sort((a, b) => a.tag.localeCompare(b.tag))
  })

  const stats = computed(() => {
    const items = doc.value?.items ?? []
    let all = 0
    let favorites = 0
    let conflicts = 0
    let trash = 0
    for (const i of items) {
      if (i.deleted_at) trash++
      else {
        all++
        if (i.favorite) favorites++
        if (i.tags.includes('sync-conflict')) conflicts++
      }
    }
    return { all, favorites, conflicts, trash }
  })

  const filteredItems = computed(() => {
    const items = doc.value?.items ?? []
    const folders = doc.value?.folders ?? []
    const q = searchQuery.value.trim().toLowerCase()
    const filter = navFilter.value

    return items
      .filter((item) => {
        if (filter.kind === 'trash') {
          if (!item.deleted_at) return false
        } else if (item.deleted_at) {
          return false
        }
        if (filter.kind === 'favorites' && !item.favorite) return false
        if (filter.kind === 'conflicts' && !item.tags.includes('sync-conflict')) return false
        if (filter.kind === 'folder' && item.folder_id !== filter.folderId) return false
        if (filter.kind === 'tag' && !item.tags.includes(filter.tag)) return false

        if (!q) return true
        const folderPath = buildFolderPath(item.folder_id, folders).toLowerCase()
        if (
          item.title.toLowerCase().includes(q) ||
          item.summary.toLowerCase().includes(q) ||
          folderPath.includes(q) ||
          item.tags.some((t) => t.toLowerCase().includes(q)) ||
          item.note_content.toLowerCase().includes(q) ||
          item.kv_fields.some(
            (kv) =>
              kv.key.toLowerCase().includes(q) ||
              kv.note.toLowerCase().includes(q) ||
              (includeValuesInSearch.value && kv.value.toLowerCase().includes(q)),
          )
        ) {
          return true
        }
        for (const b of item.blocks ?? []) {
          if (
            b.text.toLowerCase().includes(q) ||
            b.label.toLowerCase().includes(q) ||
            b.note.toLowerCase().includes(q) ||
            (includeValuesInSearch.value && b.value.toLowerCase().includes(q))
          ) {
            return true
          }
          if (b.checklist_items?.some((c) => c.text.toLowerCase().includes(q))) return true
          if (
            b.kv_rows?.some(
              (r) =>
                r.key.toLowerCase().includes(q) ||
                r.note.toLowerCase().includes(q) ||
                (includeValuesInSearch.value && r.value.toLowerCase().includes(q)),
            )
          ) {
            return true
          }
        }
        return false
      })
      .sort((a, b) => b.updated_at.localeCompare(a.updated_at))
  })

  const selectedItem = computed<VaultItem | null>(() => {
    if (!selectedItemId.value || !doc.value) return null
    return doc.value.items.find((i) => i.id === selectedItemId.value) ?? null
  })

  // Flattened index for Ctrl+K instant secret copying without opening the page
  const quickSecrets = computed<QuickSecretEntry[]>(() => {
    const out: QuickSecretEntry[] = []
    for (const item of doc.value?.items ?? []) {
      if (item.deleted_at) continue
      const blocks = ensureItemBlocks(item)
      for (const b of blocks) {
        if (b.kind === 'secret' && b.value) {
          out.push({
            id: b.id,
            itemId: item.id,
            pageTitle: item.title,
            label: b.label || 'Secret',
            value: b.value,
            fieldKind: b.field_kind,
          })
        } else if (b.kind === 'kv_table') {
          for (const row of b.kv_rows) {
            if (row.key && row.value) {
              out.push({
                id: row.id,
                itemId: item.id,
                pageTitle: item.title,
                label: row.key,
                value: row.value,
                fieldKind: 'secret',
              })
            }
          }
        }
      }
    }
    return out
  })

  return {
    initialized,
    mode,
    systemDark,
    auth,
    meta,
    unlocked,
    busy,
    syncing,
    loginInProgress,
    needsOAuthSetup,
    cloudBackupDetected,
    lastError,
    doc,
    keySlots,
    pendingRecoveryKey,
    saveStatus,
    backupStatus,
    syncState,
    syncHistory,
    lastSyncError,
    lastSyncErrorCode,
    rollbackWarning,
    isOffline,
    desktopPrefs,
    hotkeyStatus,
    browserNotificationsEnabled,
    navFilter,
    searchQuery,
    selectedItemId,
    autoLockMinutes,
    clipboardClearSeconds,
    includeValuesInSearch,
    activeFolders,
    allTags,
    stats,
    filteredItems,
    selectedItem,
    quickSecrets,
    onGoogleLoginOutcome,
    onDesktopAction,
    touchActivity,
    bootstrap,
    updateDesktopPrefs,
    quitDesktopApp,
    confirmRecoveryKit,
    toggleBrowserNotifications,
    configureGoogleOAuth,
    startGoogleLogin,
    cancelGoogleLogin,
    logout,
    openExternalUrl,
    createVault,
    unlock,
    pullFromCloud,
    lock,
    syncNow,
    copySecret,
    rotatePassword,
    rotateRecoveryKey,
    exportEncryptedBackup,
    importEncryptedBackup,
    createFolder,
    renameFolder,
    deleteFolder,
    createPage,
    createItem,
    selectItem,
    scheduleAutoSave,
    flushPendingSave,
    updateItem,
    toggleFavorite,
    softDeleteItem,
    restoreItem,
    resolveConflictKeep,
    mergeKvFieldsIntoItem,
  }
})
