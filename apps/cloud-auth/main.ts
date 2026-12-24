import { createCloudAuthApp } from './src/app.ts'
import { loadConfig } from './src/config.ts'
import { NeonPostgresStore } from './src/db.ts'
import { FetchGoogleOAuthProvider } from './src/google_oauth.ts'
import { InMemoryCloudStore } from './src/store.ts'

const config = loadConfig()
const store = config.databaseUrl
  ? new NeonPostgresStore(config.databaseUrl)
  : new InMemoryCloudStore()

if (!config.databaseUrl) {
  console.warn('[henyali-cloud-auth] DATABASE_URL not set — running with ephemeral InMemoryCloudStore (local dev/smoke mode).')
}

const google = new FetchGoogleOAuthProvider(config)
const app = createCloudAuthApp(config, store, google)

console.log(`[henyali-cloud-auth] Listening on ${config.appBaseUrl} (port ${config.port})`)
Deno.serve({ port: config.port }, app.fetch)
