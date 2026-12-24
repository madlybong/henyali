import type { KeySlot } from '@/crypto/vaultEnvelope'
import type { VaultDocument } from '@/model/vaultDocument'

export type SyncStateKind =
  | 'synced'
  | 'syncing'
  | 'pending_local'
  | 'offline'
  | 'conflict'
  | 'error'
  | 'not_connected'

export interface SyncActivityEntry {
  id: string
  at: string
  kind: 'pushed' | 'pulled' | 'merged' | 'conflict' | 'error' | 'offline'
  message: string
}

export interface DesktopPrefs {
  cloud_auth_url: string
  native_notifications: boolean
  close_to_tray: boolean
  first_tray_hide_notified: boolean
  launch_at_startup: boolean
  global_hotkeys_enabled: boolean
  hotkey_summon: string
  hotkey_lock: string
}

export interface HotkeyStatus {
  summon: 'registered' | 'conflict' | 'invalid' | 'disabled' | string
  lock: 'registered' | 'conflict' | 'invalid' | 'disabled' | string
}

export interface DesktopPrefsResponse {
  prefs: DesktopPrefs
  hotkey_status: HotkeyStatus
}

export type DesktopActionEvent =
  | { type: 'open_quick_find' }
  | { type: 'background_sync' }
  | { type: 'prepare_hide_to_tray' }
  | { type: 'notification_click'; action: string }

export interface AppInfo {
  mode: 'desktop' | 'web'
  version: string
  device_id?: string
  vault_exists: boolean
  unlocked: boolean
  oauth_configured: boolean
  auth_mode?: 'broker' | 'direct' | 'unconfigured'
  broker_url?: string
  system_dark?: boolean
}

export interface AuthUser {
  sub: string
  email: string
  name: string
  picture?: string
  recovery_email?: string | null
  recovery_kit_confirmed_at?: string | null
}

export interface AuthStatus {
  authenticated: boolean
  single_user: boolean
  oauth_configured: boolean
  auth_mode?: 'broker' | 'direct' | 'unconfigured'
  broker_url?: string
  device_id?: string
  client_id_preview?: string
  remote_exists?: boolean
  user?: AuthUser
}

export interface GoogleLoginStartResult {
  started: boolean
  needs_oauth_setup?: boolean
  already_running?: boolean
}

export interface ConfigureOAuthInput {
  raw_json?: string
  client_id?: string
  client_secret?: string
}

export interface ConfigureOAuthResult {
  ok: boolean
  oauth_configured: boolean
  client_id_preview?: string
}

export interface VaultMeta {
  exists: boolean
  local_exists?: boolean
  local_revision?: number
  local_sha256?: string
  local_size_bytes?: number
  local_updated_at?: string
  remote_exists?: boolean
  remote_file_id?: string
  remote_revision?: number
  remote_sha256?: string
  remote_size_bytes?: number
  remote_updated_at?: string
  has_prev_backup?: boolean
  etag?: string
  head_revision_id?: string
  last_sync_at?: string
  last_error_code?: string
  last_error_message?: string
  key_slots: KeySlot[]
}

export interface CreateVaultResult {
  document: VaultDocument
  recovery_key: string
  key_slots: KeySlot[]
  meta?: VaultMeta
}

export interface UnlockVaultResult {
  document: VaultDocument
  key_slots: KeySlot[]
  meta?: VaultMeta
}

export interface SaveVaultTelemetry {
  document: VaultDocument
  local_sha256?: string
  local_size_bytes?: number
  local_revision?: number
  local_updated_at?: string
}

export interface SyncResult {
  ok: boolean
  pushed: boolean
  pulled: boolean
  merged: boolean
  rollback_warning?: boolean
  conflict_item_ids: string[]
  last_sync_at: string
  document: VaultDocument
  meta?: VaultMeta
}

export type GoogleLoginEvent =
  | { type: 'completed'; status: AuthStatus }
  | { type: 'cancelled' }
  | { type: 'failed'; message: string }

export interface ITransport {
  readonly mode: 'desktop' | 'web'
  onVaultLockedExternally?(cb: () => void): void
  onGoogleLoginEvent?(cb: (ev: GoogleLoginEvent) => void): void
  onDesktopAction?(cb: (ev: DesktopActionEvent) => void): void
  getAppInfo(): Promise<AppInfo>
  setNativeTheme(dark: boolean): Promise<void>
  openExternalUrl(url: string): Promise<void>
  getAuthStatus(): Promise<AuthStatus>
  configureGoogleOAuth(input: ConfigureOAuthInput): Promise<ConfigureOAuthResult>
  configureCloudBroker?(brokerUrl: string): Promise<{ ok: boolean; broker_url: string; oauth_configured: boolean }>
  startGoogleLogin(): Promise<GoogleLoginStartResult>
  cancelGoogleLogin(): Promise<void>
  logout(): Promise<void>
  getVaultMeta(): Promise<VaultMeta>
  createVault(password: string): Promise<CreateVaultResult>
  unlockVault(secret: string, mode: 'password' | 'recovery_key'): Promise<UnlockVaultResult>
  pullFromCloud(): Promise<{ exists: boolean; size?: number }>
  saveVault(document: VaultDocument): Promise<VaultDocument>
  saveVaultWithMeta?(document: VaultDocument): Promise<SaveVaultTelemetry>
  syncVault(): Promise<SyncResult>
  rotatePassword(newPassword: string): Promise<KeySlot[]>
  rotateRecoveryKey(): Promise<{ recovery_key: string; key_slots: KeySlot[] }>
  exportEncrypted(): Promise<{ bytes: Uint8Array; filename: string }>
  importEncrypted(bytes: Uint8Array): Promise<void>
  lockVault(): Promise<void>
  copySecret(text: string, clearAfterSeconds: number): Promise<void>
  getDesktopPrefs?(): Promise<DesktopPrefsResponse>
  updateDesktopPrefs?(patch: Partial<DesktopPrefs>): Promise<DesktopPrefsResponse>
  sendNativeNotification?(
    title: string,
    body: string,
    severity: 'info' | 'warning' | 'error',
    action?: string,
  ): Promise<void>
  updateTrayStatus?(syncState: SyncStateKind, label: string): Promise<void>
  quitApp?(): Promise<void>
  confirmRecoveryKit?(): Promise<boolean>
}
