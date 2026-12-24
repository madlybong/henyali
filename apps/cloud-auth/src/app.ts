import { Hono } from 'hono'
import type { CloudAuthConfig } from './config.ts'
import type { GoogleOAuthProvider } from './google_oauth.ts'
import {
  createRateLimiter,
  csrfProtectionMiddleware,
  securityHeadersMiddleware,
} from './middleware/security.ts'
import { createAccountRoutes } from './routes/account.ts'
import { createAuthRoutes } from './routes/auth.ts'
import { createPublicRoutes } from './routes/public.ts'
import type { CloudStore } from './store.ts'

const MIME_BY_EXT: Record<string, string> = {
  '.html': 'text/html; charset=utf-8',
  '.js': 'application/javascript; charset=utf-8',
  '.mjs': 'application/javascript; charset=utf-8',
  '.css': 'text/css; charset=utf-8',
  '.json': 'application/json; charset=utf-8',
  '.svg': 'image/svg+xml',
  '.png': 'image/png',
  '.jpg': 'image/jpeg',
  '.jpeg': 'image/jpeg',
  '.woff2': 'font/woff2',
  '.wasm': 'application/wasm',
  '.ico': 'image/x-icon',
}

function getContentType(path: string): string {
  const dot = path.lastIndexOf('.')
  if (dot < 0) return 'application/octet-stream'
  return MIME_BY_EXT[path.slice(dot).toLowerCase()] ?? 'application/octet-stream'
}

function normalizeSafeAssetPath(rawPath: string): string | null {
  const clean = rawPath.replace(/\\/g, '/')
  if (clean.includes('..') || clean.includes('\0')) return null
  return clean.replace(/^\/+/, '')
}

async function tryServeFile(baseDir: string, relativePath: string): Promise<Response | null> {
  const safe = normalizeSafeAssetPath(relativePath)
  if (!safe) return null
  try {
    const full = `${baseDir.replace(/[\\/]+$/, '')}/${safe}`
    const data = await Deno.readFile(full)
    return new Response(data, {
      status: 200,
      headers: {
        'Content-Type': getContentType(safe),
        'Cache-Control': safe.startsWith('assets/')
          ? 'public, max-age=31536000, immutable'
          : 'no-cache',
      },
    })
  } catch {
    return null
  }
}

export function createCloudAuthApp(
  config: CloudAuthConfig,
  store: CloudStore,
  google: GoogleOAuthProvider,
): Hono {
  const app = new Hono()

  app.use('*', securityHeadersMiddleware(config))
  app.use('/auth/*', createRateLimiter(config, 40, 60_000))
  app.use('/api/v1/auth/*', createRateLimiter(config, 90, 60_000))
  app.use('/api/*', csrfProtectionMiddleware(config))

  app.get('/healthz', (c) => c.json({ ok: true, service: 'henyali-cloud-auth' }))

  app.route('/', createPublicRoutes(config))
  app.route('/', createAuthRoutes(config, store, google))
  app.route('/', createAccountRoutes(config, store, google))

  // Serve built Vue 3 SPA assets for /account and /vault portals
  app.get('/assets/*', async (c) => {
    const path = new URL(c.req.url).pathname
    const res = await tryServeFile(config.webDistDir, path)
    return res ?? c.text('Asset not found', 404)
  })

  app.get('/favicon.svg', async (c) => {
    const res = await tryServeFile(config.webDistDir, 'favicon.svg')
    return res ?? c.body(null, 204)
  })

  const serveSpa = async () => {
    const res = await tryServeFile(config.webDistDir, 'index.html')
    if (res) return res
    return new Response(
      '<!doctype html><html><body style="font-family:system-ui;padding:40px"><h1>Henyali Web Portal</h1><p>Build <code>web/dist</code> with <code>pnpm build</code> to serve the Security Portal and Emergency Web Vault.</p></body></html>',
      { status: 200, headers: { 'Content-Type': 'text/html; charset=utf-8' } },
    )
  }

  app.get('/account', serveSpa)
  app.get('/account/*', serveSpa)
  app.get('/vault', serveSpa)
  app.get('/vault/*', serveSpa)

  return app
}
