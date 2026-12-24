import { describe, expect, it } from 'vitest'
import { GoogleDriveDirectTransport } from './googleDriveDirectTransport'

describe('GoogleDriveDirectTransport (zero-knowledge browser unlock)', () => {
  it('creates, saves, syncs directly to googleapis.com with Bearer token (never ?key=), and posts metadata heartbeat only', async () => {
    const calls: Array<{ url: string; method: string; auth: string | null; bodyText?: string }> = []
    let storedDriveBlob: Uint8Array | null = null

    const mockFetch = (async (input: RequestInfo | URL, init?: RequestInit) => {
      const url = typeof input === 'string' ? input : input.toString()
      const headers = new Headers(init?.headers)
      const method = init?.method ?? 'GET'
      const record = {
        url,
        method,
        auth: headers.get('Authorization'),
        bodyText: typeof init?.body === 'string' ? init.body : undefined,
      }
      calls.push(record)

      if (url.endsWith('/api/v1/auth/drive-token')) {
        return new Response(
          JSON.stringify({ access_token: 'ya29.mock-drive', expires_at_unix: Math.floor(Date.now() / 1000) + 3600 }),
          { status: 200, headers: { 'Content-Type': 'application/json' } },
        )
      }
      if (url.endsWith('/api/v1/account/sync-heartbeat')) {
        return new Response(
          JSON.stringify({ ok: true, rollback_warning: false, expected_revision: 1 }),
          { status: 200, headers: { 'Content-Type': 'application/json' } },
        )
      }
      if (url.startsWith('https://www.googleapis.com/upload/drive/v3/files')) {
        expect(url.includes('key=')).toBe(false)
        expect(headers.get('Authorization')).toBe('Bearer ya29.mock-drive')
        const form = init?.body as FormData
        const fileBlob = form.get('file') as Blob
        storedDriveBlob = new Uint8Array(await fileBlob.arrayBuffer())
        return new Response(
          JSON.stringify({ id: 'drive-file-1', name: 'vault.v1.enc', size: String(storedDriveBlob.byteLength) }),
          { status: 200, headers: { 'Content-Type': 'application/json', ETag: '"etag-1"' } },
        )
      }
      if (url.includes('spaces=appDataFolder')) {
        return new Response(
          JSON.stringify({ files: storedDriveBlob ? [{ id: 'drive-file-1', name: 'vault.v1.enc' }] : [] }),
          { status: 200, headers: { 'Content-Type': 'application/json' } },
        )
      }
      if (url.includes('/drive-file-1?alt=media') && storedDriveBlob) {
        return new Response(storedDriveBlob.slice().buffer, {
          status: 200,
          headers: { ETag: '"etag-1"' },
        })
      }
      return new Response('not found', { status: 404 })
    }) as typeof fetch

    const transport = new GoogleDriveDirectTransport('https://henyali.test', mockFetch)
    const created = await transport.createVault('strong-test-passphrase-123')
    expect(created.document.vault_id.length).toBeGreaterThan(10)
    expect(storedDriveBlob).not.toBeNull()

    // Ensure heartbeat never contains plaintext, passphrase, or recovery key
    const hb = calls.find((c) => c.url.endsWith('/api/v1/account/sync-heartbeat'))
    expect(hb).toBeDefined()
    expect(hb!.bodyText).not.toContain('strong-test-passphrase-123')
    expect(hb!.bodyText).not.toContain(created.recovery_key)
    const hbJson = JSON.parse(hb!.bodyText!) as Record<string, unknown>
    expect(Object.keys(hbJson).sort()).toEqual([
      'byte_size',
      'ciphertext_sha256',
      'drive_file_id',
      'has_prev_backup',
      'revision',
    ])

    // Fresh transport simulates opening on another browser / after PC dies
    const transport2 = new GoogleDriveDirectTransport('https://henyali.test', mockFetch)
    const unlocked = await transport2.unlockVault('strong-test-passphrase-123', 'password')
    expect(unlocked.document.vault_id).toBe(created.document.vault_id)
  })
})
