import { argon2id } from 'hash-wasm'

export const AES_256_KEY_BYTES = 32
export const AES_GCM_IV_BYTES = 12
export const AES_GCM_TAG_BYTES = 16
export const DEFAULT_SALT_BYTES = 32
export const RECOVERY_KEY_BYTES = 32

const CROCKFORD_ALPHABET = '0123456789ABCDEFGHJKMNPQRSTVWXYZ'

export function randomBytes(count: number): Uint8Array {
  const out = new Uint8Array(count)
  crypto.getRandomValues(out)
  return out
}

export function secureWipe(buf: Uint8Array | null | undefined): void {
  if (buf) buf.fill(0)
}

export function constantTimeEqual(a: Uint8Array, b: Uint8Array): boolean {
  if (a.length !== b.length) return false
  let diff = 0
  for (let i = 0; i < a.length; i++) {
    diff |= (a[i] ?? 0) ^ (b[i] ?? 0)
  }
  return diff === 0
}

export function utf8Encode(text: string): Uint8Array {
  return new TextEncoder().encode(text)
}

export function utf8Decode(bytes: Uint8Array): string {
  return new TextDecoder('utf-8', { fatal: true }).decode(bytes)
}

export function bytesToArrayBuffer(bytes: Uint8Array): ArrayBuffer {
  const copy = new Uint8Array(bytes.byteLength)
  copy.set(bytes)
  return copy.buffer
}

export function base64Encode(bytes: Uint8Array): string {
  let binary = ''
  const chunkSize = 0x8000
  for (let i = 0; i < bytes.length; i += chunkSize) {
    const chunk = bytes.subarray(i, i + chunkSize)
    binary += String.fromCharCode(...chunk)
  }
  return btoa(binary)
}

export function base64Decode(b64: string): Uint8Array {
  const normalized = b64.replace(/-/g, '+').replace(/_/g, '/').replace(/\s+/g, '')
  const padded = normalized.padEnd(Math.ceil(normalized.length / 4) * 4, '=')
  const binary = atob(padded)
  const out = new Uint8Array(binary.length)
  for (let i = 0; i < binary.length; i++) {
    out[i] = binary.charCodeAt(i)
  }
  return out
}

export function hexEncode(bytes: Uint8Array): string {
  return Array.from(bytes, (b) => b.toString(16).padStart(2, '0')).join('')
}

export function hexDecode(hex: string): Uint8Array {
  if (hex.length % 2 !== 0) throw new Error('Invalid hex length')
  const out = new Uint8Array(hex.length / 2)
  for (let i = 0; i < out.length; i++) {
    out[i] = parseInt(hex.slice(i * 2, i * 2 + 2), 16)
  }
  return out
}

export function generateUuidV4(): string {
  if (typeof crypto.randomUUID === 'function') {
    return crypto.randomUUID()
  }
  const b = randomBytes(16)
  b[6] = ((b[6] ?? 0) & 0x0f) | 0x40
  b[8] = ((b[8] ?? 0) & 0x3f) | 0x80
  const h = hexEncode(b)
  return `${h.slice(0, 8)}-${h.slice(8, 12)}-${h.slice(12, 16)}-${h.slice(16, 20)}-${h.slice(20)}`
}

export function utcNowIso8601(): string {
  return new Date().toISOString()
}

export async function sha256(data: Uint8Array): Promise<Uint8Array> {
  const digest = await crypto.subtle.digest('SHA-256', bytesToArrayBuffer(data))
  return new Uint8Array(digest)
}

export async function argon2idDerive(
  password: string,
  salt: Uint8Array,
  memoryKib: number,
  iterations: number,
  parallelism: number,
  outputBytes = AES_256_KEY_BYTES,
): Promise<Uint8Array> {
  return await argon2id({
    password,
    salt,
    memorySize: memoryKib,
    iterations,
    parallelism,
    hashLength: outputBytes,
    outputType: 'binary',
  })
}

export async function pbkdf2Sha256Derive(
  password: string,
  salt: Uint8Array,
  iterations: number,
  outputBytes = AES_256_KEY_BYTES,
): Promise<Uint8Array> {
  const baseKey = await crypto.subtle.importKey(
    'raw',
    bytesToArrayBuffer(utf8Encode(password)),
    'PBKDF2',
    false,
    ['deriveBits'],
  )
  const bits = await crypto.subtle.deriveBits(
    {
      name: 'PBKDF2',
      hash: 'SHA-256',
      salt: bytesToArrayBuffer(salt),
      iterations,
    },
    baseKey,
    outputBytes * 8,
  )
  return new Uint8Array(bits)
}

export async function hkdfSha256Derive(
  ikm: Uint8Array,
  salt: Uint8Array,
  info: string | Uint8Array,
  outputBytes = AES_256_KEY_BYTES,
): Promise<Uint8Array> {
  const baseKey = await crypto.subtle.importKey(
    'raw',
    bytesToArrayBuffer(ikm),
    'HKDF',
    false,
    ['deriveBits'],
  )
  const infoBytes = typeof info === 'string' ? utf8Encode(info) : info
  const bits = await crypto.subtle.deriveBits(
    {
      name: 'HKDF',
      hash: 'SHA-256',
      salt: bytesToArrayBuffer(salt),
      info: bytesToArrayBuffer(infoBytes),
    },
    baseKey,
    outputBytes * 8,
  )
  return new Uint8Array(bits)
}

export async function aes256GcmEncrypt(
  key: Uint8Array,
  iv: Uint8Array,
  aad: Uint8Array,
  plaintext: Uint8Array,
): Promise<Uint8Array> {
  if (key.length !== AES_256_KEY_BYTES) throw new Error('AES-256-GCM key must be 32 bytes')
  if (iv.length !== AES_GCM_IV_BYTES) throw new Error('AES-256-GCM IV must be 12 bytes')
  const cryptoKey = await crypto.subtle.importKey('raw', bytesToArrayBuffer(key), 'AES-GCM', false, ['encrypt'])
  const ct = await crypto.subtle.encrypt(
    {
      name: 'AES-GCM',
      iv: bytesToArrayBuffer(iv),
      additionalData: bytesToArrayBuffer(aad),
      tagLength: 128,
    },
    cryptoKey,
    bytesToArrayBuffer(plaintext),
  )
  return new Uint8Array(ct)
}

export async function aes256GcmDecrypt(
  key: Uint8Array,
  iv: Uint8Array,
  aad: Uint8Array,
  ciphertextWithTag: Uint8Array,
): Promise<Uint8Array | null> {
  if (key.length !== AES_256_KEY_BYTES || iv.length !== AES_GCM_IV_BYTES) return null
  if (ciphertextWithTag.length < AES_GCM_TAG_BYTES) return null
  try {
    const cryptoKey = await crypto.subtle.importKey('raw', bytesToArrayBuffer(key), 'AES-GCM', false, ['decrypt'])
    const pt = await crypto.subtle.decrypt(
      {
        name: 'AES-GCM',
        iv: bytesToArrayBuffer(iv),
        additionalData: bytesToArrayBuffer(aad),
        tagLength: 128,
      },
      cryptoKey,
      bytesToArrayBuffer(ciphertextWithTag),
    )
    return new Uint8Array(pt)
  } catch {
    return null
  }
}

export async function gzipCompress(input: Uint8Array): Promise<Uint8Array> {
  const cs = new CompressionStream('gzip')
  const writer = cs.writable.getWriter()
  void writer.write(bytesToArrayBuffer(input))
  void writer.close()
  const resp = new Response(cs.readable)
  return new Uint8Array(await resp.arrayBuffer())
}

export async function gzipDecompress(
  input: Uint8Array,
  maxOutputBytes = 64 * 1024 * 1024,
): Promise<Uint8Array> {
  const ds = new DecompressionStream('gzip')
  const writer = ds.writable.getWriter()
  void writer.write(bytesToArrayBuffer(input))
  void writer.close()

  const reader = ds.readable.getReader()
  const chunks: Uint8Array[] = []
  let total = 0
  while (true) {
    const { done, value } = await reader.read()
    if (done) break
    total += value.byteLength
    if (total > maxOutputBytes) {
      await reader.cancel()
      throw new Error('gzip payload exceeded maximum decompressed size limit')
    }
    chunks.push(value)
  }
  const out = new Uint8Array(total)
  let offset = 0
  for (const c of chunks) {
    out.set(c, offset)
    offset += c.byteLength
  }
  return out
}

function crockfordEncodeRaw(bytes: Uint8Array): string {
  let out = ''
  let buffer = 0
  let bits = 0
  for (const b of bytes) {
    buffer = (buffer << 8) | b
    bits += 8
    while (bits >= 5) {
      bits -= 5
      out += CROCKFORD_ALPHABET[(buffer >> bits) & 0x1f]
    }
  }
  if (bits > 0) {
    out += CROCKFORD_ALPHABET[(buffer << (5 - bits)) & 0x1f]
  }
  return out
}

function crockfordValue(ch: string): number {
  const u = ch.toUpperCase()
  if (u === 'O') return 0
  if (u === 'I' || u === 'L') return 1
  return CROCKFORD_ALPHABET.indexOf(u)
}

function crockfordDecodeRaw(text: string): Uint8Array | null {
  const out: number[] = []
  let buffer = 0
  let bits = 0
  for (const ch of text) {
    const v = crockfordValue(ch)
    if (v < 0) return null
    buffer = (buffer << 5) | v
    bits += 5
    if (bits >= 8) {
      bits -= 8
      out.push((buffer >> bits) & 0xff)
    }
  }
  return new Uint8Array(out)
}

export async function formatRecoveryKey(keyBytes: Uint8Array): Promise<string> {
  if (keyBytes.length !== RECOVERY_KEY_BYTES) {
    throw new Error('Recovery key must be 32 bytes')
  }
  const digest = await sha256(keyBytes)
  const csumBytes = new Uint8Array([digest[0] ?? 0, digest[1] ?? 0, (digest[2] ?? 0) & 0xf0])
  const combined = crockfordEncodeRaw(keyBytes) + crockfordEncodeRaw(csumBytes).slice(0, 4)
  const groups: string[] = []
  for (let i = 0; i < combined.length; i += 4) {
    groups.push(combined.slice(i, i + 4))
  }
  return groups.join('-')
}

export async function parseRecoveryKey(formatted: string): Promise<Uint8Array | null> {
  const clean = formatted.replace(/[-\s]/g, '')
  if (clean.length !== 56) return null
  const keyPart = clean.slice(0, 52)
  const csumPart = clean.slice(52, 56)
  const decoded = crockfordDecodeRaw(keyPart)
  if (!decoded || decoded.length !== RECOVERY_KEY_BYTES) return null

  const digest = await sha256(decoded)
  const csumBytes = new Uint8Array([digest[0] ?? 0, digest[1] ?? 0, (digest[2] ?? 0) & 0xf0])
  const expected = crockfordEncodeRaw(csumBytes).slice(0, 4)

  let normalized = ''
  for (const ch of csumPart) {
    const v = crockfordValue(ch)
    if (v < 0) return null
    normalized += CROCKFORD_ALPHABET[v]
  }
  if (!constantTimeEqual(utf8Encode(normalized), utf8Encode(expected))) return null
  return decoded
}
