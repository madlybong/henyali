import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs'
import { resolve } from 'node:path'
import { describe, expect, it } from 'vitest'
import {
  aes256GcmDecrypt,
  aes256GcmEncrypt,
  argon2idDerive,
  base64Decode,
  base64Encode,
  formatRecoveryKey,
  gzipCompress,
  gzipDecompress,
  hexDecode,
  hexEncode,
  hkdfSha256Derive,
  parseRecoveryKey,
  randomBytes,
  utf8Decode,
  utf8Encode,
} from './primitives'
import {
  createNewVaultKeys,
  rotatePasswordSlot,
  rotateRecoverySlot,
  sealEnvelope,
  unlockWithPassword,
  unlockWithRecoveryKey,
} from './vaultEnvelope'

const VECTORS_PATH = resolve(__dirname, '../../../tests/vectors/vault_v1_vectors.json')

describe('Browser Zero-Knowledge Crypto & Format v1', () => {
  it('matches RFC 5869 HKDF-SHA-256 test case 1', async () => {
    const ikm = hexDecode('0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b')
    const salt = hexDecode('000102030405060708090a0b0c')
    const infoBytes = hexDecode('f0f1f2f3f4f5f6f7f8f9')
    const okm = await hkdfSha256Derive(ikm, salt, infoBytes, 42)
    expect(hexEncode(okm)).toBe(
      '3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf34007208d5b887185865',
    )
  })

  it('encrypts/decrypts AES-256-GCM and rejects tampering', async () => {
    const key = randomBytes(32)
    const iv = randomBytes(12)
    const aad = utf8Encode('avlt-header')
    const pt = utf8Encode('Top secret Henyali value')
    const ct = await aes256GcmEncrypt(key, iv, aad, pt)
    const dec = await aes256GcmDecrypt(key, iv, aad, ct)
    expect(dec).not.toBeNull()
    expect(utf8Decode(dec!)).toBe('Top secret Henyali value')

    ct[0] = (ct[0] ?? 0) ^ 0x01
    expect(await aes256GcmDecrypt(key, iv, aad, ct)).toBeNull()
  })

  it('round-trips gzip via native CompressionStream/DecompressionStream', async () => {
    const sample = 'KEY=VALUE\n'.repeat(200)
    const compressed = await gzipCompress(utf8Encode(sample))
    expect(compressed.length).toBeLessThan(sample.length)
    const restored = await gzipDecompress(compressed)
    expect(utf8Decode(restored)).toBe(sample)
  })

  it('encodes and validates Crockford Base32 Emergency Recovery Keys', async () => {
    const raw = randomBytes(32)
    const formatted = await formatRecoveryKey(raw)
    expect(formatted.length).toBe(56 + 13)
    const parsed = await parseRecoveryKey(formatted)
    expect(parsed).not.toBeNull()
    expect(hexEncode(parsed!)).toBe(hexEncode(raw))

    // Corrupt checksum
    const bad = formatted.slice(0, -1) + (formatted.endsWith('0') ? '1' : '0')
    expect(await parseRecoveryKey(bad)).toBeNull()
  })

  it('completes full VaultEnvelope lifecycle including rotation', async () => {
    const fast = { kdf: 'argon2id' as const, memoryKib: 1024, iterations: 2, parallelism: 1 }
    const { unlocked, formattedRecoveryKey } = await createNewVaultKeys('MasterPass#2026!', fast)
    const payload = JSON.stringify({ vault_id: unlocked.header.vault_id, items: [{ title: 'Prod API' }] })

    const blob = await sealEnvelope(unlocked.header, unlocked.dek, payload)
    const byPw = await unlockWithPassword(blob, 'MasterPass#2026!')
    expect(byPw?.plaintextJson).toBe(payload)
    expect(await unlockWithPassword(blob, 'Wrong')).toBeNull()

    const byRec = await unlockWithRecoveryKey(blob, formattedRecoveryKey)
    expect(byRec?.plaintextJson).toBe(payload)

    await rotatePasswordSlot(byPw!.unlocked.header, byPw!.unlocked.dek, 'NewPass!999', fast)
    const blob2 = await sealEnvelope(byPw!.unlocked.header, byPw!.unlocked.dek, payload)
    expect(await unlockWithPassword(blob2, 'MasterPass#2026!')).toBeNull()
    expect((await unlockWithPassword(blob2, 'NewPass!999'))?.plaintextJson).toBe(payload)

    const newRec = await rotateRecoverySlot(byPw!.unlocked.header, byPw!.unlocked.dek)
    const blob3 = await sealEnvelope(byPw!.unlocked.header, byPw!.unlocked.dek, payload)
    expect(await unlockWithRecoveryKey(blob3, formattedRecoveryKey)).toBeNull()
    expect((await unlockWithRecoveryKey(blob3, newRec))?.plaintextJson).toBe(payload)

    // FIPS PBKDF2-SHA256 slot
    const fips = await createNewVaultKeys('FipsVault#2026', {
      kdf: 'pbkdf2-sha256',
      pbkdf2Iterations: 10000,
    })
    const fipsBlob = await sealEnvelope(fips.unlocked.header, fips.unlocked.dek, payload)
    expect((await unlockWithPassword(fipsBlob, 'FipsVault#2026'))?.plaintextJson).toBe(payload)
  })

  it('generates and verifies shared cross-language golden vectors (TS <-> C++)', async () => {
    const salt = hexDecode('00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff')
    const derived = await argon2idDerive('henyali-cross-lang-test', salt, 1024, 2, 1, 32)
    const derivedHex = hexEncode(derived)

    mkdirSync(resolve(__dirname, '../../../tests/vectors'), { recursive: true })
    let doc: Record<string, unknown> = {}
    if (existsSync(VECTORS_PATH)) {
      doc = JSON.parse(readFileSync(VECTORS_PATH, 'utf8')) as Record<string, unknown>
    }

    doc['argon2id_vector'] = {
      password: 'henyali-cross-lang-test',
      salt_hex: hexEncode(salt),
      m_kib: 1024,
      t: 2,
      p: 1,
      expected_hex: derivedHex,
    }

    // Create/preserve deterministic TS-generated envelope for C++ to decrypt
    if (!doc['ts_envelope']) {
      const fast = { kdf: 'argon2id' as const, memoryKib: 1024, iterations: 2, parallelism: 1 }
      const { unlocked, formattedRecoveryKey } = await createNewVaultKeys('TS-to-CPP-Pass#2026', fast)
      const payload = JSON.stringify({
        schema_version: 1,
        vault_id: unlocked.header.vault_id,
        origin: 'typescript-webcrypto-hashwasm',
        secret: 'cross-language-verified',
      })
      const blob = await sealEnvelope(unlocked.header, unlocked.dek, payload)
      doc['ts_envelope'] = {
        password: 'TS-to-CPP-Pass#2026',
        recovery_key: formattedRecoveryKey,
        plaintext_json: payload,
        blob_b64: base64Encode(blob),
      }
      writeFileSync(VECTORS_PATH, JSON.stringify(doc, null, 2))
    }

    // Verify TS decrypts ts_envelope and (if present) cpp_envelope
    for (const key of ['ts_envelope', 'cpp_envelope']) {
      const entry = doc[key] as
        | { password: string; recovery_key: string; plaintext_json: string; blob_b64: string }
        | undefined
      if (!entry) continue
      const blob = base64Decode(entry.blob_b64)
      const byPw = await unlockWithPassword(blob, entry.password)
      expect(byPw).not.toBeNull()
      expect(byPw!.plaintextJson).toBe(entry.plaintext_json)
      const byRec = await unlockWithRecoveryKey(blob, entry.recovery_key)
      expect(byRec).not.toBeNull()
      expect(byRec!.plaintextJson).toBe(entry.plaintext_json)
    }
  })
})
