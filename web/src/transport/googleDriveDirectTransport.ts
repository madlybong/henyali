import { utcNowIso8601 } from '@/crypto/primitives'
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
import { createEmptyDocument, type VaultDocument } from '@/model/vaultDocument'
import type {
  AppInfo,
  AuthStatus,
  ConfigureOAuthInput,
  ConfigureOAuthResult,
  CreateVaultResult,
  GoogleLoginStartResult,
  ITransport,
  SaveVaultTelemetry,
  SyncResult,
  UnlockVaultResult,
  VaultMeta,
} from './types'

const DRIVE_API = 'https://www.googleapis.com/drive/v3/files'
const DRIVE_UPLOAD_API = 'https://www.googleapis.com/upload/drive/v3/files'
const VAULT_FILENAME = 'vault.v1.enc'
const PREV_FILENAME = 'vault.v1.prev.enc'

interface DriveFileEntry {
  id: string
  name: string
  size?: string
  modifiedTime?: string
  version?: string
  headRevisionId?: string
}

async function sha256HexBytes(bytes: Uint8Array): Promise<string> {
  const copy = new Uint8Array(bytes.byteLength)
  copy.set(bytes)
  const digest = await crypto.subtle.digest('SHA-256', copy.buffer)
  return Array.from(new Uint8Array(digest))
    .map((b) => b.toString(16).padStart(2, '0'))
    .join('')
}

function toArrayBuffer(bytes: Uint8Array): ArrayBuffer {
  const copy = new Uint8Array(bytes.byteLength)
  copy.set(bytes)
  return copy.buffer
}

/**
 * Zero-Knowledge Browser Transport for the hosted `/vault` Emergency Web Vault.
 *
 * Security invariants:
 * - Authenticates via the hosted Deno Deploy broker (`credentials: 'include'`) to mint
 *   short-lived (1-hour) Google Drive access tokens ONLY.
 * - Reads & writes `vault.v1.enc` DIRECTLY against `googleapis.com/drive/v3` via native CORS
 *   (`Authorization: Bearer <token>`, never `?key=`).
 * - Zero vault bytes, passphrases, DEKs, or plaintext secrets ever touch the broker server.
 */
export class GoogleDriveDirectTransport implements ITransport {
  readonly mode = 'web' as const
  private readonly fetchImpl: typeof fetch
  private readonly baseUrl: string

  private cachedAccessToken = ''
  private cachedTokenExpUnix = 0

  private remoteFileId = ''
  private remoteEtag = ''
  private remoteSizeBytes = 0
  private remoteUpdatedAt = ''
  private remoteSha256 = ''
  private hasPrevBackup = false
  private lastSyncAt = ''
  private localBlob: Uint8Array | null = null
  private localSha256 = ''
  private localRevision = 0
  private localUpdatedAt = ''

  private header: VaultHeader | null = null
  private dek: Uint8Array | null = null
  private baseDoc: VaultDocument | null = null
  private currentDoc: VaultDocument | null = null
  private clipboardTimer: ReturnType<typeof setTimeout> | null = null

  constructor(baseUrl = '', fetchImpl: typeof fetch = (...args) => globalThis.fetch(...args)) {
    this.baseUrl = baseUrl.replace(/\/+$/, '')
    this.fetchImpl = fetchImpl
  }

  private async ensureDriveToken(): Promise<string> {
    const nowUnix = Math.floor(Date.now() / 1000)
    if (this.cachedAccessToken && nowUnix + 60 < this.cachedTokenExpUnix) {
      return this.cachedAccessToken
    }
    const res = await this.fetchImpl(`${this.baseUrl}/api/v1/auth/drive-token`, {
      method: 'POST',
      credentials: 'include',
      headers: { 'Content-Type': 'application/json' },
      body: '{}',
    })
    if (!res.ok) {
      let errCode = ''
      let errMsg = `Google Drive token request failed (${res.status})`
      try {
        const json = (await res.json()) as { error?: string; message?: string }
        errCode = json.error ?? ''
        errMsg = json.message ?? errMsg
      } catch {
        // Keep fallback
      }
      throw new Error(errCode ? `${errCode}: ${errMsg}` : errMsg)
    }
    const data = (await res.json()) as { access_token: string; expires_at_unix?: number }
    this.cachedAccessToken = data.access_token
    this.cachedTokenExpUnix = data.expires_at_unix ?? nowUnix + 3600
    return this.cachedAccessToken
  }

  private async findFile(accessToken: string, filename: string): Promise<DriveFileEntry | null> {
    const q = encodeURIComponent(`name = '${filename}' and trashed = false`)
    const fields = encodeURIComponent('files(id,name,size,modifiedTime,version,headRevisionId)')
    const res = await this.fetchImpl(`${DRIVE_API}?spaces=appDataFolder&q=${q}&fields=${fields}&pageSize=5`, {
      headers: { Authorization: `Bearer ${accessToken}` },
    })
    if (!res.ok) {
      throw new Error(`Google Drive list failed (HTTP ${res.status})`)
    }
    const data = (await res.json()) as { files?: DriveFileEntry[] }
    return data.files?.[0] ?? null
  }

  private async downloadFile(accessToken: string, fileId: string): Promise<{ bytes: Uint8Array; etag: string }> {
    const res = await this.fetchImpl(`${DRIVE_API}/${encodeURIComponent(fileId)}?alt=media`, {
      headers: { Authorization: `Bearer ${accessToken}` },
    })
    if (!res.ok) {
      throw new Error(`Google Drive download failed (HTTP ${res.status})`)
    }
    const bytes = new Uint8Array(await res.arrayBuffer())
    return { bytes, etag: res.headers.get('etag') ?? '' }
  }

  private async uploadMultipart(
    accessToken: string,
    filename: string,
    bytes: Uint8Array,
    existingFileId?: string,
    ifMatchEtag?: string,
  ): Promise<{ file: DriveFileEntry; etag: string; preconditionFailed: boolean }> {
    const metadata: Record<string, unknown> = existingFileId
      ? { name: filename }
      : { name: filename, parents: ['appDataFolder'] }

    const form = new FormData()
    form.append('metadata', new Blob([JSON.stringify(metadata)], { type: 'application/json' }))
    form.append('file', new Blob([toArrayBuffer(bytes)], { type: 'application/octet-stream' }), filename)

    const url = existingFileId
      ? `${DRIVE_UPLOAD_API}/${encodeURIComponent(existingFileId)}?uploadType=multipart&fields=id,name,size,modifiedTime,version,headRevisionId`
      : `${DRIVE_UPLOAD_API}?uploadType=multipart&fields=id,name,size,modifiedTime,version,headRevisionId`

    const headers: Record<string, string> = { Authorization: `Bearer ${accessToken}` }
    if (existingFileId && ifMatchEtag) {
      headers['If-Match'] = ifMatchEtag
    }

    const res = await this.fetchImpl(url, {
      method: existingFileId ? 'PATCH' : 'POST',
      headers,
      body: form,
    })
    if (res.status === 412) {
      return { file: { id: existingFileId ?? '', name: filename }, etag: '', preconditionFailed: true }
    }
    if (!res.ok) {
      throw new Error(`Google Drive upload failed (HTTP ${res.status})`)
    }
    const file = (await res.json()) as DriveFileEntry
    return { file, etag: res.headers.get('etag') ?? '', preconditionFailed: false }
  }

  private async postHeartbeat(revision: number, sha256: string, byteSize: number): Promise<boolean> {
    try {
      const res = await this.fetchImpl(`${this.baseUrl}/api/v1/account/sync-heartbeat`, {
        method: 'POST',
        credentials: 'include',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({
          drive_file_id: this.remoteFileId,
          revision,
          ciphertext_sha256: sha256,
          byte_size: byteSize,
          has_prev_backup: this.hasPrevBackup,
        }),
      })
      if (res.ok) {
        const json = (await res.json()) as { rollback_warning?: boolean }
        return Boolean(json.rollback_warning)
      }
    } catch {
      // Heartbeat failure should never block a completed Drive backup
    }
    return false
  }

  async getAppInfo(): Promise<AppInfo> {
    const auth = await this.getAuthStatus()
    return {
      mode: 'web',
      version: '0.2.0',
      vault_exists: Boolean(this.localBlob || this.remoteFileId),
      unlocked: Boolean(this.dek && this.currentDoc),
      oauth_configured: auth.oauth_configured,
      auth_mode: 'broker',
      broker_url: typeof window !== 'undefined' ? window.location.origin : this.baseUrl,
    }
  }

  async setNativeTheme(_dark: boolean): Promise<void> {}

  async openExternalUrl(url: string): Promise<void> {
    if (typeof window !== 'undefined') {
      window.open(url, '_blank', 'noopener,noreferrer')
    }
  }

  async getAuthStatus(): Promise<AuthStatus> {
    const res = await this.fetchImpl(`${this.baseUrl}/api/v1/auth/me`, { credentials: 'include' })
    if (!res.ok) {
      return { authenticated: false, single_user: true, oauth_configured: true, auth_mode: 'broker' }
    }
    const data = (await res.json()) as AuthStatus & {
      vault_health?: {
        drive_file_id?: string
        last_revision?: number
        last_ciphertext_sha256?: string
        last_byte_size?: number
        has_prev_backup?: boolean
        last_sync_at?: string | null
      } | null
    }
    if (data.vault_health) {
      this.remoteFileId = this.remoteFileId || data.vault_health.drive_file_id || ''
      this.hasPrevBackup = this.hasPrevBackup || Boolean(data.vault_health.has_prev_backup)
      this.lastSyncAt = this.lastSyncAt || data.vault_health.last_sync_at || ''
    }
    return { ...data, auth_mode: 'broker' }
  }

  async configureGoogleOAuth(_input: ConfigureOAuthInput): Promise<ConfigureOAuthResult> {
    return { ok: true, oauth_configured: true }
  }

  async startGoogleLogin(): Promise<GoogleLoginStartResult> {
    if (typeof window !== 'undefined') {
      window.location.assign(`${this.baseUrl}/auth/google/start?next=/vault`)
    }
    return { started: true }
  }

  async cancelGoogleLogin(): Promise<void> {}

  async logout(): Promise<void> {
    await this.fetchImpl(`${this.baseUrl}/api/v1/auth/logout`, {
      method: 'POST',
      credentials: 'include',
    })
    this.cachedAccessToken = ''
    this.cachedTokenExpUnix = 0
    await this.lockVault()
  }

  async getVaultMeta(): Promise<VaultMeta> {
    if (!this.localBlob) {
      try {
        const token = await this.ensureDriveToken()
        const entry = await this.findFile(token, VAULT_FILENAME)
        if (entry) {
          this.remoteFileId = entry.id
          this.remoteSizeBytes = Number(entry.size ?? 0)
          this.remoteUpdatedAt = entry.modifiedTime ?? ''
          const prev = await this.findFile(token, PREV_FILENAME)
          this.hasPrevBackup = Boolean(prev)
        }
      } catch {
        // Offline or not yet signed in
      }
    }
    return {
      exists: Boolean(this.localBlob || this.remoteFileId),
      local_exists: Boolean(this.localBlob),
      local_revision: this.localRevision,
      local_sha256: this.localSha256,
      local_size_bytes: this.localBlob?.byteLength ?? 0,
      local_updated_at: this.localUpdatedAt,
      remote_exists: Boolean(this.remoteFileId),
      remote_file_id: this.remoteFileId,
      remote_revision: this.baseDoc?.revision ?? this.localRevision,
      remote_sha256: this.remoteSha256,
      remote_size_bytes: this.remoteSizeBytes,
      remote_updated_at: this.remoteUpdatedAt,
      has_prev_backup: this.hasPrevBackup,
      etag: this.remoteEtag,
      last_sync_at: this.lastSyncAt,
      key_slots: this.header?.key_slots ?? [],
    }
  }

  async pullFromCloud(): Promise<{ exists: boolean; size?: number }> {
    const token = await this.ensureDriveToken()
    const entry = await this.findFile(token, VAULT_FILENAME)
    if (!entry) return { exists: false }
    const dl = await this.downloadFile(token, entry.id)
    this.localBlob = dl.bytes
    this.localSha256 = await sha256HexBytes(dl.bytes)
    this.remoteFileId = entry.id
    this.remoteEtag = dl.etag
    this.remoteSizeBytes = dl.bytes.byteLength
    this.remoteUpdatedAt = entry.modifiedTime ?? utcNowIso8601()
    this.remoteSha256 = this.localSha256
    this.lastSyncAt = utcNowIso8601()
    return { exists: true, size: dl.bytes.byteLength }
  }

  async createVault(password: string): Promise<CreateVaultResult> {
    if (password.length < 8) {
      throw new Error('Passphrase must be at least 8 characters')
    }
    const created = await createNewVaultKeys(password)
    const doc = createEmptyDocument(created.unlocked.header.vault_id, 'web-browser')
    const blob = await sealEnvelope(created.unlocked.header, created.unlocked.dek, JSON.stringify(doc))
    const sha = await sha256HexBytes(blob)

    this.header = created.unlocked.header
    this.dek = created.unlocked.dek
    this.currentDoc = doc
    this.baseDoc = doc
    this.localBlob = blob
    this.localSha256 = sha
    this.localRevision = doc.revision
    this.localUpdatedAt = doc.updated_at

    const token = await this.ensureDriveToken()
    const up = await this.uploadMultipart(token, VAULT_FILENAME, blob)
    this.remoteFileId = up.file.id
    this.remoteEtag = up.etag
    this.remoteSizeBytes = blob.byteLength
    this.remoteUpdatedAt = up.file.modifiedTime ?? utcNowIso8601()
    this.remoteSha256 = sha
    this.lastSyncAt = utcNowIso8601()
    await this.postHeartbeat(doc.revision, sha, blob.byteLength)

    return {
      document: doc,
      recovery_key: created.formattedRecoveryKey,
      key_slots: created.unlocked.header.key_slots,
      meta: await this.getVaultMeta(),
    }
  }

  async unlockVault(secret: string, mode: 'password' | 'recovery_key'): Promise<UnlockVaultResult> {
    if (!this.localBlob) {
      const pulled = await this.pullFromCloud()
      if (!pulled.exists || !this.localBlob) {
        throw new Error('No encrypted vault found in your Google Drive yet.')
      }
    }
    const res =
      mode === 'recovery_key'
        ? await unlockWithRecoveryKey(this.localBlob, secret)
        : await unlockWithPassword(this.localBlob, secret)
    if (!res) {
      throw new Error(
        mode === 'recovery_key'
          ? 'That Recovery Card key did not match this vault.'
          : 'Incorrect Vault Passphrase. Please try again.',
      )
    }
    const doc = JSON.parse(res.plaintextJson) as VaultDocument
    this.header = res.unlocked.header
    this.dek = res.unlocked.dek
    this.currentDoc = doc
    this.baseDoc = structuredClone(doc)
    this.localRevision = doc.revision
    this.localUpdatedAt = doc.updated_at
    return {
      document: doc,
      key_slots: res.unlocked.header.key_slots,
      meta: await this.getVaultMeta(),
    }
  }

  async saveVault(document: VaultDocument): Promise<VaultDocument> {
    const res = await this.saveVaultWithMeta(document)
    return res.document
  }

  async saveVaultWithMeta(document: VaultDocument): Promise<SaveVaultTelemetry> {
    if (!this.header || !this.dek || !this.currentDoc) {
      throw new Error('Vault is locked')
    }
    const next: VaultDocument = {
      ...structuredClone(document),
      vault_id: this.header.vault_id,
      revision: this.currentDoc.revision + 1,
      updated_at: utcNowIso8601(),
      last_device_id: 'web-browser',
    }
    this.header.revision = next.revision
    const blob = await sealEnvelope(this.header, this.dek, JSON.stringify(next))
    const sha = await sha256HexBytes(blob)

    this.localBlob = blob
    this.localSha256 = sha
    this.localRevision = next.revision
    this.localUpdatedAt = next.updated_at
    this.currentDoc = next

    return {
      document: next,
      local_sha256: sha,
      local_size_bytes: blob.byteLength,
      local_revision: next.revision,
      local_updated_at: next.updated_at,
    }
  }

  async syncVault(): Promise<SyncResult> {
    if (!this.header || !this.dek || !this.currentDoc || !this.localBlob) {
      throw new Error('Vault is locked')
    }
    const token = await this.ensureDriveToken()
    let workingDoc = structuredClone(this.currentDoc)
    let pushed = false
    let pulled = false
    let merged = false
    let conflictIds: string[] = []

    if (!this.remoteFileId) {
      const existing = await this.findFile(token, VAULT_FILENAME)
      if (existing) {
        this.remoteFileId = existing.id
      }
    }

    for (let attempt = 0; attempt < 3; attempt++) {
      if (!this.remoteFileId) {
        const up = await this.uploadMultipart(token, VAULT_FILENAME, this.localBlob)
        this.remoteFileId = up.file.id
        this.remoteEtag = up.etag
        this.remoteUpdatedAt = up.file.modifiedTime ?? utcNowIso8601()
        pushed = true
        break
      }

      const up = await this.uploadMultipart(
        token,
        VAULT_FILENAME,
        this.localBlob,
        this.remoteFileId,
        this.remoteEtag || undefined,
      )
      if (!up.preconditionFailed) {
        this.remoteEtag = up.etag
        this.remoteUpdatedAt = up.file.modifiedTime ?? utcNowIso8601()
        pushed = true
        break
      }

      // 412 conflict: pull remote, decrypt in memory, run deterministic 3-way merge, retry!
      pulled = true
      const dl = await this.downloadFile(token, this.remoteFileId)
      const remoteUnlocked = await decryptEnvelopeWithDek(dl.bytes, this.dek)
      if (!remoteUnlocked) {
        throw new Error('Could not decrypt remote Google Drive vault with current key.')
      }
      const remoteDoc = JSON.parse(remoteUnlocked.plaintextJson) as VaultDocument
      const mergeRes = threeWayMerge(this.baseDoc, workingDoc, remoteDoc)
      workingDoc = mergeRes.merged
      workingDoc.revision = Math.max(workingDoc.revision, remoteDoc.revision) + 1
      workingDoc.updated_at = utcNowIso8601()
      merged = true
      conflictIds = mergeRes.conflictItemIds

      this.header = { ...remoteUnlocked.header, revision: workingDoc.revision }
      this.localBlob = await sealEnvelope(this.header, this.dek, JSON.stringify(workingDoc))
      this.localSha256 = await sha256HexBytes(this.localBlob)
      this.remoteEtag = dl.etag
      this.baseDoc = remoteDoc
      this.currentDoc = workingDoc

      // Best-effort rotate previous encrypted copy
      try {
        const prevEntry = await this.findFile(token, PREV_FILENAME)
        await this.uploadMultipart(token, PREV_FILENAME, dl.bytes, prevEntry?.id)
        this.hasPrevBackup = true
      } catch {
        // Non-fatal
      }
    }

    const finalSha = await sha256HexBytes(this.localBlob)
    this.localSha256 = finalSha
    this.remoteSha256 = finalSha
    this.remoteSizeBytes = this.localBlob.byteLength
    this.localRevision = workingDoc.revision
    this.lastSyncAt = utcNowIso8601()
    this.baseDoc = structuredClone(workingDoc)
    this.currentDoc = workingDoc

    const rollbackWarning = await this.postHeartbeat(
      workingDoc.revision,
      finalSha,
      this.localBlob.byteLength,
    )

    return {
      ok: true,
      pushed,
      pulled,
      merged,
      rollback_warning: rollbackWarning,
      conflict_item_ids: conflictIds,
      last_sync_at: this.lastSyncAt,
      document: workingDoc,
      meta: await this.getVaultMeta(),
    }
  }

  async rotatePassword(newPassword: string): Promise<KeySlot[]> {
    if (!this.header || !this.dek || !this.currentDoc) throw new Error('Vault is locked')
    await rotatePasswordSlot(this.header, this.dek, newPassword)
    this.currentDoc.revision += 1
    this.header.revision = this.currentDoc.revision
    this.localBlob = await sealEnvelope(this.header, this.dek, JSON.stringify(this.currentDoc))
    await this.syncVault()
    return this.header.key_slots
  }

  async rotateRecoveryKey(): Promise<{ recovery_key: string; key_slots: KeySlot[] }> {
    if (!this.header || !this.dek || !this.currentDoc) throw new Error('Vault is locked')
    const formattedRecoveryKey = await rotateRecoverySlot(this.header, this.dek)
    this.currentDoc.revision += 1
    this.header.revision = this.currentDoc.revision
    this.localBlob = await sealEnvelope(this.header, this.dek, JSON.stringify(this.currentDoc))
    await this.syncVault()
    return { recovery_key: formattedRecoveryKey, key_slots: this.header.key_slots }
  }

  async exportEncrypted(): Promise<{ bytes: Uint8Array; filename: string }> {
    if (!this.localBlob) throw new Error('No vault loaded')
    return { bytes: new Uint8Array(this.localBlob), filename: 'henyali-vault.v1.enc' }
  }

  async importEncrypted(bytes: Uint8Array): Promise<void> {
    parseEnvelope(bytes)
    this.localBlob = new Uint8Array(bytes)
    this.localSha256 = await sha256HexBytes(this.localBlob)
    await this.lockVault()
  }

  async lockVault(): Promise<void> {
    if (this.dek) this.dek.fill(0)
    this.dek = null
    this.header = null
    this.baseDoc = null
    this.currentDoc = null
    if (this.clipboardTimer !== null) {
      globalThis.clearTimeout(this.clipboardTimer)
      this.clipboardTimer = null
    }
  }

  async copySecret(text: string, clearAfterSeconds: number): Promise<void> {
    await navigator.clipboard.writeText(text)
    if (this.clipboardTimer !== null) globalThis.clearTimeout(this.clipboardTimer)
    this.clipboardTimer = globalThis.setTimeout(async () => {
      try {
        const cur = await navigator.clipboard.readText()
        if (cur === text) await navigator.clipboard.writeText('')
      } catch {
        // Browser may deny clipboard read without focus
      }
    }, clearAfterSeconds * 1000)
  }

  async confirmRecoveryKit(): Promise<boolean> {
    try {
      const res = await this.fetchImpl(`${this.baseUrl}/api/v1/account/recovery-kit-confirm`, {
        method: 'POST',
        credentials: 'include',
        headers: { 'Content-Type': 'application/json' },
        body: '{}',
      })
      return res.ok
    } catch {
      return false
    }
  }
}
