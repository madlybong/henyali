export interface CloudAuthConfig {
  appBaseUrl: string
  appOrigin: string
  docsBaseUrl: string
  port: number
  databaseUrl: string
  googleClientId: string
  googleClientSecret: string
  googleAuthEndpoint: string
  googleTokenEndpoint: string
  googleUserinfoEndpoint: string
  googleRevokeEndpoint: string
  tokenEncryptionKey: string
  sessionSigningSecret: string
  webDistDir: string
  isSecureCookie: boolean
  allowPublicSignup: boolean
  allowedEmails: string[]
  allowedDomains: string[]
}

function stripTrailingSlash(url: string): string {
  return url.replace(/\/+$/, '')
}

function parseList(raw: string | undefined): string[] {
  if (!raw) return []
  return raw
    .split(',')
    .map((s) => s.trim().toLowerCase())
    .filter((s) => s.length > 0)
}

function randomBase64Url(bytes = 32): string {
  const buf = new Uint8Array(bytes)
  crypto.getRandomValues(buf)
  let bin = ''
  for (const b of buf) bin += String.fromCharCode(b)
  return btoa(bin).replaceAll('+', '-').replaceAll('/', '_').replace(/=+$/, '')
}

/**
 * Fail-closed allowlist check for invite-only / personal deployments.
 * Public signup is disabled by default (ALLOW_PUBLIC_SIGNUP=false).
 */
export function isEmailAllowed(email: string, config: CloudAuthConfig): boolean {
  if (config.allowPublicSignup) return true
  const normalized = email.trim().toLowerCase()
  if (!normalized || !normalized.includes('@')) return false
  if (config.allowedEmails.includes(normalized)) return true
  const domain = normalized.split('@').pop() ?? ''
  return domain.length > 0 && config.allowedDomains.includes(domain)
}

export function loadConfig(env: (name: string) => string | undefined = (n) => Deno.env.get(n)): CloudAuthConfig {
  const port = Number.parseInt(env('PORT') ?? '8787', 10)
  const rawBase = stripTrailingSlash(env('APP_BASE_URL') ?? `http://127.0.0.1:${Number.isFinite(port) ? port : 8787}`)
  const parsed = new URL(rawBase)

  const databaseUrl = env('DATABASE_URL') ?? ''
  const isProdLike = parsed.protocol === 'https:' || databaseUrl.length > 0

  const tokenEncryptionKey = env('TOKEN_ENCRYPTION_KEY') ?? (isProdLike ? '' : randomBase64Url(32))
  const sessionSigningSecret = env('SESSION_SIGNING_SECRET') ?? (isProdLike ? '' : randomBase64Url(32))

  if (isProdLike && !tokenEncryptionKey) {
    throw new Error('TOKEN_ENCRYPTION_KEY is required when running with HTTPS or DATABASE_URL')
  }
  if (isProdLike && !sessionSigningSecret) {
    throw new Error('SESSION_SIGNING_SECRET is required when running with HTTPS or DATABASE_URL')
  }

  const allowPublicSignup = (env('ALLOW_PUBLIC_SIGNUP') ?? 'false').trim().toLowerCase() === 'true'

  return {
    appBaseUrl: rawBase,
    appOrigin: parsed.origin,
    docsBaseUrl: stripTrailingSlash(env('DOCS_BASE_URL') ?? 'https://madlybong.github.io/henyali'),
    port: Number.isFinite(port) ? port : 8787,
    databaseUrl,
    googleClientId: env('GOOGLE_CLIENT_ID') ?? '',
    googleClientSecret: env('GOOGLE_CLIENT_SECRET') ?? '',
    googleAuthEndpoint: env('GOOGLE_AUTH_ENDPOINT') ?? 'https://accounts.google.com/o/oauth2/v2/auth',
    googleTokenEndpoint: env('GOOGLE_TOKEN_ENDPOINT') ?? 'https://oauth2.googleapis.com/token',
    googleUserinfoEndpoint: env('GOOGLE_USERINFO_ENDPOINT') ?? 'https://openidconnect.googleapis.com/v1/userinfo',
    googleRevokeEndpoint: env('GOOGLE_REVOKE_ENDPOINT') ?? 'https://oauth2.googleapis.com/revoke',
    tokenEncryptionKey,
    sessionSigningSecret,
    webDistDir: env('WEB_DIST_DIR') ?? '../../web/dist',
    isSecureCookie: parsed.protocol === 'https:',
    allowPublicSignup,
    allowedEmails: parseList(env('ALLOWED_EMAILS')),
    allowedDomains: parseList(env('ALLOWED_DOMAINS')),
  }
}

export const GOOGLE_DRIVE_APPDATA_SCOPE =
  'openid email profile https://www.googleapis.com/auth/drive.appdata'
