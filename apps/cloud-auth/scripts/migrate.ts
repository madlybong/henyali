import { neon } from '@neondatabase/serverless'

const databaseUrl = Deno.env.get('DATABASE_URL')
if (!databaseUrl) {
  console.error('ERROR: DATABASE_URL environment variable is required to run migrations.')
  Deno.exit(1)
}

const sqlPath = new URL('../sql/001_init.sql', import.meta.url)
const migrationSql = await Deno.readTextFile(sqlPath)

const sql = neon(databaseUrl)
const statements = migrationSql
  .split(/;\s*\r?\n/)
  .map((s) => s.trim())
  .filter((s) => s.length > 0 && !s.startsWith('--'))

for (const stmt of statements) {
  await sql(stmt)
}

console.log(`Applied ${statements.length} SQL statements from 001_init.sql successfully.`)
