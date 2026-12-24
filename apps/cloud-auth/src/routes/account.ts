import { Hono, type Context } from 'hono'
import { deleteCookie } from 'hono/cookie'
import type { CloudAuthConfig } from '../config.ts'
import { decryptSecret, hashClientIp } from '../crypto.ts'
import type { GoogleOAuthProvider } from '../google_oauth.ts'
import { getClientIp, getClientRegion } from '../middleware/security.ts'
import type { CloudStore, SessionLookupResult } from '../store.ts'
import { authenticateRequest, SESSION_COOKIE_NAME } from './auth.ts'

async function requireAuth(
  c: Context,
  store: CloudStore,
): Promise<{ auth: SessionLookupResult } | { response: Response }> {
  const res = await authenticateRequest(c, store)
  if (!res) {
    return { response: c.json({ error: 'UNAUTHORIZED', message: 'Sign in required.' }, 401) }
  }
  if ('revoked' in res) {
    return {
      response: c.json(
        { error: 'DEVICE_REVOKED', message: 'This device was revoked from your Henyali account.' },
        401,
      ),
    }
  }
  return { auth: res }
}

export function createAccountRoutes(
  config: CloudAuthConfig,
  store: CloudStore,
  google: GoogleOAuthProvider,
): Hono {
  const app = new Hono()

  app.get('/api/v1/account/devices', async (c) => {
    const check = await requireAuth(c, store)
    if ('response' in check) return check.response
    const devices = await store.listDevices(check.auth.user.id)
    return c.json({
      devices: devices.map((d) => ({
        id: d.id,
        device_name: d.device_name,
        platform: d.platform,
        app_version: d.app_version,
        last_region: d.last_region,
        created_at: d.created_at,
        last_seen_at: d.last_seen_at,
        revoked_at: d.revoked_at,
        is_current: d.id === check.auth.device.id,
      })),
    })
  })

  app.delete('/api/v1/account/devices/:id', async (c) => {
    const check = await requireAuth(c, store)
    if ('response' in check) return check.response
    const targetId = c.req.param('id')
    const ok = await store.revokeDevice(check.auth.user.id, targetId)
    if (!ok) {
      return c.json({ error: 'NOT_FOUND', message: 'Device not found.' }, 404)
    }
    const ipHash = await hashClientIp(getClientIp(c.req.raw), config.sessionSigningSecret)
    await store.addAuditEvent({
      user_id: check.auth.user.id,
      device_id: check.auth.device.id,
      event_type: 'device.revoked',
      ip_hash: ipHash,
      region: getClientRegion(c.req.raw),
      details_json: { revoked_device_id: targetId },
    })
    return c.json({ ok: true })
  })

  app.post('/api/v1/account/revoke-all', async (c) => {
    const check = await requireAuth(c, store)
    if ('response' in check) return check.response
    let keepCurrent = false
    try {
      const body = (await c.req.json()) as { keep_current?: boolean }
      keepCurrent = Boolean(body?.keep_current)
    } catch {
      keepCurrent = false
    }
    const count = await store.revokeAllDevices(
      check.auth.user.id,
      keepCurrent ? check.auth.device.id : undefined,
    )
    const ipHash = await hashClientIp(getClientIp(c.req.raw), config.sessionSigningSecret)
    await store.addAuditEvent({
      user_id: check.auth.user.id,
      device_id: check.auth.device.id,
      event_type: 'device.revoked_all',
      ip_hash: ipHash,
      region: getClientRegion(c.req.raw),
      details_json: { revoked_count: count, keep_current: keepCurrent },
    })
    if (!keepCurrent) {
      deleteCookie(c, SESSION_COOKIE_NAME, { path: '/' })
    }
    return c.json({ ok: true, revoked_count: count })
  })

  app.get('/api/v1/account/audit', async (c) => {
    const check = await requireAuth(c, store)
    if ('response' in check) return check.response
    const limit = Number.parseInt(c.req.query('limit') ?? '50', 10)
    const beforeRaw = c.req.query('before_id')
    const beforeId = beforeRaw ? Number.parseInt(beforeRaw, 10) : undefined
    const events = await store.listAuditEvents(
      check.auth.user.id,
      Number.isFinite(limit) ? limit : 50,
      beforeId !== undefined && Number.isFinite(beforeId) ? beforeId : undefined,
    )
    return c.json({ events })
  })

  app.get('/api/v1/account/vault-health', async (c) => {
    const check = await requireAuth(c, store)
    if ('response' in check) return check.response
    const meta = await store.getVaultMetadata(check.auth.user.id)
    return c.json({
      recovery_kit_confirmed_at: check.auth.user.recovery_kit_confirmed_at,
      recovery_email: check.auth.user.recovery_email,
      vault_metadata: meta,
    })
  })

  app.post('/api/v1/account/sync-heartbeat', async (c) => {
    const check = await requireAuth(c, store)
    if ('response' in check) return check.response
    let body: Record<string, unknown>
    try {
      body = (await c.req.json()) as Record<string, unknown>
    } catch {
      return c.json({ error: 'INVALID_JSON', message: 'Expected JSON body.' }, 400)
    }

    const driveFileId = typeof body['drive_file_id'] === 'string' ? body['drive_file_id'].slice(0, 160) : ''
    const revision = Number(body['revision'])
    const sha256 = typeof body['ciphertext_sha256'] === 'string' ? body['ciphertext_sha256'].toLowerCase() : ''
    const byteSize = Number(body['byte_size'])
    const hasPrevBackup = Boolean(body['has_prev_backup'])

    if (!Number.isFinite(revision) || revision < 0 || !Number.isInteger(revision)) {
      return c.json({ error: 'INVALID_REVISION', message: 'revision must be a non-negative integer.' }, 400)
    }
    if (sha256 && !/^[0-9a-f]{64}$/.test(sha256)) {
      return c.json({ error: 'INVALID_HASH', message: 'ciphertext_sha256 must be a 64-char hex SHA-256.' }, 400)
    }
    if (!Number.isFinite(byteSize) || byteSize < 0) {
      return c.json({ error: 'INVALID_SIZE', message: 'byte_size must be a non-negative number.' }, 400)
    }

    const result = await store.upsertVaultMetadata({
      user_id: check.auth.user.id,
      drive_file_id: driveFileId,
      revision,
      ciphertext_sha256: sha256,
      byte_size: Math.floor(byteSize),
      has_prev_backup: hasPrevBackup,
      device_id: check.auth.device.id,
    })

    const ipHash = await hashClientIp(getClientIp(c.req.raw), config.sessionSigningSecret)
    await store.addAuditEvent({
      user_id: check.auth.user.id,
      device_id: check.auth.device.id,
      event_type: result.rollbackWarning ? 'sync.rollback_warning' : 'sync.heartbeat',
      ip_hash: ipHash,
      region: getClientRegion(c.req.raw),
      details_json: {
        revision,
        expected_revision: result.expectedRevision,
        byte_size: Math.floor(byteSize),
        has_prev_backup: hasPrevBackup,
      },
    })

    return c.json({
      ok: true,
      rollback_warning: result.rollbackWarning,
      expected_revision: result.expectedRevision,
      vault_metadata: result.metadata,
    })
  })

  app.post('/api/v1/account/recovery-kit-confirm', async (c) => {
    const check = await requireAuth(c, store)
    if ('response' in check) return check.response
    const confirmedAt = await store.setRecoveryKitConfirmed(check.auth.user.id)
    const ipHash = await hashClientIp(getClientIp(c.req.raw), config.sessionSigningSecret)
    await store.addAuditEvent({
      user_id: check.auth.user.id,
      device_id: check.auth.device.id,
      event_type: 'recovery.kit_confirmed',
      ip_hash: ipHash,
      region: getClientRegion(c.req.raw),
    })
    return c.json({ ok: true, recovery_kit_confirmed_at: confirmedAt })
  })

  app.put('/api/v1/account/recovery-email', async (c) => {
    const check = await requireAuth(c, store)
    if ('response' in check) return check.response
    let body: { recovery_email?: string | null }
    try {
      body = await c.req.json()
    } catch {
      return c.json({ error: 'INVALID_JSON', message: 'Expected JSON body.' }, 400)
    }
    const raw = (body.recovery_email ?? '').trim()
    if (raw && !/^[^\s@]+@[^\s@]+\.[^\s@]+$/.test(raw)) {
      return c.json({ error: 'INVALID_EMAIL', message: 'Please enter a valid email address.' }, 400)
    }
    await store.setRecoveryEmail(check.auth.user.id, raw || null)
    const ipHash = await hashClientIp(getClientIp(c.req.raw), config.sessionSigningSecret)
    await store.addAuditEvent({
      user_id: check.auth.user.id,
      device_id: check.auth.device.id,
      event_type: 'recovery.email_updated',
      ip_hash: ipHash,
      region: getClientRegion(c.req.raw),
    })
    return c.json({ ok: true, recovery_email: raw || null })
  })

  async function revokeStoredGoogleGrant(userId: string): Promise<void> {
    const grant = await store.getOAuthGrant(userId)
    if (!grant) return
    try {
      const rt = await decryptSecret(grant.encrypted_refresh_token, grant.iv, config.tokenEncryptionKey)
      await google.revokeToken(rt)
    } catch {
      // Best-effort revocation
    }
  }

  app.post('/api/v1/account/disconnect-google', async (c) => {
    const check = await requireAuth(c, store)
    if ('response' in check) return check.response
    await revokeStoredGoogleGrant(check.auth.user.id)
    await store.deleteOAuthGrant(check.auth.user.id)
    await store.revokeAllDevices(check.auth.user.id)
    const ipHash = await hashClientIp(getClientIp(c.req.raw), config.sessionSigningSecret)
    await store.addAuditEvent({
      user_id: check.auth.user.id,
      device_id: check.auth.device.id,
      event_type: 'auth.google_disconnected',
      ip_hash: ipHash,
      region: getClientRegion(c.req.raw),
    })
    deleteCookie(c, SESSION_COOKIE_NAME, { path: '/' })
    return c.json({ ok: true })
  })

  app.delete('/api/v1/account', async (c) => {
    const check = await requireAuth(c, store)
    if ('response' in check) return check.response
    await revokeStoredGoogleGrant(check.auth.user.id)
    await store.deleteUserCascade(check.auth.user.id)
    deleteCookie(c, SESSION_COOKIE_NAME, { path: '/' })
    return c.json({ ok: true })
  })

  return app
}
