import {
  bytesToArrayBuffer,
  secureWipe,
  sha256,
  hexEncode,
  utcNowIso8601,
  utf8Encode,
} from '@/crypto/primitives'
import {
  createNewVaultKeys,
  decryptEnvelopeWithDek,
  parseEnvelope,
  rotatePasswordSlot,
  rotateRecoverySlot,
  sealEnvelope,
  unlockWithPassword,
  unlockWithRecoveryKey,
  type KeySlot,
  type VaultHeader,
} from '@/crypto/vaultEnvelope'
import { threeWayMerge } from '@/merge/threeWayMerge'
import { cloneDoc, createEmptyDocument, type VaultDocument } from '@/model/vaultDocument'
import type {
  AppInfo,
  AuthStatus,
  ConfigureOAuthInput,
  ConfigureOAuthResult,
  CreateVaultResult,
  GoogleLoginStartResult,
  ITransport,
  SyncResult,
  UnlockVaultResult,
  VaultMeta,
} from './types'

/**
 * True Zero-Knowledge Web Transport.
 * ALL Argon2id / HKDF / AES-256-GCM cryptography, gzip compression, search, and 3-way merge
 * execute strictly inside the browser. Only opaque `vault.v1.enc` ciphertext ever crosses the network
 * to `henyali-server` or Google Drive `appDataFolder`.
 */
export class HttpZeroKnowledgeTransport implements ITransport {
  readonly mode = 'web' as const
  private header: VaultHeader | null = null
  private dek: Uint8Array | null = null
  private baseDoc: VaultDocument | null = null
  private currentDoc: VaultDocument | null = null
  private remoteEtag = ''
  private lastSyncAt = ''
  private clipboardTimer: number | null = null
  private lastCopiedHash = ''

  async getAppInfo(): Promise<AppInfo> {
    const auth = await this.getAuthStatus()
    return {
      mode: 'web',
      version: '0.2.0',
      vault_exists: false,
      unlocked: this.dek !== null,
      oauth_configured: auth.oauth_configured,
      system_dark:
        typeof window !== 'undefined' &&
        window.matchMedia?.('(prefers-color-scheme: dark)').matches,
    }
  }

  async setNativeTheme(_dark: boolean): Promise<void> {
    // No native title bar on web
  }

  async openExternalUrl(url: string): Promise<void> {
    if (url.startsWith('https://') || url.startsWith('http://')) {
      window.open(url, '_blank', 'noopener,noreferrer')
    }
  }

  async getAuthStatus(): Promise<AuthStatus> {
    const resp = await fetch('/auth/me', { credentials: 'same-origin' })
    if (!resp.ok) return { authenticated: false, single_user: true, oauth_configured: false }
    return (await resp.json()) as AuthStatus
  }

  async configureGoogleOAuth(_input: ConfigureOAuthInput): Promise<ConfigureOAuthResult> {
    throw new Error('Configure Google OAuth credentials on the server host.')
  }

  async startGoogleLogin(): Promise<GoogleLoginStartResult> {
    window.location.assign('/auth/google/start')
    return { started: true }
  }

  async cancelGoogleLogin(): Promise<void> {
    // Browser navigation redirect cannot be cancelled programmatically
  }

  async logout(): Promise<void> {
    await this.lockVault()
    await fetch('/auth/logout', { method: 'POST', credentials: 'same-origin' })
  }

  async getVaultMeta(): Promise<VaultMeta> {
    const resp = await fetch('/api/v1/vault/meta', { credentials: 'same-origin' })
    if (resp.status === 401) {
      return { exists: false, key_slots: this.header?.key_slots ?? [] }
    }
    if (!resp.ok) throw new Error('Failed to fetch vault metadata')
    const data = (await resp.json()) as VaultMeta
    this.remoteEtag = data.etag ?? this.remoteEtag
    this.lastSyncAt = data.last_sync_at ?? this.lastSyncAt
    return { ...data, key_slots: this.header?.key_slots ?? [] }
  }

  async createVault(password: string): Promise<CreateVaultResult> {
    if (password.length < 8) throw new Error('Master password must be at least 8 characters')
    const { unlocked, formattedRecoveryKey } = await createNewVaultKeys(password)
    const doc = createEmptyDocument(unlocked.header.vault_id, 'web')
    unlocked.header.revision = doc.revision

    const blob = await sealEnvelope(unlocked.header, unlocked.dek, JSON.stringify(doc))
    const resp = await fetch('/api/v1/vault/blob', {
      method: 'PUT',
      credentials: 'same-origin',
      headers: { 'Content-Type': 'application/octet-stream' },
      body: bytesToArrayBuffer(blob),
    })
    if (!resp.ok) {
      throw new Error(`Failed to save encrypted vault to server (HTTP ${resp.status})`)
    }
    const meta = (await resp.json()) as { etag?: string; last_sync_at?: string }
    this.header = unlocked.header
    this.dek = unlocked.dek
    this.baseDoc = cloneDoc(doc)
    this.currentDoc = cloneDoc(doc)
    this.remoteEtag = resp.headers.get('ETag') ?? meta.etag ?? ''
    this.lastSyncAt = meta.last_sync_at ?? utcNowIso8601()

    return {
      document: doc,
      recovery_key: formattedRecoveryKey,
      key_slots: this.header.key_slots,
    }
  }

  async unlockVault(secret: string, mode: 'password' | 'recovery_key'): Promise<UnlockVaultResult> {
    const resp = await fetch('/api/v1/vault/blob', { credentials: 'same-origin' })
    if (resp.status === 404) throw new Error('No encrypted vault found on server or Google Drive')
    if (!resp.ok) throw new Error(`Failed to download encrypted vault (HTTP ${resp.status})`)
    const blob = new Uint8Array(await resp.arrayBuffer())
    const etag = resp.headers.get('ETag') ?? ''

    const res =
      mode === 'recovery_key'
        ? await unlockWithRecoveryKey(blob, secret)
        : await unlockWithPassword(blob, secret)
    if (!res) {
      throw new Error(
        mode === 'recovery_key'
          ? 'Invalid Emergency Recovery Key'
          : 'Incorrect Master Password or corrupted vault',
      )
    }
    const doc = JSON.parse(res.plaintextJson) as VaultDocument
    this.header = res.unlocked.header
    this.dek = res.unlocked.dek
    this.baseDoc = cloneDoc(doc)
    this.currentDoc = cloneDoc(doc)
    this.remoteEtag = etag
    return { document: doc, key_slots: this.header.key_slots }
  }

  async pullFromCloud(): Promise<{ exists: boolean; size?: number }> {
    const meta = await this.getVaultMeta()
    return { exists: meta.exists }
  }

  async saveVault(document: VaultDocument): Promise<VaultDocument> {
    if (!this.header || !this.dek) throw new Error('Vault is locked')
    const nextDoc = cloneDoc(document)
    nextDoc.vault_id = this.header.vault_id
    nextDoc.revision = (this.currentDoc?.revision ?? nextDoc.revision) + 1
    nextDoc.updated_at = utcNowIso8601()
    nextDoc.last_device_id = 'web'
    this.currentDoc = nextDoc

    const syncRes = await this.syncVault()
    return syncRes.document
  }

  async syncVault(): Promise<SyncResult> {
    if (!this.header || !this.dek || !this.currentDoc) throw new Error('Vault is locked')

    let pulled = false
    let merged = false
    let conflictItemIds: string[] = []

    for (let attempt = 0; attempt < 3; attempt++) {
      if (attempt > 0) {
        const dlResp = await fetch('/api/v1/vault/blob', { credentials: 'same-origin' })
        if (!dlResp.ok) throw new Error(`Failed to pull remote vault for merge (HTTP ${dlResp.status})`)
        pulled = true
        this.remoteEtag = dlResp.headers.get('ETag') ?? ''
        const remoteBlob = new Uint8Array(await dlResp.arrayBuffer())
        const decoded = await decryptEnvelopeWithDek(remoteBlob, this.dek)
        if (!decoded) {
          throw new Error('Remote vault could not be decrypted with current key')
        }
        const remoteDoc = JSON.parse(decoded.plaintextJson) as VaultDocument
        const mergeOut = threeWayMerge(this.baseDoc, this.currentDoc, remoteDoc)
        this.currentDoc = mergeOut.merged
        this.header = decoded.header
        merged = true
        conflictItemIds = mergeOut.conflictItemIds
      }

      this.header.revision = this.currentDoc.revision
      const blob = await sealEnvelope(this.header, this.dek, JSON.stringify(this.currentDoc))
      const headers: Record<string, string> = { 'Content-Type': 'application/octet-stream' }
      if (this.remoteEtag) headers['If-Match'] = this.remoteEtag

      const putResp = await fetch('/api/v1/vault/blob', {
        method: 'PUT',
        credentials: 'same-origin',
        headers,
        body: bytesToArrayBuffer(blob),
      })
      if (putResp.status === 412) {
        continue // Concurrent update -> loop pulls, decrypts, runs 3-way merge, retries
      }
      if (!putResp.ok) {
        throw new Error(`Encrypted sync upload failed (HTTP ${putResp.status})`)
      }
      const meta = (await putResp.json()) as { etag?: string; last_sync_at?: string }
      this.remoteEtag = putResp.headers.get('ETag') ?? meta.etag ?? this.remoteEtag
      this.lastSyncAt = meta.last_sync_at ?? utcNowIso8601()
      this.baseDoc = cloneDoc(this.currentDoc)

      return {
        ok: true,
        pushed: true,
        pulled,
        merged,
        conflict_item_ids: conflictItemIds,
        last_sync_at: this.lastSyncAt,
        document: cloneDoc(this.currentDoc),
      }
    }
    throw new Error('Sync conflict persisted after 3 retries')
  }

  async rotatePassword(newPassword: string): Promise<KeySlot[]> {
    if (!this.header || !this.dek || !this.currentDoc) throw new Error('Vault is locked')
    if (newPassword.length < 8) throw new Error('Master password must be at least 8 characters')
    await rotatePasswordSlot(this.header, this.dek, newPassword)
    await this.saveVault(this.currentDoc)
    return this.header.key_slots
  }

  async rotateRecoveryKey(): Promise<{ recovery_key: string; key_slots: KeySlot[] }> {
    if (!this.header || !this.dek || !this.currentDoc) throw new Error('Vault is locked')
    const recovery_key = await rotateRecoverySlot(this.header, this.dek)
    await this.saveVault(this.currentDoc)
    return { recovery_key, key_slots: this.header.key_slots }
  }

  async exportEncrypted(): Promise<{ bytes: Uint8Array; filename: string }> {
    const resp = await fetch('/api/v1/vault/blob', { credentials: 'same-origin' })
    if (!resp.ok) throw new Error('Failed to fetch encrypted vault for export')
    return { bytes: new Uint8Array(await resp.arrayBuffer()), filename: 'henyali-vault.v1.enc' }
  }

  async importEncrypted(bytes: Uint8Array): Promise<void> {
    parseEnvelope(bytes) // validate magic/version/header locally
    const resp = await fetch('/api/v1/vault/blob', {
      method: 'PUT',
      credentials: 'same-origin',
      headers: { 'Content-Type': 'application/octet-stream' },
      body: bytesToArrayBuffer(bytes),
    })
    if (!resp.ok) throw new Error('Failed to upload imported encrypted vault')
    await this.lockVault()
  }

  async lockVault(): Promise<void> {
    secureWipe(this.dek)
    this.dek = null
    this.header = null
    this.baseDoc = null
    this.currentDoc = null
    if (this.clipboardTimer !== null) {
      window.clearTimeout(this.clipboardTimer)
      this.clipboardTimer = null
    }
  }

  async copySecret(text: string, clearAfterSeconds: number): Promise<void> {
    await navigator.clipboard.writeText(text)
    this.lastCopiedHash = hexEncode(await sha256(utf8Encode(text)))
    if (this.clipboardTimer !== null) window.clearTimeout(this.clipboardTimer)
    if (clearAfterSeconds > 0) {
      this.clipboardTimer = window.setTimeout(async () => {
        try {
          const cur = await navigator.clipboard.readText()
          const curHash = hexEncode(await sha256(utf8Encode(cur)))
          if (curHash === this.lastCopiedHash) {
            await navigator.clipboard.writeText('')
          }
        } catch {
          // Browsers may restrict clipboard.readText() when tab unfocused
        }
        this.lastCopiedHash = ''
      }, clearAfterSeconds * 1000)
    }
  }
}
