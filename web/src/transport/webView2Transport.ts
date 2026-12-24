import { base64Decode, base64Encode } from '@/crypto/primitives'
import type { KeySlot } from '@/crypto/vaultEnvelope'
import type { VaultDocument } from '@/model/vaultDocument'
import type {
  AppInfo,
  AuthStatus,
  ConfigureOAuthInput,
  ConfigureOAuthResult,
  CreateVaultResult,
  DesktopActionEvent,
  DesktopPrefs,
  DesktopPrefsResponse,
  GoogleLoginEvent,
  GoogleLoginStartResult,
  ITransport,
  SaveVaultTelemetry,
  SyncResult,
  SyncStateKind,
  UnlockVaultResult,
  VaultMeta,
} from './types'

interface RpcMessage {
  jsonrpc: '2.0'
  id?: number | string | null
  method?: string
  params?: Record<string, unknown>
  result?: unknown
  error?: { code: number; message: string }
}

declare global {
  interface Window {
    chrome?: {
      webview?: {
        postMessage(message: unknown): void
        addEventListener(type: 'message', listener: (ev: MessageEvent) => void): void
      }
    }
  }
}

export function isWebView2Available(): boolean {
  return typeof window !== 'undefined' && Boolean(window.chrome?.webview?.postMessage)
}

export class WebView2Transport implements ITransport {
  readonly mode = 'desktop' as const
  private nextId = 1
  private pending = new Map<number, { resolve: (v: unknown) => void; reject: (e: Error) => void }>()
  private lockListeners: Array<() => void> = []
  private loginListeners: Array<(ev: GoogleLoginEvent) => void> = []
  private actionListeners: Array<(ev: DesktopActionEvent) => void> = []

  constructor() {
    window.chrome?.webview?.addEventListener('message', (ev: MessageEvent) => {
      const msg = (typeof ev.data === 'string' ? JSON.parse(ev.data) : ev.data) as RpcMessage
      if (msg.method === 'vault.locked') {
        for (const cb of this.lockListeners) cb()
        return
      }
      if (msg.method === 'auth.googleLoginCompleted') {
        for (const cb of this.loginListeners) {
          cb({ type: 'completed', status: (msg.params ?? {}) as unknown as AuthStatus })
        }
        return
      }
      if (msg.method === 'auth.googleLoginCancelled') {
        for (const cb of this.loginListeners) cb({ type: 'cancelled' })
        return
      }
      if (msg.method === 'auth.googleLoginFailed') {
        const message =
          typeof msg.params?.message === 'string' ? msg.params.message : 'Google sign-in failed.'
        for (const cb of this.loginListeners) cb({ type: 'failed', message })
        return
      }
      if (msg.method === 'ui.openQuickFind') {
        for (const cb of this.actionListeners) cb({ type: 'open_quick_find' })
        return
      }
      if (msg.method === 'sync.backgroundTick') {
        for (const cb of this.actionListeners) cb({ type: 'background_sync' })
        return
      }
      if (msg.method === 'app.prepareHideToTray') {
        for (const cb of this.actionListeners) cb({ type: 'prepare_hide_to_tray' })
        return
      }
      if (msg.method === 'notification.clicked') {
        const action = typeof msg.params?.action === 'string' ? msg.params.action : 'focus_window'
        for (const cb of this.actionListeners) cb({ type: 'notification_click', action })
        return
      }
      if (typeof msg.id === 'number') {
        const entry = this.pending.get(msg.id)
        if (!entry) return
        this.pending.delete(msg.id)
        if (msg.error) {
          entry.reject(new Error(msg.error.message))
        } else {
          entry.resolve(msg.result)
        }
      }
    })
  }

  onVaultLockedExternally(cb: () => void): void {
    this.lockListeners.push(cb)
  }

  onGoogleLoginEvent(cb: (ev: GoogleLoginEvent) => void): void {
    this.loginListeners.push(cb)
  }

  onDesktopAction(cb: (ev: DesktopActionEvent) => void): void {
    this.actionListeners.push(cb)
  }

  private call<T>(method: string, params: Record<string, unknown> = {}): Promise<T> {
    const id = this.nextId++
    return new Promise<T>((resolve, reject) => {
      this.pending.set(id, {
        resolve: (v) => resolve(v as T),
        reject,
      })
      window.chrome?.webview?.postMessage({ jsonrpc: '2.0', id, method, params })
    })
  }

  async getAppInfo(): Promise<AppInfo> {
    return this.call<AppInfo>('app.info')
  }

  async setNativeTheme(dark: boolean): Promise<void> {
    await this.call('app.setTheme', { dark })
  }

  async openExternalUrl(url: string): Promise<void> {
    await this.call('app.openExternal', { url })
  }

  async getAuthStatus(): Promise<AuthStatus> {
    return this.call<AuthStatus>('auth.status')
  }

  async configureGoogleOAuth(input: ConfigureOAuthInput): Promise<ConfigureOAuthResult> {
    return this.call<ConfigureOAuthResult>('auth.configureOAuth', { ...input })
  }

  async configureCloudBroker(
    brokerUrl: string,
  ): Promise<{ ok: boolean; broker_url: string; oauth_configured: boolean }> {
    return this.call('auth.configureCloudBroker', { broker_url: brokerUrl })
  }

  async startGoogleLogin(): Promise<GoogleLoginStartResult> {
    return this.call<GoogleLoginStartResult>('auth.googleLogin')
  }

  async cancelGoogleLogin(): Promise<void> {
    await this.call('auth.cancelGoogleLogin')
  }

  async logout(): Promise<void> {
    await this.call('auth.logout')
  }

  async getVaultMeta(): Promise<VaultMeta> {
    return this.call<VaultMeta>('vault.meta')
  }

  async createVault(password: string): Promise<CreateVaultResult> {
    return this.call<CreateVaultResult>('vault.create', { password })
  }

  async unlockVault(secret: string, mode: 'password' | 'recovery_key'): Promise<UnlockVaultResult> {
    return this.call<UnlockVaultResult>('vault.unlock', { secret, mode })
  }

  async pullFromCloud(): Promise<{ exists: boolean; size?: number }> {
    return this.call('vault.pullFromCloud')
  }

  async saveVault(document: VaultDocument): Promise<VaultDocument> {
    const res = await this.call<SaveVaultTelemetry>('vault.save', { document })
    return res.document
  }

  async saveVaultWithMeta(document: VaultDocument): Promise<SaveVaultTelemetry> {
    return this.call<SaveVaultTelemetry>('vault.save', { document })
  }

  async syncVault(): Promise<SyncResult> {
    return this.call<SyncResult>('vault.sync')
  }

  async rotatePassword(newPassword: string): Promise<KeySlot[]> {
    const res = await this.call<{ key_slots: KeySlot[] }>('vault.rotatePassword', {
      new_password: newPassword,
    })
    return res.key_slots
  }

  async rotateRecoveryKey(): Promise<{ recovery_key: string; key_slots: KeySlot[] }> {
    return this.call('vault.rotateRecoveryKey')
  }

  async exportEncrypted(): Promise<{ bytes: Uint8Array; filename: string }> {
    const res = await this.call<{ blob_b64: string; filename: string }>('vault.exportEncrypted')
    return { bytes: base64Decode(res.blob_b64), filename: res.filename }
  }

  async importEncrypted(bytes: Uint8Array): Promise<void> {
    await this.call('vault.importEncrypted', { blob_b64: base64Encode(bytes) })
  }

  async lockVault(): Promise<void> {
    await this.call('vault.lock')
  }

  async copySecret(text: string, clearAfterSeconds: number): Promise<void> {
    await this.call('clipboard.copySecret', { text, clear_after_seconds: clearAfterSeconds })
  }

  async getDesktopPrefs(): Promise<DesktopPrefsResponse> {
    return this.call<DesktopPrefsResponse>('desktop.getPrefs')
  }

  async updateDesktopPrefs(patch: Partial<DesktopPrefs>): Promise<DesktopPrefsResponse> {
    return this.call<DesktopPrefsResponse>('desktop.updatePrefs', { ...patch })
  }

  async sendNativeNotification(
    title: string,
    body: string,
    severity: 'info' | 'warning' | 'error',
    action = 'focus_window',
  ): Promise<void> {
    await this.call('desktop.notify', { title, body, severity, action })
  }

  async updateTrayStatus(syncState: SyncStateKind, label: string): Promise<void> {
    await this.call('desktop.updateTrayStatus', { sync_state: syncState, label })
  }

  async quitApp(): Promise<void> {
    await this.call('desktop.quit')
  }

  async confirmRecoveryKit(): Promise<boolean> {
    const res = await this.call<{ ok: boolean }>('account.confirmRecoveryKit')
    return Boolean(res.ok)
  }
}
