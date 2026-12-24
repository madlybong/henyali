import { neon } from '@neondatabase/serverless'
import type {
  AuditEventRecord,
  CloudStore,
  DesktopAuthCodeRecord,
  DeviceRecord,
  DeviceSessionRecord,
  OAuthGrantRecord,
  SessionLookupResult,
  UserRecord,
  VaultMetadataRecord,
} from './store.ts'

function asIso(v: unknown): string {
  if (v instanceof Date) return v.toISOString()
  return typeof v === 'string' ? v : ''
}

function asIsoOrNull(v: unknown): string | null {
  if (v === null || v === undefined) return null
  return asIso(v)
}

function mapUser(r: Record<string, unknown>): UserRecord {
  return {
    id: String(r['id']),
    google_sub: String(r['google_sub']),
    email: String(r['email']),
    name: String(r['name'] ?? ''),
    picture_url: String(r['picture_url'] ?? ''),
    recovery_email: r['recovery_email'] ? String(r['recovery_email']) : null,
    recovery_kit_confirmed_at: asIsoOrNull(r['recovery_kit_confirmed_at']),
    created_at: asIso(r['created_at']),
    updated_at: asIso(r['updated_at']),
  }
}

function mapDevice(r: Record<string, unknown>): DeviceRecord {
  return {
    id: String(r['id']),
    user_id: String(r['user_id']),
    device_uuid: String(r['device_uuid']),
    device_name: String(r['device_name']),
    platform: String(r['platform']),
    app_version: String(r['app_version'] ?? ''),
    last_ip_hash: String(r['last_ip_hash'] ?? ''),
    last_region: String(r['last_region'] ?? ''),
    created_at: asIso(r['created_at']),
    last_seen_at: asIso(r['last_seen_at']),
    revoked_at: asIsoOrNull(r['revoked_at']),
  }
}

function mapSession(r: Record<string, unknown>): DeviceSessionRecord {
  return {
    id: String(r['id']),
    device_id: String(r['device_id']),
    user_id: String(r['user_id']),
    token_hash: String(r['token_hash']),
    expires_at: asIso(r['expires_at']),
    revoked_at: asIsoOrNull(r['revoked_at']),
    created_at: asIso(r['created_at']),
  }
}

function mapVaultMeta(r: Record<string, unknown>): VaultMetadataRecord {
  return {
    user_id: String(r['user_id']),
    drive_file_id: String(r['drive_file_id'] ?? ''),
    last_revision: Number(r['last_revision'] ?? 0),
    last_ciphertext_sha256: String(r['last_ciphertext_sha256'] ?? ''),
    last_byte_size: Number(r['last_byte_size'] ?? 0),
    has_prev_backup: Boolean(r['has_prev_backup']),
    last_sync_at: asIsoOrNull(r['last_sync_at']),
    last_sync_device_id: r['last_sync_device_id'] ? String(r['last_sync_device_id']) : null,
  }
}

export class NeonPostgresStore implements CloudStore {
  private readonly sql

  constructor(databaseUrl: string) {
    this.sql = neon(databaseUrl)
  }

  async upsertGoogleUser(input: {
    google_sub: string
    email: string
    name: string
    picture_url: string
  }): Promise<UserRecord> {
    const id = crypto.randomUUID()
    const rows = await this.sql`
      INSERT INTO users (id, google_sub, email, name, picture_url)
      VALUES (${id}, ${input.google_sub}, ${input.email}, ${input.name}, ${input.picture_url})
      ON CONFLICT (google_sub) DO UPDATE SET
        email = EXCLUDED.email,
        name = EXCLUDED.name,
        picture_url = EXCLUDED.picture_url,
        updated_at = NOW()
      RETURNING *
    ` as Record<string, unknown>[]
    return mapUser(rows[0]!)
  }

  async getUserById(userId: string): Promise<UserRecord | null> {
    const rows = await this.sql`SELECT * FROM users WHERE id = ${userId} LIMIT 1` as Record<string, unknown>[]
    return rows[0] ? mapUser(rows[0]) : null
  }

  async setRecoveryKitConfirmed(userId: string): Promise<string> {
    const rows = await this.sql`
      UPDATE users SET recovery_kit_confirmed_at = NOW(), updated_at = NOW()
      WHERE id = ${userId}
      RETURNING recovery_kit_confirmed_at
    ` as Record<string, unknown>[]
    return rows[0] ? asIso(rows[0]['recovery_kit_confirmed_at']) : new Date().toISOString()
  }

  async setRecoveryEmail(userId: string, email: string | null): Promise<void> {
    await this.sql`
      UPDATE users SET recovery_email = ${email}, updated_at = NOW()
      WHERE id = ${userId}
    `
  }

  async deleteUserCascade(userId: string): Promise<void> {
    await this.sql`DELETE FROM users WHERE id = ${userId}`
  }

  async upsertOAuthGrant(input: {
    user_id: string
    encrypted_refresh_token: string
    iv: string
    key_version: number
    scope: string
  }): Promise<void> {
    await this.sql`
      INSERT INTO oauth_grants (user_id, encrypted_refresh_token, iv, key_version, scope, updated_at)
      VALUES (${input.user_id}, ${input.encrypted_refresh_token}, ${input.iv}, ${input.key_version}, ${input.scope}, NOW())
      ON CONFLICT (user_id) DO UPDATE SET
        encrypted_refresh_token = EXCLUDED.encrypted_refresh_token,
        iv = EXCLUDED.iv,
        key_version = EXCLUDED.key_version,
        scope = EXCLUDED.scope,
        updated_at = NOW()
    `
  }

  async getOAuthGrant(userId: string): Promise<OAuthGrantRecord | null> {
    const rows = await this.sql`SELECT * FROM oauth_grants WHERE user_id = ${userId} LIMIT 1` as Record<string, unknown>[]
    const r = rows[0]
    if (!r) return null
    return {
      user_id: String(r['user_id']),
      encrypted_refresh_token: String(r['encrypted_refresh_token']),
      iv: String(r['iv']),
      key_version: Number(r['key_version'] ?? 1),
      scope: String(r['scope'] ?? ''),
      updated_at: asIso(r['updated_at']),
    }
  }

  async deleteOAuthGrant(userId: string): Promise<void> {
    await this.sql`DELETE FROM oauth_grants WHERE user_id = ${userId}`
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
    const existing = await this.sql`
      SELECT id FROM devices WHERE user_id = ${input.user_id} AND device_uuid = ${input.device_uuid} LIMIT 1
    ` as Record<string, unknown>[]
    const isNew = existing.length === 0
    const id = crypto.randomUUID()
    const rows = await this.sql`
      INSERT INTO devices (id, user_id, device_uuid, device_name, platform, app_version, last_ip_hash, last_region)
      VALUES (${id}, ${input.user_id}, ${input.device_uuid}, ${input.device_name}, ${input.platform}, ${input.app_version}, ${input.last_ip_hash}, ${input.last_region})
      ON CONFLICT (user_id, device_uuid) DO UPDATE SET
        device_name = EXCLUDED.device_name,
        platform = EXCLUDED.platform,
        app_version = EXCLUDED.app_version,
        last_ip_hash = EXCLUDED.last_ip_hash,
        last_region = EXCLUDED.last_region,
        last_seen_at = NOW(),
        revoked_at = NULL
      RETURNING *
    ` as Record<string, unknown>[]
    return { device: mapDevice(rows[0]!), isNew }
  }

  async listDevices(userId: string): Promise<DeviceRecord[]> {
    const rows = await this.sql`
      SELECT * FROM devices WHERE user_id = ${userId} ORDER BY last_seen_at DESC
    ` as Record<string, unknown>[]
    return rows.map(mapDevice)
  }

  async touchDevice(deviceId: string, ipHash: string, region: string): Promise<void> {
    await this.sql`
      UPDATE devices
      SET last_seen_at = NOW(),
          last_ip_hash = COALESCE(NULLIF(${ipHash}, ''), last_ip_hash),
          last_region = COALESCE(NULLIF(${region}, ''), last_region)
      WHERE id = ${deviceId}
    `
  }

  async revokeDevice(userId: string, deviceId: string): Promise<boolean> {
    const updated = await this.sql`
      UPDATE devices SET revoked_at = NOW() WHERE id = ${deviceId} AND user_id = ${userId} RETURNING id
    ` as Record<string, unknown>[]
    if (updated.length === 0) return false
    await this.sql`
      UPDATE device_sessions SET revoked_at = NOW() WHERE device_id = ${deviceId} AND revoked_at IS NULL
    `
    return true
  }

  async revokeAllDevices(userId: string, keepDeviceId?: string): Promise<number> {
    if (keepDeviceId) {
      const updated = await this.sql`
        UPDATE devices SET revoked_at = NOW()
        WHERE user_id = ${userId} AND id <> ${keepDeviceId} AND revoked_at IS NULL
        RETURNING id
      ` as Record<string, unknown>[]
      await this.sql`
        UPDATE device_sessions SET revoked_at = NOW()
        WHERE user_id = ${userId} AND device_id <> ${keepDeviceId} AND revoked_at IS NULL
      `
      return updated.length
    }
    const updated = await this.sql`
      UPDATE devices SET revoked_at = NOW() WHERE user_id = ${userId} AND revoked_at IS NULL RETURNING id
    ` as Record<string, unknown>[]
    await this.sql`
      UPDATE device_sessions SET revoked_at = NOW() WHERE user_id = ${userId} AND revoked_at IS NULL
    `
    return updated.length
  }

  async createSession(input: {
    device_id: string
    user_id: string
    token_hash: string
    expires_at: string
  }): Promise<DeviceSessionRecord> {
    const id = crypto.randomUUID()
    const rows = await this.sql`
      INSERT INTO device_sessions (id, device_id, user_id, token_hash, expires_at)
      VALUES (${id}, ${input.device_id}, ${input.user_id}, ${input.token_hash}, ${input.expires_at})
      RETURNING *
    ` as Record<string, unknown>[]
    return mapSession(rows[0]!)
  }

  async findSessionByTokenHash(tokenHash: string): Promise<SessionLookupResult | null> {
    const rows = await this.sql`
      SELECT
        s.id AS s_id, s.device_id AS s_device_id, s.user_id AS s_user_id,
        s.token_hash AS s_token_hash, s.expires_at AS s_expires_at,
        s.revoked_at AS s_revoked_at, s.created_at AS s_created_at,
        d.id AS d_id, d.user_id AS d_user_id, d.device_uuid AS d_device_uuid,
        d.device_name AS d_device_name, d.platform AS d_platform,
        d.app_version AS d_app_version, d.last_ip_hash AS d_last_ip_hash,
        d.last_region AS d_last_region, d.created_at AS d_created_at,
        d.last_seen_at AS d_last_seen_at, d.revoked_at AS d_revoked_at,
        u.id AS u_id, u.google_sub AS u_google_sub, u.email AS u_email,
        u.name AS u_name, u.picture_url AS u_picture_url,
        u.recovery_email AS u_recovery_email,
        u.recovery_kit_confirmed_at AS u_recovery_kit_confirmed_at,
        u.created_at AS u_created_at, u.updated_at AS u_updated_at
      FROM device_sessions s
      JOIN devices d ON d.id = s.device_id
      JOIN users u ON u.id = s.user_id
      WHERE s.token_hash = ${tokenHash}
      LIMIT 1
    ` as Record<string, unknown>[]
    const r = rows[0]
    if (!r) return null
    return {
      session: {
        id: String(r['s_id']),
        device_id: String(r['s_device_id']),
        user_id: String(r['s_user_id']),
        token_hash: String(r['s_token_hash']),
        expires_at: asIso(r['s_expires_at']),
        revoked_at: asIsoOrNull(r['s_revoked_at']),
        created_at: asIso(r['s_created_at']),
      },
      device: {
        id: String(r['d_id']),
        user_id: String(r['d_user_id']),
        device_uuid: String(r['d_device_uuid']),
        device_name: String(r['d_device_name']),
        platform: String(r['d_platform']),
        app_version: String(r['d_app_version'] ?? ''),
        last_ip_hash: String(r['d_last_ip_hash'] ?? ''),
        last_region: String(r['d_last_region'] ?? ''),
        created_at: asIso(r['d_created_at']),
        last_seen_at: asIso(r['d_last_seen_at']),
        revoked_at: asIsoOrNull(r['d_revoked_at']),
      },
      user: {
        id: String(r['u_id']),
        google_sub: String(r['u_google_sub']),
        email: String(r['u_email']),
        name: String(r['u_name'] ?? ''),
        picture_url: String(r['u_picture_url'] ?? ''),
        recovery_email: r['u_recovery_email'] ? String(r['u_recovery_email']) : null,
        recovery_kit_confirmed_at: asIsoOrNull(r['u_recovery_kit_confirmed_at']),
        created_at: asIso(r['u_created_at']),
        updated_at: asIso(r['u_updated_at']),
      },
    }
  }

  async revokeSession(sessionId: string): Promise<void> {
    await this.sql`UPDATE device_sessions SET revoked_at = NOW() WHERE id = ${sessionId}`
  }

  async createDesktopAuthCode(input: DesktopAuthCodeRecord): Promise<void> {
    await this.sql`
      INSERT INTO desktop_auth_codes (code_hash, user_id, device_id, code_challenge, redirect_port, expires_at)
      VALUES (${input.code_hash}, ${input.user_id}, ${input.device_id}, ${input.code_challenge}, ${input.redirect_port}, ${input.expires_at})
    `
  }

  async consumeDesktopAuthCode(codeHash: string): Promise<DesktopAuthCodeRecord | null> {
    const rows = await this.sql`
      UPDATE desktop_auth_codes
      SET consumed_at = NOW()
      WHERE code_hash = ${codeHash}
        AND consumed_at IS NULL
        AND expires_at > NOW()
      RETURNING *
    ` as Record<string, unknown>[]
    const r = rows[0]
    if (!r) return null
    return {
      code_hash: String(r['code_hash']),
      user_id: String(r['user_id']),
      device_id: String(r['device_id']),
      code_challenge: String(r['code_challenge']),
      redirect_port: Number(r['redirect_port']),
      expires_at: asIso(r['expires_at']),
      consumed_at: asIsoOrNull(r['consumed_at']),
    }
  }

  async getVaultMetadata(userId: string): Promise<VaultMetadataRecord | null> {
    const rows = await this.sql`SELECT * FROM vault_metadata WHERE user_id = ${userId} LIMIT 1` as Record<string, unknown>[]
    return rows[0] ? mapVaultMeta(rows[0]) : null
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
    const existing = await this.getVaultMetadata(input.user_id)
    if (existing && input.revision < existing.last_revision) {
      return { metadata: existing, rollbackWarning: true, expectedRevision: existing.last_revision }
    }
    const rows = await this.sql`
      INSERT INTO vault_metadata (
        user_id, drive_file_id, last_revision, last_ciphertext_sha256,
        last_byte_size, has_prev_backup, last_sync_at, last_sync_device_id
      )
      VALUES (
        ${input.user_id}, ${input.drive_file_id}, ${input.revision}, ${input.ciphertext_sha256},
        ${input.byte_size}, ${input.has_prev_backup}, NOW(), ${input.device_id}
      )
      ON CONFLICT (user_id) DO UPDATE SET
        drive_file_id = EXCLUDED.drive_file_id,
        last_revision = EXCLUDED.last_revision,
        last_ciphertext_sha256 = EXCLUDED.last_ciphertext_sha256,
        last_byte_size = EXCLUDED.last_byte_size,
        has_prev_backup = EXCLUDED.has_prev_backup,
        last_sync_at = NOW(),
        last_sync_device_id = EXCLUDED.last_sync_device_id
      RETURNING *
    ` as Record<string, unknown>[]
    return { metadata: mapVaultMeta(rows[0]!), rollbackWarning: false, expectedRevision: input.revision }
  }

  async addAuditEvent(input: {
    user_id: string
    device_id: string | null
    event_type: string
    ip_hash: string
    region: string
    details_json?: Record<string, unknown>
  }): Promise<void> {
    await this.sql`
      INSERT INTO audit_events (user_id, device_id, event_type, ip_hash, region, details_json)
      VALUES (${input.user_id}, ${input.device_id}, ${input.event_type}, ${input.ip_hash}, ${input.region}, ${JSON.stringify(input.details_json ?? {})}::jsonb)
    `
  }

  async listAuditEvents(userId: string, limit: number, beforeId?: number): Promise<AuditEventRecord[]> {
    const clamped = Math.max(1, Math.min(limit, 100))
    const rows = (beforeId !== undefined
      ? await this.sql`
          SELECT * FROM audit_events
          WHERE user_id = ${userId} AND id < ${beforeId}
          ORDER BY id DESC LIMIT ${clamped}
        `
      : await this.sql`
          SELECT * FROM audit_events
          WHERE user_id = ${userId}
          ORDER BY id DESC LIMIT ${clamped}
        `) as Record<string, unknown>[]
    return rows.map((r) => ({
      id: Number(r['id']),
      user_id: String(r['user_id']),
      device_id: r['device_id'] ? String(r['device_id']) : null,
      event_type: String(r['event_type']),
      ip_hash: String(r['ip_hash'] ?? ''),
      region: String(r['region'] ?? ''),
      details_json: (typeof r['details_json'] === 'object' && r['details_json'] !== null)
        ? (r['details_json'] as Record<string, unknown>)
        : {},
      created_at: asIso(r['created_at']),
    }))
  }
}
