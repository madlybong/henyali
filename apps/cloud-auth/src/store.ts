export interface UserRecord {
  id: string
  google_sub: string
  email: string
  name: string
  picture_url: string
  recovery_email: string | null
  recovery_kit_confirmed_at: string | null
  created_at: string
  updated_at: string
}

export interface OAuthGrantRecord {
  user_id: string
  encrypted_refresh_token: string
  iv: string
  key_version: number
  scope: string
  updated_at: string
}

export interface DeviceRecord {
  id: string
  user_id: string
  device_uuid: string
  device_name: string
  platform: string
  app_version: string
  last_ip_hash: string
  last_region: string
  created_at: string
  last_seen_at: string
  revoked_at: string | null
}

export interface DeviceSessionRecord {
  id: string
  device_id: string
  user_id: string
  token_hash: string
  expires_at: string
  revoked_at: string | null
  created_at: string
}

export interface DesktopAuthCodeRecord {
  code_hash: string
  user_id: string
  device_id: string
  code_challenge: string
  redirect_port: number
  expires_at: string
  consumed_at: string | null
}

export interface VaultMetadataRecord {
  user_id: string
  drive_file_id: string
  last_revision: number
  last_ciphertext_sha256: string
  last_byte_size: number
  has_prev_backup: boolean
  last_sync_at: string | null
  last_sync_device_id: string | null
}

export interface AuditEventRecord {
  id: number
  user_id: string
  device_id: string | null
  event_type: string
  ip_hash: string
  region: string
  details_json: Record<string, unknown>
  created_at: string
}

export interface SessionLookupResult {
  session: DeviceSessionRecord
  device: DeviceRecord
  user: UserRecord
}

export interface CloudStore {
  upsertGoogleUser(input: {
    google_sub: string
    email: string
    name: string
    picture_url: string
  }): Promise<UserRecord>
  getUserById(userId: string): Promise<UserRecord | null>
  setRecoveryKitConfirmed(userId: string): Promise<string>
  setRecoveryEmail(userId: string, email: string | null): Promise<void>
  deleteUserCascade(userId: string): Promise<void>

  upsertOAuthGrant(input: {
    user_id: string
    encrypted_refresh_token: string
    iv: string
    key_version: number
    scope: string
  }): Promise<void>
  getOAuthGrant(userId: string): Promise<OAuthGrantRecord | null>
  deleteOAuthGrant(userId: string): Promise<void>

  upsertDevice(input: {
    user_id: string
    device_uuid: string
    device_name: string
    platform: string
    app_version: string
    last_ip_hash: string
    last_region: string
  }): Promise<{ device: DeviceRecord; isNew: boolean }>
  listDevices(userId: string): Promise<DeviceRecord[]>
  touchDevice(deviceId: string, ipHash: string, region: string): Promise<void>
  revokeDevice(userId: string, deviceId: string): Promise<boolean>
  revokeAllDevices(userId: string, keepDeviceId?: string): Promise<number>

  createSession(input: {
    device_id: string
    user_id: string
    token_hash: string
    expires_at: string
  }): Promise<DeviceSessionRecord>
  findSessionByTokenHash(tokenHash: string): Promise<SessionLookupResult | null>
  revokeSession(sessionId: string): Promise<void>

  createDesktopAuthCode(input: DesktopAuthCodeRecord): Promise<void>
  consumeDesktopAuthCode(codeHash: string): Promise<DesktopAuthCodeRecord | null>

  getVaultMetadata(userId: string): Promise<VaultMetadataRecord | null>
  upsertVaultMetadata(input: {
    user_id: string
    drive_file_id: string
    revision: number
    ciphertext_sha256: string
    byte_size: number
    has_prev_backup: boolean
    device_id: string | null
  }): Promise<{ metadata: VaultMetadataRecord; rollbackWarning: boolean; expectedRevision: number }>

  addAuditEvent(input: {
    user_id: string
    device_id: string | null
    event_type: string
    ip_hash: string
    region: string
    details_json?: Record<string, unknown>
  }): Promise<void>
  listAuditEvents(userId: string, limit: number, beforeId?: number): Promise<AuditEventRecord[]>
}

export class InMemoryCloudStore implements CloudStore {
  private users = new Map<string, UserRecord>()
  private usersBySub = new Map<string, string>()
  private oauthGrants = new Map<string, OAuthGrantRecord>()
  private devices = new Map<string, DeviceRecord>()
  private sessions = new Map<string, DeviceSessionRecord>()
  private sessionsByHash = new Map<string, string>()
  private authCodes = new Map<string, DesktopAuthCodeRecord>()
  private vaultMeta = new Map<string, VaultMetadataRecord>()
  private audits: AuditEventRecord[] = []
  private nextAuditId = 1

  private nowIso(): string {
    return new Date().toISOString()
  }

  async upsertGoogleUser(input: {
    google_sub: string
    email: string
    name: string
    picture_url: string
  }): Promise<UserRecord> {
    const existingId = this.usersBySub.get(input.google_sub)
    const now = this.nowIso()
    if (existingId) {
      const u = this.users.get(existingId)!
      u.email = input.email
      u.name = input.name
      u.picture_url = input.picture_url
      u.updated_at = now
      return { ...u }
    }
    const user: UserRecord = {
      id: crypto.randomUUID(),
      google_sub: input.google_sub,
      email: input.email,
      name: input.name,
      picture_url: input.picture_url,
      recovery_email: null,
      recovery_kit_confirmed_at: null,
      created_at: now,
      updated_at: now,
    }
    this.users.set(user.id, user)
    this.usersBySub.set(user.google_sub, user.id)
    return { ...user }
  }

  async getUserById(userId: string): Promise<UserRecord | null> {
    const u = this.users.get(userId)
    return u ? { ...u } : null
  }

  async setRecoveryKitConfirmed(userId: string): Promise<string> {
    const now = this.nowIso()
    const u = this.users.get(userId)
    if (u) {
      u.recovery_kit_confirmed_at = now
      u.updated_at = now
    }
    return now
  }

  async setRecoveryEmail(userId: string, email: string | null): Promise<void> {
    const u = this.users.get(userId)
    if (u) {
      u.recovery_email = email
      u.updated_at = this.nowIso()
    }
  }

  async deleteUserCascade(userId: string): Promise<void> {
    const u = this.users.get(userId)
    if (u) this.usersBySub.delete(u.google_sub)
    this.users.delete(userId)
    this.oauthGrants.delete(userId)
    this.vaultMeta.delete(userId)
    for (const [id, d] of this.devices) {
      if (d.user_id === userId) this.devices.delete(id)
    }
    for (const [id, s] of this.sessions) {
      if (s.user_id === userId) {
        this.sessionsByHash.delete(s.token_hash)
        this.sessions.delete(id)
      }
    }
    for (const [hash, c] of this.authCodes) {
      if (c.user_id === userId) this.authCodes.delete(hash)
    }
    this.audits = this.audits.filter((a) => a.user_id !== userId)
  }

  async upsertOAuthGrant(input: {
    user_id: string
    encrypted_refresh_token: string
    iv: string
    key_version: number
    scope: string
  }): Promise<void> {
    this.oauthGrants.set(input.user_id, { ...input, updated_at: this.nowIso() })
  }

  async getOAuthGrant(userId: string): Promise<OAuthGrantRecord | null> {
    const g = this.oauthGrants.get(userId)
    return g ? { ...g } : null
  }

  async deleteOAuthGrant(userId: string): Promise<void> {
    this.oauthGrants.delete(userId)
  }

  async upsertDevice(input: {
    user_id: string
    device_uuid: string
    device_name: string
    platform: string
    app_version: string
    last_ip_hash: string
    last_region: string
  }): Promise<{ device: DeviceRecord; isNew: boolean }> {
    const now = this.nowIso()
    for (const d of this.devices.values()) {
      if (d.user_id === input.user_id && d.device_uuid === input.device_uuid) {
        d.device_name = input.device_name
        d.platform = input.platform
        d.app_version = input.app_version
        d.last_ip_hash = input.last_ip_hash
        d.last_region = input.last_region
        d.last_seen_at = now
        d.revoked_at = null // Re-authenticating the device re-activates it intentionally
        return { device: { ...d }, isNew: false }
      }
    }
    const device: DeviceRecord = {
      id: crypto.randomUUID(),
      user_id: input.user_id,
      device_uuid: input.device_uuid,
      device_name: input.device_name,
      platform: input.platform,
      app_version: input.app_version,
      last_ip_hash: input.last_ip_hash,
      last_region: input.last_region,
      created_at: now,
      last_seen_at: now,
      revoked_at: null,
    }
    this.devices.set(device.id, device)
    return { device: { ...device }, isNew: true }
  }

  async listDevices(userId: string): Promise<DeviceRecord[]> {
    return [...this.devices.values()]
      .filter((d) => d.user_id === userId)
      .sort((a, b) => b.last_seen_at.localeCompare(a.last_seen_at))
      .map((d) => ({ ...d }))
  }

  async touchDevice(deviceId: string, ipHash: string, region: string): Promise<void> {
    const d = this.devices.get(deviceId)
    if (d) {
      d.last_seen_at = this.nowIso()
      if (ipHash) d.last_ip_hash = ipHash
      if (region) d.last_region = region
    }
  }

  async revokeDevice(userId: string, deviceId: string): Promise<boolean> {
    const d = this.devices.get(deviceId)
    if (!d || d.user_id !== userId) return false
    const now = this.nowIso()
    d.revoked_at = now
    for (const s of this.sessions.values()) {
      if (s.device_id === deviceId && !s.revoked_at) {
        s.revoked_at = now
      }
    }
    return true
  }

  async revokeAllDevices(userId: string, keepDeviceId?: string): Promise<number> {
    const now = this.nowIso()
    let count = 0
    for (const d of this.devices.values()) {
      if (d.user_id === userId && d.id !== keepDeviceId && !d.revoked_at) {
        d.revoked_at = now
        count++
      }
    }
    for (const s of this.sessions.values()) {
      if (s.user_id === userId && s.device_id !== keepDeviceId && !s.revoked_at) {
        s.revoked_at = now
      }
    }
    return count
  }

  async createSession(input: {
    device_id: string
    user_id: string
    token_hash: string
    expires_at: string
  }): Promise<DeviceSessionRecord> {
    const rec: DeviceSessionRecord = {
      id: crypto.randomUUID(),
      device_id: input.device_id,
      user_id: input.user_id,
      token_hash: input.token_hash,
      expires_at: input.expires_at,
      revoked_at: null,
      created_at: this.nowIso(),
    }
    this.sessions.set(rec.id, rec)
    this.sessionsByHash.set(rec.token_hash, rec.id)
    return { ...rec }
  }

  async findSessionByTokenHash(tokenHash: string): Promise<SessionLookupResult | null> {
    const id = this.sessionsByHash.get(tokenHash)
    if (!id) return null
    const session = this.sessions.get(id)
    if (!session) return null
    const device = this.devices.get(session.device_id)
    const user = this.users.get(session.user_id)
    if (!device || !user) return null
    return { session: { ...session }, device: { ...device }, user: { ...user } }
  }

  async revokeSession(sessionId: string): Promise<void> {
    const s = this.sessions.get(sessionId)
    if (s) s.revoked_at = this.nowIso()
  }

  async createDesktopAuthCode(input: DesktopAuthCodeRecord): Promise<void> {
    this.authCodes.set(input.code_hash, { ...input })
  }

  async consumeDesktopAuthCode(codeHash: string): Promise<DesktopAuthCodeRecord | null> {
    const rec = this.authCodes.get(codeHash)
    if (!rec) return null
    if (rec.consumed_at) return null
    if (Date.parse(rec.expires_at) < Date.now()) return null
    rec.consumed_at = this.nowIso()
    return { ...rec }
  }

  async getVaultMetadata(userId: string): Promise<VaultMetadataRecord | null> {
    const m = this.vaultMeta.get(userId)
    return m ? { ...m } : null
  }

  async upsertVaultMetadata(input: {
    user_id: string
    drive_file_id: string
    revision: number
    ciphertext_sha256: string
    byte_size: number
    has_prev_backup: boolean
    device_id: string | null
  }): Promise<{ metadata: VaultMetadataRecord; rollbackWarning: boolean; expectedRevision: number }> {
    const existing = this.vaultMeta.get(input.user_id)
    const rollbackWarning = Boolean(existing && input.revision < existing.last_revision)
    const expectedRevision = existing ? existing.last_revision : input.revision
    const now = this.nowIso()

    const next: VaultMetadataRecord = rollbackWarning && existing
      ? { ...existing }
      : {
          user_id: input.user_id,
          drive_file_id: input.drive_file_id,
          last_revision: input.revision,
          last_ciphertext_sha256: input.ciphertext_sha256,
          last_byte_size: input.byte_size,
          has_prev_backup: input.has_prev_backup,
          last_sync_at: now,
          last_sync_device_id: input.device_id,
        }
    this.vaultMeta.set(input.user_id, next)
    return { metadata: { ...next }, rollbackWarning, expectedRevision }
  }

  async addAuditEvent(input: {
    user_id: string
    device_id: string | null
    event_type: string
    ip_hash: string
    region: string
    details_json?: Record<string, unknown>
  }): Promise<void> {
    this.audits.push({
      id: this.nextAuditId++,
      user_id: input.user_id,
      device_id: input.device_id,
      event_type: input.event_type,
      ip_hash: input.ip_hash,
      region: input.region,
      details_json: input.details_json ?? {},
      created_at: this.nowIso(),
    })
  }

  async listAuditEvents(userId: string, limit: number, beforeId?: number): Promise<AuditEventRecord[]> {
    const clamped = Math.max(1, Math.min(limit, 100))
    return this.audits
      .filter((a) => a.user_id === userId && (beforeId === undefined || a.id < beforeId))
      .sort((a, b) => b.id - a.id)
      .slice(0, clamped)
      .map((a) => ({ ...a }))
  }
}
