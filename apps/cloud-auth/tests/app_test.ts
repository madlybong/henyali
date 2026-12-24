import { assert, assertEquals, assertNotEquals } from 'jsr:@std/assert@^1.0.10'
import { createCloudAuthApp } from '../src/app.ts'
import { loadConfig } from '../src/config.ts'
import {
  bytesToBase64Url,
  decryptSecret,
  encryptSecret,
  sha256Base64Url,
  verifyPkceS256,
} from '../src/crypto.ts'
import type { GoogleOAuthProvider } from '../src/google_oauth.ts'
import { InMemoryCloudStore } from '../src/store.ts'

function testConfig(extra: Record<string, string> = {}) {
  const key = bytesToBase64Url(new Uint8Array(32).map((_, i) => i + 1))
  return loadConfig((name) => {
    const map: Record<string, string> = {
      APP_BASE_URL: 'https://henyali-test.deno.dev',
      PORT: '8787',
      GOOGLE_CLIENT_ID: 'test-client-id.apps.googleusercontent.com',
      GOOGLE_CLIENT_SECRET: 'test-client-secret',
      TOKEN_ENCRYPTION_KEY: key,
      SESSION_SIGNING_SECRET: 'super-secret-signing-key-for-tests-123456',
      WEB_DIST_DIR: '../../web/dist',
      ALLOW_PUBLIC_SIGNUP: 'false',
      ALLOWED_EMAILS: 'ali@example.com',
      ...extra,
    }
    return map[name]
  })
}

function createMockGoogle(): { provider: GoogleOAuthProvider; revokedTokens: string[]; refreshCount: () => number } {
  const revokedTokens: string[] = []
  let refreshes = 0
  const provider: GoogleOAuthProvider = {
    async exchangeCode() {
      return {
        ok: true,
        tokens: {
          access_token: 'mock-google-access-1',
          refresh_token: 'mock-google-refresh-xyz',
          expires_in: 3600,
          scope: 'openid email profile https://www.googleapis.com/auth/drive.appdata',
        },
        user: {
          sub: 'google-sub-12345',
          email: 'ali@example.com',
          name: 'Ali',
          picture: 'https://lh3.googleusercontent.com/a/mock',
        },
      }
    },
    async refreshAccessToken(rt) {
      refreshes++
      if (rt !== 'mock-google-refresh-xyz') {
        return { ok: false, error_code: 'GOOGLE_REAUTH_REQUIRED', error: 'revoked' }
      }
      return { ok: true, access_token: `mock-google-access-refresh-${refreshes}`, expires_in: 3600 }
    },
    async revokeToken(token) {
      revokedTokens.push(token)
    },
  }
  return { provider, revokedTokens, refreshCount: () => refreshes }
}

function extractCookie(res: Response, name: string): string {
  const setCookies = res.headers.getSetCookie()
  for (const sc of setCookies) {
    if (sc.startsWith(`${name}=`)) {
      return sc.split(';', 1)[0] ?? ''
    }
  }
  return ''
}

Deno.test('AES-256-GCM refresh token encryption round-trip and tamper rejection', async () => {
  const key = bytesToBase64Url(new Uint8Array(32).fill(42))
  const enc = await encryptSecret('1//0gMockRefreshToken', key)
  assertNotEquals(enc.ciphertextB64, '1//0gMockRefreshToken')
  const plain = await decryptSecret(enc.ciphertextB64, enc.ivB64, key)
  assertEquals(plain, '1//0gMockRefreshToken')

  let failed = false
  try {
    const tampered = enc.ciphertextB64.slice(0, -2) + (enc.ciphertextB64.endsWith('AA') ? 'BB' : 'AA')
    await decryptSecret(tampered, enc.ivB64, key)
  } catch {
    failed = true
  }
  assert(failed, 'Tampered ciphertext must fail AES-GCM authentication')
})

Deno.test('PKCE S256 verification accepts valid verifier and rejects mismatch', async () => {
  const verifier = 'a'.repeat(64)
  const challenge = await sha256Base64Url(verifier)
  assert(await verifyPkceS256(verifier, challenge))
  assertEquals(await verifyPkceS256('b'.repeat(64), challenge), false)
  assertEquals(await verifyPkceS256('short', challenge), false)
})

Deno.test('Public Google verification pages return 200 with strict security headers', async () => {
  const app = createCloudAuthApp(testConfig(), new InMemoryCloudStore(), createMockGoogle().provider)
  for (const path of ['/', '/privacy', '/terms', '/security', '/healthz']) {
    const res = await app.request(`https://henyali-test.deno.dev${path}`)
    assertEquals(res.status, 200, `${path} should return 200`)
    assertEquals(res.headers.get('X-Frame-Options'), 'DENY')
    assertEquals(res.headers.get('X-Content-Type-Options'), 'nosniff')
  }
  const privacyHtml = await (await app.request('https://henyali-test.deno.dev/privacy')).text()
  assert(privacyHtml.includes('drive.appdata'))
  assert(privacyHtml.includes('Limited Use'))
})

Deno.test('Desktop PKCE broker flow -> single-use code -> replay rejection -> drive token -> device revocation', async () => {
  const store = new InMemoryCloudStore()
  const mockGoogle = createMockGoogle()
  const app = createCloudAuthApp(testConfig(), store, mockGoogle.provider)

  const verifier = 'v'.repeat(64)
  const challenge = await sha256Base64Url(verifier)
  const startUrl =
    `https://henyali-test.deno.dev/auth/desktop/start?code_challenge=${challenge}&state=desktop-state-1234567890&redirect_port=51234&device_uuid=win-abc&device_name=Work-PC&app_version=0.2.0`
  const startRes = await app.request(startUrl)
  assertEquals(startRes.status, 302)
  const oauthCookie = extractCookie(startRes, 'henyali_oauth_state')
  assert(oauthCookie.startsWith('henyali_oauth_state='))

  const googleRedirect = new URL(startRes.headers.get('location')!)
  const serverState = googleRedirect.searchParams.get('state')!
  assertEquals(googleRedirect.searchParams.get('code_challenge_method'), 'S256')

  // Simulate Google redirecting back to broker callback
  const cbRes = await app.request(
    `https://henyali-test.deno.dev/auth/google/callback?code=g-code-1&state=${encodeURIComponent(serverState)}`,
    { headers: { Cookie: oauthCookie } },
  )
  assertEquals(cbRes.status, 302)
  const desktopRedirect = new URL(cbRes.headers.get('location')!)
  assertEquals(desktopRedirect.origin, 'http://127.0.0.1:51234')
  assertEquals(desktopRedirect.searchParams.get('state'), 'desktop-state-1234567890')
  const oneTimeCode = desktopRedirect.searchParams.get('code')!
  assert(oneTimeCode.length > 20)

  // Wrong PKCE verifier fails (and consumes the single-use code!)
  const badPkceRes = await app.request('https://henyali-test.deno.dev/api/v1/auth/desktop/exchange', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ code: oneTimeCode, code_verifier: 'w'.repeat(64) }),
  })
  assertEquals(badPkceRes.status, 401)

  // Replay of same code fails immediately
  const replayRes = await app.request('https://henyali-test.deno.dev/api/v1/auth/desktop/exchange', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ code: oneTimeCode, code_verifier: verifier }),
  })
  assertEquals(replayRes.status, 401)

  // Fresh desktop flow succeeds
  const start2 = await app.request(startUrl)
  const cookie2 = extractCookie(start2, 'henyali_oauth_state')
  const state2 = new URL(start2.headers.get('location')!).searchParams.get('state')!
  const cb2 = await app.request(
    `https://henyali-test.deno.dev/auth/google/callback?code=g-code-2&state=${encodeURIComponent(state2)}`,
    { headers: { Cookie: cookie2 } },
  )
  const code2 = new URL(cb2.headers.get('location')!).searchParams.get('code')!

  const exRes = await app.request('https://henyali-test.deno.dev/api/v1/auth/desktop/exchange', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ code: code2, code_verifier: verifier, device_uuid: 'win-abc' }),
  })
  assertEquals(exRes.status, 200)
  const exJson = await exRes.json()
  assert(typeof exJson.session_token === 'string' && exJson.session_token.length > 20)
  assertEquals(exJson.user.email, 'ali@example.com')
  assert(exJson.drive_token.access_token.startsWith('mock-google-access-refresh-'))

  const bearer = `Bearer ${exJson.session_token}`

  // On-demand Drive token works
  const dt1 = await app.request('https://henyali-test.deno.dev/api/v1/auth/drive-token', {
    method: 'POST',
    headers: { Authorization: bearer },
  })
  assertEquals(dt1.status, 200)

  // Sync heartbeat & rollback warning detection
  const hb1 = await app.request('https://henyali-test.deno.dev/api/v1/account/sync-heartbeat', {
    method: 'POST',
    headers: { Authorization: bearer, 'Content-Type': 'application/json' },
    body: JSON.stringify({
      drive_file_id: 'file-123',
      revision: 5,
      ciphertext_sha256: 'a'.repeat(64),
      byte_size: 4096,
      has_prev_backup: true,
    }),
  })
  assertEquals(hb1.status, 200)
  assertEquals((await hb1.json()).rollback_warning, false)

  const hbRollback = await app.request('https://henyali-test.deno.dev/api/v1/account/sync-heartbeat', {
    method: 'POST',
    headers: { Authorization: bearer, 'Content-Type': 'application/json' },
    body: JSON.stringify({
      drive_file_id: 'file-123',
      revision: 2,
      ciphertext_sha256: 'b'.repeat(64),
      byte_size: 2048,
      has_prev_backup: false,
    }),
  })
  assertEquals(hbRollback.status, 200)
  const hbRbJson = await hbRollback.json()
  assertEquals(hbRbJson.rollback_warning, true)
  assertEquals(hbRbJson.expected_revision, 5)

  // Recovery kit confirmation works without transmitting any key
  const rk = await app.request('https://henyali-test.deno.dev/api/v1/account/recovery-kit-confirm', {
    method: 'POST',
    headers: { Authorization: bearer },
  })
  assertEquals(rk.status, 200)

  // Web login -> revoke desktop device -> desktop immediately gets 401 DEVICE_REVOKED
  const webStart = await app.request('https://henyali-test.deno.dev/auth/google/start?next=/account')
  const webOAuthCookie = extractCookie(webStart, 'henyali_oauth_state')
  const webState = new URL(webStart.headers.get('location')!).searchParams.get('state')!
  const webCb = await app.request(
    `https://henyali-test.deno.dev/auth/google/callback?code=g-code-web&state=${encodeURIComponent(webState)}`,
    { headers: { Cookie: webOAuthCookie } },
  )
  assertEquals(webCb.status, 302)
  assertEquals(webCb.headers.get('location'), '/account')
  const webSessionCookie = extractCookie(webCb, 'henyali_session')
  assert(webSessionCookie.startsWith('henyali_session='))

  // CSRF check rejects cross-origin cookie mutation
  const csrfFail = await app.request('https://henyali-test.deno.dev/api/v1/account/revoke-all', {
    method: 'POST',
    headers: { Cookie: webSessionCookie, Origin: 'https://evil.example' },
  })
  assertEquals(csrfFail.status, 403)

  // Same-origin revocation of desktop device succeeds
  const revokeRes = await app.request(
    `https://henyali-test.deno.dev/api/v1/account/devices/${exJson.device_id}`,
    {
      method: 'DELETE',
      headers: { Cookie: webSessionCookie, Origin: 'https://henyali-test.deno.dev' },
    },
  )
  assertEquals(revokeRes.status, 200)

  // Revoked desktop immediately rejected with 401 DEVICE_REVOKED
  const revokedTokenRes = await app.request('https://henyali-test.deno.dev/api/v1/auth/drive-token', {
    method: 'POST',
    headers: { Authorization: bearer },
  })
  assertEquals(revokedTokenRes.status, 401)
  assertEquals((await revokedTokenRes.json()).error, 'DEVICE_REVOKED')

  // Full account deletion revokes Google token and wipes all user records
  const delRes = await app.request('https://henyali-test.deno.dev/api/v1/account', {
    method: 'DELETE',
    headers: { Cookie: webSessionCookie, Origin: 'https://henyali-test.deno.dev' },
  })
  assertEquals(delRes.status, 200)
  assert(mockGoogle.revokedTokens.includes('mock-google-refresh-xyz'))

  const meAfter = await app.request('https://henyali-test.deno.dev/api/v1/auth/me', {
    headers: { Cookie: webSessionCookie },
  })
  assertEquals((await meAfter.json()).authenticated, false)
})

Deno.test('Invite-only allowlist rejects unauthorized accounts with 403 and stores zero records', async () => {
  const store = new InMemoryCloudStore()
  const mockGoogle = createMockGoogle()
  const app = createCloudAuthApp(
    testConfig({ ALLOW_PUBLIC_SIGNUP: 'false', ALLOWED_EMAILS: 'owner@example.com', ALLOWED_DOMAINS: '' }),
    store,
    mockGoogle.provider,
  )

  const startRes = await app.request('https://henyali-test.deno.dev/auth/google/start?next=/account')
  const oauthCookie = extractCookie(startRes, 'henyali_oauth_state')
  const state = new URL(startRes.headers.get('location')!).searchParams.get('state')!

  // mockGoogle returns ali@example.com which is NOT in ALLOWED_EMAILS=owner@example.com
  const cbRes = await app.request(
    `https://henyali-test.deno.dev/auth/google/callback?code=g-code-blocked&state=${encodeURIComponent(state)}`,
    { headers: { Cookie: oauthCookie } },
  )
  assertEquals(cbRes.status, 403)
  const html = await cbRes.text()
  assert(html.includes('Private Invite-Only Instance'))
  assert(html.includes('https://madlybong.github.io/henyali/guide/self-hosting'))
  assert(mockGoogle.revokedTokens.includes('mock-google-refresh-xyz'))
  assertEquals(await store.getUserById('google-sub-12345'), null)
  assertEquals(extractCookie(cbRes, 'henyali_session'), '')

  // Domain allowlist allows ali@example.com
  const domainApp = createCloudAuthApp(
    testConfig({ ALLOW_PUBLIC_SIGNUP: 'false', ALLOWED_EMAILS: '', ALLOWED_DOMAINS: 'example.com' }),
    store,
    mockGoogle.provider,
  )
  const s2 = await domainApp.request('https://henyali-test.deno.dev/auth/google/start?next=/account')
  const c2 = extractCookie(s2, 'henyali_oauth_state')
  const st2 = new URL(s2.headers.get('location')!).searchParams.get('state')!
  const cb2 = await domainApp.request(
    `https://henyali-test.deno.dev/auth/google/callback?code=g-code-ok&state=${encodeURIComponent(st2)}`,
    { headers: { Cookie: c2 } },
  )
  assertEquals(cb2.status, 302)
  assert(extractCookie(cb2, 'henyali_session').startsWith('henyali_session='))
})
