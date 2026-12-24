import type { CloudAuthConfig } from './config.ts'
import { base64UrlToBytes } from './crypto.ts'

export interface GoogleUserClaims {
  sub: string
  email: string
  name: string
  picture: string
}

export interface GoogleTokenResponse {
  access_token: string
  refresh_token?: string
  id_token?: string
  expires_in: number
  scope?: string
}

export interface GoogleOAuthProvider {
  exchangeCode(input: {
    code: string
    redirectUri: string
    codeVerifier?: string
  }): Promise<{ ok: true; tokens: GoogleTokenResponse; user: GoogleUserClaims } | { ok: false; error: string }>

  refreshAccessToken(
    refreshToken: string,
  ): Promise<{ ok: true; access_token: string; expires_in: number } | { ok: false; error_code: string; error: string }>

  revokeToken(token: string): Promise<void>
}

export function parseIdTokenClaims(idToken: string): GoogleUserClaims | null {
  const parts = idToken.split('.')
  if (parts.length < 2 || !parts[1]) return null
  try {
    const json = new TextDecoder().decode(base64UrlToBytes(parts[1]))
    const parsed = JSON.parse(json) as Record<string, unknown>
    const sub = typeof parsed['sub'] === 'string' ? parsed['sub'] : ''
    if (!sub) return null
    return {
      sub,
      email: typeof parsed['email'] === 'string' ? parsed['email'] : '',
      name: typeof parsed['name'] === 'string' ? parsed['name'] : '',
      picture: typeof parsed['picture'] === 'string' ? parsed['picture'] : '',
    }
  } catch {
    return null
  }
}

export class FetchGoogleOAuthProvider implements GoogleOAuthProvider {
  constructor(private readonly config: CloudAuthConfig) {}

  async exchangeCode(input: {
    code: string
    redirectUri: string
    codeVerifier?: string
  }): Promise<{ ok: true; tokens: GoogleTokenResponse; user: GoogleUserClaims } | { ok: false; error: string }> {
    const body = new URLSearchParams({
      grant_type: 'authorization_code',
      code: input.code,
      client_id: this.config.googleClientId,
      client_secret: this.config.googleClientSecret,
      redirect_uri: input.redirectUri,
    })
    if (input.codeVerifier) {
      body.set('code_verifier', input.codeVerifier)
    }

    const res = await fetch(this.config.googleTokenEndpoint, {
      method: 'POST',
      headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
      body: body.toString(),
    })
    if (!res.ok) {
      return { ok: false, error: `Google token exchange failed (HTTP ${res.status})` }
    }
    const tokens = (await res.json()) as GoogleTokenResponse
    let user = tokens.id_token ? parseIdTokenClaims(tokens.id_token) : null
    if (!user) {
      const uRes = await fetch(this.config.googleUserinfoEndpoint, {
        headers: { Authorization: `Bearer ${tokens.access_token}` },
      })
      if (!uRes.ok) {
        return { ok: false, error: `Google userinfo failed (HTTP ${uRes.status})` }
      }
      const uJson = (await uRes.json()) as Record<string, unknown>
      const sub = typeof uJson['sub'] === 'string' ? uJson['sub'] : ''
      if (!sub) return { ok: false, error: 'Google account missing subject identifier' }
      user = {
        sub,
        email: typeof uJson['email'] === 'string' ? uJson['email'] : '',
        name: typeof uJson['name'] === 'string' ? uJson['name'] : '',
        picture: typeof uJson['picture'] === 'string' ? uJson['picture'] : '',
      }
    }
    return { ok: true, tokens, user }
  }

  async refreshAccessToken(
    refreshToken: string,
  ): Promise<{ ok: true; access_token: string; expires_in: number } | { ok: false; error_code: string; error: string }> {
    const body = new URLSearchParams({
      grant_type: 'refresh_token',
      client_id: this.config.googleClientId,
      client_secret: this.config.googleClientSecret,
      refresh_token: refreshToken,
    })
    const res = await fetch(this.config.googleTokenEndpoint, {
      method: 'POST',
      headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
      body: body.toString(),
    })
    if (!res.ok) {
      let errCode = 'GOOGLE_TOKEN_ERROR'
      let errMsg = `Google refresh failed (HTTP ${res.status})`
      try {
        const json = (await res.json()) as Record<string, unknown>
        if (json['error'] === 'invalid_grant') {
          errCode = 'GOOGLE_REAUTH_REQUIRED'
          errMsg = 'Google Drive permission expired or was revoked. Please sign in again.'
        }
      } catch {
        // Keep generic message
      }
      return { ok: false, error_code: errCode, error: errMsg }
    }
    const json = (await res.json()) as { access_token: string; expires_in?: number }
    return {
      ok: true,
      access_token: json.access_token,
      expires_in: json.expires_in ?? 3600,
    }
  }

  async revokeToken(token: string): Promise<void> {
    if (!token) return
    try {
      await fetch(this.config.googleRevokeEndpoint, {
        method: 'POST',
        headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
        body: new URLSearchParams({ token }).toString(),
      })
    } catch {
      // Best-effort revocation
    }
  }
}
