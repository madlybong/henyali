import type { MiddlewareHandler } from 'hono'
import type { CloudAuthConfig } from '../config.ts'
import { hashClientIp } from '../crypto.ts'

export function getClientIp(req: Request): string {
  const cf = req.headers.get('cf-connecting-ip')
  if (cf) return cf.trim()
  const xff = req.headers.get('x-forwarded-for')
  if (xff) return xff.split(',')[0]?.trim() ?? ''
  return req.headers.get('x-real-ip')?.trim() ?? '127.0.0.1'
}

export function getClientRegion(req: Request): string {
  return (
    req.headers.get('cf-ipcountry') ??
    req.headers.get('x-vercel-ip-country') ??
    req.headers.get('x-country-code') ??
    ''
  ).slice(0, 16)
}

export function securityHeadersMiddleware(config: CloudAuthConfig): MiddlewareHandler {
  return async (c, next) => {
    await next()
    const path = new URL(c.req.url).pathname
    const isAppPortal = path === '/vault' || path.startsWith('/vault/') || path === '/account' || path.startsWith('/account/')

    c.header('X-Content-Type-Options', 'nosniff')
    c.header('X-Frame-Options', 'DENY')
    c.header('Referrer-Policy', 'no-referrer')
    c.header('Permissions-Policy', 'camera=(), microphone=(), geolocation=(), payment=()')

    if (config.isSecureCookie) {
      c.header('Strict-Transport-Security', 'max-age=63072000; includeSubDomains; preload')
    }

    if (isAppPortal) {
      c.header(
        'Content-Security-Policy',
        "default-src 'self'; script-src 'self' 'wasm-unsafe-eval'; style-src 'self' 'unsafe-inline'; img-src 'self' data: https://lh3.googleusercontent.com; font-src 'self' data:; connect-src 'self' https://www.googleapis.com https://oauth2.googleapis.com; object-src 'none'; base-uri 'self'; frame-ancestors 'none'",
      )
    } else if (!path.startsWith('/api/')) {
      c.header(
        'Content-Security-Policy',
        "default-src 'self'; script-src 'none'; style-src 'self' 'unsafe-inline'; img-src 'self' data:; object-src 'none'; base-uri 'self'; frame-ancestors 'none'",
      )
    }
  }
}

export function csrfProtectionMiddleware(config: CloudAuthConfig): MiddlewareHandler {
  return async (c, next) => {
    const method = c.req.method.toUpperCase()
    if (method === 'GET' || method === 'HEAD' || method === 'OPTIONS') {
      return await next()
    }
    const authHeader = c.req.header('authorization') ?? ''
    if (authHeader.startsWith('Bearer ')) {
      // Bearer token requests from desktop/API clients are not vulnerable to cookie CSRF.
      return await next()
    }
    // Desktop one-time PKCE exchange is unauthenticated and protected by code_verifier.
    const path = new URL(c.req.url).pathname
    if (path === '/api/v1/auth/desktop/exchange') {
      return await next()
    }
    const origin = c.req.header('origin')
    const hasCookie = (c.req.header('cookie') ?? '').includes('henyali_session=')
    if (hasCookie) {
      if (!origin || origin !== config.appOrigin) {
        return c.json({ error: 'CSRF_ORIGIN_MISMATCH', message: 'Cross-origin request rejected.' }, 403)
      }
    } else if (origin && origin !== config.appOrigin) {
      return c.json({ error: 'CSRF_ORIGIN_MISMATCH', message: 'Cross-origin request rejected.' }, 403)
    }
    return await next()
  }
}

interface RateBucket {
  timestamps: number[]
}

export function createRateLimiter(config: CloudAuthConfig, maxRequests = 60, windowMs = 60_000): MiddlewareHandler {
  const buckets = new Map<string, RateBucket>()

  return async (c, next) => {
    const ipHash = await hashClientIp(getClientIp(c.req.raw), config.sessionSigningSecret)
    const now = Date.now()
    const cutoff = now - windowMs
    const bucket = buckets.get(ipHash) ?? { timestamps: [] }
    bucket.timestamps = bucket.timestamps.filter((t) => t > cutoff)

    if (bucket.timestamps.length >= maxRequests) {
      return c.json(
        { error: 'RATE_LIMITED', message: 'Too many requests. Please try again in a moment.' },
        429,
      )
    }

    bucket.timestamps.push(now)
    buckets.set(ipHash, bucket)

    // Periodic lazy pruning to prevent unbounded growth in long-lived isolates
    if (buckets.size > 2000) {
      for (const [k, v] of buckets) {
        if (v.timestamps.every((t) => t <= cutoff)) buckets.delete(k)
      }
    }

    return await next()
  }
}
