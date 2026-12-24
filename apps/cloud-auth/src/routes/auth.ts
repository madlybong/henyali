import { Hono, type Context } from 'hono'
import { deleteCookie, getCookie, setCookie } from 'hono/cookie'
import { GOOGLE_DRIVE_APPDATA_SCOPE, isEmailAllowed, type CloudAuthConfig } from '../config.ts'
import {
  decryptSecret,
  encryptSecret,
  hashClientIp,
  randomTokenBase64Url,
  sha256Base64Url,
  sha256Hex,
  signCookiePayload,
  verifyCookiePayload,
  verifyPkceS256,
} from '../crypto.ts'
import type { GoogleOAuthProvider } from '../google_oauth.ts'
import { getClientIp, getClientRegion } from '../middleware/security.ts'
import type { CloudStore, SessionLookupResult } from '../store.ts'

export const SESSION_COOKIE_NAME = 'henyali_session'
const OAUTH_STATE_COOKIE_NAME = 'henyali_oauth_state'
const SESSION_TTL_MS = 90 * 24 * 60 * 60 * 1000 // 90 days
const DESKTOP_CODE_TTL_MS = 60 * 1000 // 60 seconds

interface OAuthFlowState {
  mode: 'web' | 'desktop'
  state: string
  serverPkceVerifier: string
  next: string
  desktopCodeChallenge?: string
  desktopClientState?: string
  redirectPort?: number
  deviceUuid?: string
  deviceName?: string
  appVersion?: string
  createdAt: number
}

function sanitizeRelativeNext(nextParam: string | undefined): string {
  if (!nextParam) return '/account'
  if (nextParam === '/account' || nextParam === '/vault') return nextParam
  return '/account'
}

export async function authenticateRequest(
  c: Context,
  store: CloudStore,
): Promise<SessionLookupResult | { revoked: true } | null> {
  const authHeader = c.req.header('authorization') ?? ''
  let rawToken = ''
  if (authHeader.startsWith('Bearer ')) {
    rawToken = authHeader.slice(7).trim()
  } else {
    rawToken = getCookie(c, SESSION_COOKIE_NAME) ?? ''
  }
  if (!rawToken) return null

  const tokenHash = await sha256Hex(rawToken)
  const found = await store.findSessionByTokenHash(tokenHash)
  if (!found) return null
  if (found.device.revoked_at || found.session.revoked_at) {
    return { revoked: true }
  }
  if (Date.parse(found.session.expires_at) < Date.now()) {
    return null
  }
  return found
}

export function createAuthRoutes(
  config: CloudAuthConfig,
  store: CloudStore,
  google: GoogleOAuthProvider,
): Hono {
  const app = new Hono()

  const callbackUri = `${config.appBaseUrl}/auth/google/callback`

  async function buildGoogleAuthRedirect(flow: OAuthFlowState): Promise<string> {
    const serverChallenge = await sha256Base64Url(flow.serverPkceVerifier)
    const params = new URLSearchParams({
      client_id: config.googleClientId,
      redirect_uri: callbackUri,
      response_type: 'code',
      scope: GOOGLE_DRIVE_APPDATA_SCOPE,
      access_type: 'offline',
      prompt: 'consent',
      include_granted_scopes: 'true',
      code_challenge: serverChallenge,
      code_challenge_method: 'S256',
      state: flow.state,
    })
    return `${config.googleAuthEndpoint}?${params.toString()}`
  }

  async function mintDriveTokenForUser(
    userId: string,
  ): Promise<
    { ok: true; access_token: string; expires_at: string; expires_at_unix: number } | { ok: false; status: 401 | 502; error: string; message: string }
  > {
    const grant = await store.getOAuthGrant(userId)
    if (!grant) {
      return {
        ok: false,
        status: 401,
        error: 'GOOGLE_REAUTH_REQUIRED',
        message: 'Google Drive connection not found. Please sign in again.',
      }
    }
    const refreshToken = await decryptSecret(
      grant.encrypted_refresh_token,
      grant.iv,
      config.tokenEncryptionKey,
    )
    const refreshed = await google.refreshAccessToken(refreshToken)
    if (!refreshed.ok) {
      return {
        ok: false,
        status: refreshed.error_code === 'GOOGLE_REAUTH_REQUIRED' ? 401 : 502,
        error: refreshed.error_code,
        message: refreshed.error,
      }
    }
    const expiresUnix = Math.floor(Date.now() / 1000) + refreshed.expires_in
    return {
      ok: true,
      access_token: refreshed.access_token,
      expires_at: new Date(expiresUnix * 1000).toISOString(),
      expires_at_unix: expiresUnix,
    }
  }

  app.get('/auth/google/start', async (c) => {
    if (!config.googleClientId || !config.googleClientSecret) {
      return c.text('Google OAuth credentials are not configured on this server yet.', 503)
    }
    const flow: OAuthFlowState = {
      mode: 'web',
      state: randomTokenBase64Url(24),
      serverPkceVerifier: randomTokenBase64Url(32),
      next: sanitizeRelativeNext(c.req.query('next')),
      createdAt: Date.now(),
    }
    const signed = await signCookiePayload(flow, config.sessionSigningSecret)
    setCookie(c, OAUTH_STATE_COOKIE_NAME, signed, {
      httpOnly: true,
      secure: config.isSecureCookie,
      sameSite: 'Lax',
      path: '/auth/google/callback',
      maxAge: 600,
    })
    return c.redirect(await buildGoogleAuthRedirect(flow), 302)
  })

  app.get('/auth/desktop/start', async (c) => {
    if (!config.googleClientId || !config.googleClientSecret) {
      return c.text('Google OAuth credentials are not configured on this server yet.', 503)
    }
    const codeChallenge = c.req.query('code_challenge') ?? ''
    const clientState = c.req.query('state') ?? ''
    const portRaw = c.req.query('redirect_port') ?? ''
    const redirectPort = Number.parseInt(portRaw, 10)
    const deviceUuid = (c.req.query('device_uuid') ?? '').slice(0, 80)
    const deviceName = (c.req.query('device_name') ?? 'Windows PC').slice(0, 80)
    const appVersion = (c.req.query('app_version') ?? '0.2.0').slice(0, 32)

    if (!codeChallenge || codeChallenge.length < 43 || codeChallenge.length > 128) {
      return c.json({ error: 'INVALID_REQUEST', message: 'Valid PKCE code_challenge is required.' }, 400)
    }
    if (!clientState || clientState.length < 16) {
      return c.json({ error: 'INVALID_REQUEST', message: 'Valid state parameter is required.' }, 400)
    }
    if (!Number.isInteger(redirectPort) || redirectPort < 1024 || redirectPort > 65535) {
      return c.json({ error: 'INVALID_REQUEST', message: 'Valid localhost redirect_port is required.' }, 400)
    }
    if (!deviceUuid) {
      return c.json({ error: 'INVALID_REQUEST', message: 'device_uuid is required.' }, 400)
    }

    const flow: OAuthFlowState = {
      mode: 'desktop',
      state: randomTokenBase64Url(24),
      serverPkceVerifier: randomTokenBase64Url(32),
      next: '/account',
      desktopCodeChallenge: codeChallenge,
      desktopClientState: clientState,
      redirectPort,
      deviceUuid,
      deviceName,
      appVersion,
      createdAt: Date.now(),
    }
    const signed = await signCookiePayload(flow, config.sessionSigningSecret)
    setCookie(c, OAUTH_STATE_COOKIE_NAME, signed, {
      httpOnly: true,
      secure: config.isSecureCookie,
      sameSite: 'Lax',
      path: '/auth/google/callback',
      maxAge: 600,
    })
    return c.redirect(await buildGoogleAuthRedirect(flow), 302)
  })

  app.get('/auth/google/callback', async (c) => {
    const rawCookie = getCookie(c, OAUTH_STATE_COOKIE_NAME)
    deleteCookie(c, OAUTH_STATE_COOKIE_NAME, { path: '/auth/google/callback' })

    if (!rawCookie) {
      return c.text('OAuth session expired. Please try signing in again.', 400)
    }
    const flow = await verifyCookiePayload<OAuthFlowState>(rawCookie, config.sessionSigningSecret)
    if (!flow || Date.now() - flow.createdAt > 10 * 60 * 1000) {
      return c.text('Invalid or expired OAuth state cookie. Please try signing in again.', 400)
    }
    const googleError = c.req.query('error')
    if (googleError) {
      if (flow.mode === 'desktop' && flow.redirectPort && flow.desktopClientState) {
        const back = new URL(`http://127.0.0.1:${flow.redirectPort}/callback`)
        back.searchParams.set('error', googleError)
        back.searchParams.set('state', flow.desktopClientState)
        return c.redirect(back.toString(), 302)
      }
      return c.text(`Google sign-in cancelled: ${googleError}`, 400)
    }
    const state = c.req.query('state') ?? ''
    const code = c.req.query('code') ?? ''
    if (!code || state !== flow.state) {
      return c.text('OAuth state verification failed.', 400)
    }

    const exchanged = await google.exchangeCode({
      code,
      redirectUri: callbackUri,
      codeVerifier: flow.serverPkceVerifier,
    })
    if (!exchanged.ok) {
      return c.text(`Google sign-in failed: ${exchanged.error}`, 502)
    }

    // Fail-closed invite-only allowlist check BEFORE creating any user row or storing any token.
    if (!isEmailAllowed(exchanged.user.email, config)) {
      const toRevoke = exchanged.tokens.refresh_token ?? exchanged.tokens.access_token
      await google.revokeToken(toRevoke)
      if (flow.mode === 'desktop' && flow.redirectPort && flow.desktopClientState) {
        const back = new URL(`http://127.0.0.1:${flow.redirectPort}/callback`)
        back.searchParams.set('error', 'invite_only')
        back.searchParams.set('state', flow.desktopClientState)
        return c.redirect(back.toString(), 302)
      }
      const selfHostUrl = `${config.docsBaseUrl}/guide/self-hosting`
      return c.html(
        `<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">` +
          `<title>Private Instance: Henyali</title>` +
          `<style>body{margin:0;min-height:100vh;display:grid;place-items:center;font-family:system-ui,sans-serif;background:#0a0a0c;color:#f5f5f7;padding:24px}` +
          `.card{max-width:460px;background:#141417;border:1px solid rgba(255,255,255,0.08);border-radius:16px;padding:32px;text-align:center}` +
          `h1{margin:0 0 12px;font-size:22px}p{color:#a1a1a6;font-size:14px;line-height:1.6}` +
          `a{display:inline-block;margin-top:18px;padding:10px 18px;border-radius:10px;background:#c8102e;color:#ffffff;font-weight:600;text-decoration:none;font-size:14px}</style>` +
          `</head><body><div class="card"><h1>Private Invite-Only Instance</h1>` +
          `<p>This Henyali server does not accept public registrations. No account or data was stored.</p>` +
          `<p>Henyali (হেঁয়ালি) is 100% free and open source under Apache-2.0 — you can self-host your own instance for free in minutes.</p>` +
          `<a href="${selfHostUrl}">Self-Host Your Own Henyali</a></div></body></html>`,
        403,
      )
    }

    const ipHash = await hashClientIp(getClientIp(c.req.raw), config.sessionSigningSecret)
    const region = getClientRegion(c.req.raw)

    const user = await store.upsertGoogleUser({
      google_sub: exchanged.user.sub,
      email: exchanged.user.email,
      name: exchanged.user.name,
      picture_url: exchanged.user.picture,
    })

    if (exchanged.tokens.refresh_token) {
      const enc = await encryptSecret(exchanged.tokens.refresh_token, config.tokenEncryptionKey)
      await store.upsertOAuthGrant({
        user_id: user.id,
        encrypted_refresh_token: enc.ciphertextB64,
        iv: enc.ivB64,
        key_version: 1,
        scope: exchanged.tokens.scope ?? GOOGLE_DRIVE_APPDATA_SCOPE,
      })
    }

    if (flow.mode === 'desktop' && flow.redirectPort && flow.desktopCodeChallenge && flow.desktopClientState && flow.deviceUuid) {
      const { device, isNew } = await store.upsertDevice({
        user_id: user.id,
        device_uuid: flow.deviceUuid,
        device_name: flow.deviceName ?? 'Windows PC',
        platform: 'windows-desktop',
        app_version: flow.appVersion ?? '0.2.0',
        last_ip_hash: ipHash,
        last_region: region,
      })
      await store.addAuditEvent({
        user_id: user.id,
        device_id: device.id,
        event_type: isNew ? 'device.linked' : 'auth.login',
        ip_hash: ipHash,
        region,
        details_json: { platform: 'windows-desktop', device_name: device.device_name },
      })

      const oneTimeCode = randomTokenBase64Url(32)
      const codeHash = await sha256Hex(oneTimeCode)
      await store.createDesktopAuthCode({
        code_hash: codeHash,
        user_id: user.id,
        device_id: device.id,
        code_challenge: flow.desktopCodeChallenge,
        redirect_port: flow.redirectPort,
        expires_at: new Date(Date.now() + DESKTOP_CODE_TTL_MS).toISOString(),
        consumed_at: null,
      })

      const back = new URL(`http://127.0.0.1:${flow.redirectPort}/callback`)
      back.searchParams.set('code', oneTimeCode)
      back.searchParams.set('state', flow.desktopClientState)
      return c.redirect(back.toString(), 302)
    }

    // Browser session
    const ua = c.req.header('user-agent') ?? ''
    const browserUuid = `web-${(await sha256Hex(`${user.id}:${ua.slice(0, 120)}`)).slice(0, 16)}`
    const { device, isNew } = await store.upsertDevice({
      user_id: user.id,
      device_uuid: browserUuid,
      device_name: ua.includes('Windows')
        ? 'Web Browser (Windows)'
        : ua.includes('Mac')
        ? 'Web Browser (macOS)'
        : ua.includes('Linux')
        ? 'Web Browser (Linux)'
        : 'Web Browser',
      platform: 'web-browser',
      app_version: 'web',
      last_ip_hash: ipHash,
      last_region: region,
    })

    const rawSessionToken = randomTokenBase64Url(32)
    await store.createSession({
      device_id: device.id,
      user_id: user.id,
      token_hash: await sha256Hex(rawSessionToken),
      expires_at: new Date(Date.now() + SESSION_TTL_MS).toISOString(),
    })

    await store.addAuditEvent({
      user_id: user.id,
      device_id: device.id,
      event_type: isNew ? 'device.linked' : 'auth.login',
      ip_hash: ipHash,
      region,
      details_json: { platform: 'web-browser' },
    })

    setCookie(c, SESSION_COOKIE_NAME, rawSessionToken, {
      httpOnly: true,
      secure: config.isSecureCookie,
      sameSite: 'Lax',
      path: '/',
      maxAge: Math.floor(SESSION_TTL_MS / 1000),
    })

    return c.redirect(flow.next, 302)
  })

  app.post('/api/v1/auth/desktop/exchange', async (c) => {
    let body: { code?: string; code_verifier?: string; device_uuid?: string }
    try {
      body = await c.req.json()
    } catch {
      return c.json({ error: 'INVALID_JSON', message: 'Expected JSON body.' }, 400)
    }
    const code = body.code ?? ''
    const codeVerifier = body.code_verifier ?? ''
    if (!code || !codeVerifier) {
      return c.json({ error: 'INVALID_REQUEST', message: 'code and code_verifier are required.' }, 400)
    }

    const codeHash = await sha256Hex(code)
    const authCode = await store.consumeDesktopAuthCode(codeHash)
    if (!authCode) {
      return c.json({ error: 'INVALID_CODE', message: 'Authorization code is invalid, expired, or already used.' }, 401)
    }
    const pkceOk = await verifyPkceS256(codeVerifier, authCode.code_challenge)
    if (!pkceOk) {
      return c.json({ error: 'PKCE_MISMATCH', message: 'PKCE verification failed.' }, 401)
    }

    const user = await store.getUserById(authCode.user_id)
    if (!user) {
      return c.json({ error: 'USER_NOT_FOUND', message: 'Account no longer exists.' }, 401)
    }

    const rawSessionToken = randomTokenBase64Url(32)
    const expiresAt = new Date(Date.now() + SESSION_TTL_MS).toISOString()
    await store.createSession({
      device_id: authCode.device_id,
      user_id: user.id,
      token_hash: await sha256Hex(rawSessionToken),
      expires_at: expiresAt,
    })

    const driveToken = await mintDriveTokenForUser(user.id)
    return c.json({
      session_token: rawSessionToken,
      expires_at: expiresAt,
      expires_at_unix: Math.floor(Date.parse(expiresAt) / 1000),
      device_id: authCode.device_id,
      user: {
        sub: user.google_sub,
        email: user.email,
        name: user.name,
        picture: user.picture_url,
      },
      drive_token: driveToken.ok
        ? {
            access_token: driveToken.access_token,
            expires_at: driveToken.expires_at,
            expires_at_unix: driveToken.expires_at_unix,
          }
        : null,
    })
  })

  app.post('/api/v1/auth/drive-token', async (c) => {
    const auth = await authenticateRequest(c, store)
    if (!auth) {
      return c.json({ error: 'UNAUTHORIZED', message: 'Please sign in to access Google Drive.' }, 401)
    }
    if ('revoked' in auth) {
      return c.json(
        { error: 'DEVICE_REVOKED', message: 'This device was revoked from your Henyali account.' },
        401,
      )
    }

    const ipHash = await hashClientIp(getClientIp(c.req.raw), config.sessionSigningSecret)
    const region = getClientRegion(c.req.raw)
    await store.touchDevice(auth.device.id, ipHash, region)

    const token = await mintDriveTokenForUser(auth.user.id)
    if (!token.ok) {
      return c.json({ error: token.error, message: token.message }, token.status)
    }
    return c.json({
      access_token: token.access_token,
      expires_at: token.expires_at,
      expires_at_unix: token.expires_at_unix,
    })
  })

  app.get('/api/v1/auth/me', async (c) => {
    const auth = await authenticateRequest(c, store)
    if (!auth) {
      return c.json({ authenticated: false, oauth_configured: Boolean(config.googleClientId && config.googleClientSecret) })
    }
    if ('revoked' in auth) {
      return c.json(
        { authenticated: false, error: 'DEVICE_REVOKED', message: 'This device was revoked from your Henyali account.' },
        401,
      )
    }
    const vaultMeta = await store.getVaultMetadata(auth.user.id)
    return c.json({
      authenticated: true,
      single_user: true,
      oauth_configured: Boolean(config.googleClientId && config.googleClientSecret),
      user: {
        sub: auth.user.google_sub,
        email: auth.user.email,
        name: auth.user.name,
        picture: auth.user.picture_url,
        recovery_email: auth.user.recovery_email,
        recovery_kit_confirmed_at: auth.user.recovery_kit_confirmed_at,
      },
      device: {
        id: auth.device.id,
        device_name: auth.device.device_name,
        platform: auth.device.platform,
        app_version: auth.device.app_version,
        last_seen_at: auth.device.last_seen_at,
      },
      vault_health: vaultMeta,
    })
  })

  app.post('/api/v1/auth/logout', async (c) => {
    const auth = await authenticateRequest(c, store)
    if (auth && !('revoked' in auth)) {
      await store.revokeSession(auth.session.id)
      const ipHash = await hashClientIp(getClientIp(c.req.raw), config.sessionSigningSecret)
      await store.addAuditEvent({
        user_id: auth.user.id,
        device_id: auth.device.id,
        event_type: 'auth.logout',
        ip_hash: ipHash,
        region: getClientRegion(c.req.raw),
      })
    }
    deleteCookie(c, SESSION_COOKIE_NAME, { path: '/' })
    return c.json({ ok: true })
  })

  return app
}
