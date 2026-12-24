const encoder = new TextEncoder()
const decoder = new TextDecoder()

export function bytesToBase64Url(bytes: Uint8Array): string {
  let bin = ''
  for (const b of bytes) bin += String.fromCharCode(b)
  return btoa(bin).replaceAll('+', '-').replaceAll('/', '_').replace(/=+$/, '')
}

export function base64UrlToBytes(input: string): Uint8Array {
  const padded = input.replaceAll('-', '+').replaceAll('_', '/').padEnd(
    Math.ceil(input.length / 4) * 4,
    '=',
  )
  const bin = atob(padded)
  const out = new Uint8Array(bin.length)
  for (let i = 0; i < bin.length; i++) {
    out[i] = bin.charCodeAt(i)
  }
  return out
}

function toArrayBuffer(bytes: Uint8Array): ArrayBuffer {
  const copy = new Uint8Array(bytes.byteLength)
  copy.set(bytes)
  return copy.buffer
}

export function randomTokenBase64Url(byteLength = 32): string {
  const buf = new Uint8Array(byteLength)
  crypto.getRandomValues(buf)
  return bytesToBase64Url(buf)
}

export function timingSafeEqualBytes(a: Uint8Array, b: Uint8Array): boolean {
  if (a.length !== b.length) return false
  let diff = 0
  for (let i = 0; i < a.length; i++) {
    diff |= (a[i] ?? 0) ^ (b[i] ?? 0)
  }
  return diff === 0
}

export async function sha256Bytes(input: string): Promise<Uint8Array> {
  const digest = await crypto.subtle.digest('SHA-256', encoder.encode(input))
  return new Uint8Array(digest)
}

export async function sha256Base64Url(input: string): Promise<string> {
  return bytesToBase64Url(await sha256Bytes(input))
}

export async function sha256Hex(input: string): Promise<string> {
  const bytes = await sha256Bytes(input)
  let out = ''
  for (const b of bytes) out += b.toString(16).padStart(2, '0')
  return out
}

export async function verifyPkceS256(codeVerifier: string, expectedChallenge: string): Promise<boolean> {
  if (codeVerifier.length < 43 || codeVerifier.length > 128) return false
  if (!/^[A-Za-z0-9\-._~]+$/.test(codeVerifier)) return false
  const computed = await sha256Base64Url(codeVerifier)
  return timingSafeEqualBytes(encoder.encode(computed), encoder.encode(expectedChallenge))
}

async function importAesKey(base64urlKey: string, usage: KeyUsage[]): Promise<CryptoKey> {
  const raw = base64UrlToBytes(base64urlKey)
  if (raw.byteLength !== 32) {
    throw new Error('TOKEN_ENCRYPTION_KEY must decode to exactly 32 bytes (256-bit AES key)')
  }
  return await crypto.subtle.importKey('raw', toArrayBuffer(raw), { name: 'AES-GCM' }, false, usage)
}

export interface EncryptedBlob {
  ciphertextB64: string
  ivB64: string
}

export async function encryptSecret(plaintext: string, base64urlKey: string): Promise<EncryptedBlob> {
  const key = await importAesKey(base64urlKey, ['encrypt'])
  const iv = new Uint8Array(12)
  crypto.getRandomValues(iv)
  const ct = await crypto.subtle.encrypt(
    { name: 'AES-GCM', iv: toArrayBuffer(iv) },
    key,
    encoder.encode(plaintext),
  )
  return {
    ciphertextB64: bytesToBase64Url(new Uint8Array(ct)),
    ivB64: bytesToBase64Url(iv),
  }
}

export async function decryptSecret(
  ciphertextB64: string,
  ivB64: string,
  base64urlKey: string,
): Promise<string> {
  const key = await importAesKey(base64urlKey, ['decrypt'])
  const iv = base64UrlToBytes(ivB64)
  const ct = base64UrlToBytes(ciphertextB64)
  const plain = await crypto.subtle.decrypt(
    { name: 'AES-GCM', iv: toArrayBuffer(iv) },
    key,
    toArrayBuffer(ct),
  )
  return decoder.decode(plain)
}

async function importHmacKey(secret: string): Promise<CryptoKey> {
  return await crypto.subtle.importKey(
    'raw',
    encoder.encode(secret),
    { name: 'HMAC', hash: 'SHA-256' },
    false,
    ['sign', 'verify'],
  )
}

export async function signCookiePayload(payload: unknown, secret: string): Promise<string> {
  const jsonBytes = encoder.encode(JSON.stringify(payload))
  const body = bytesToBase64Url(jsonBytes)
  const key = await importHmacKey(secret)
  const sig = new Uint8Array(await crypto.subtle.sign('HMAC', key, encoder.encode(body)))
  return `${body}.${bytesToBase64Url(sig)}`
}

export async function verifyCookiePayload<T>(token: string, secret: string): Promise<T | null> {
  const dot = token.indexOf('.')
  if (dot <= 0) return null
  const body = token.slice(0, dot)
  const sigB64 = token.slice(dot + 1)
  try {
    const key = await importHmacKey(secret)
    const expectedSig = new Uint8Array(await crypto.subtle.sign('HMAC', key, encoder.encode(body)))
    const providedSig = base64UrlToBytes(sigB64)
    if (!timingSafeEqualBytes(expectedSig, providedSig)) return null
    const parsed = JSON.parse(decoder.decode(base64UrlToBytes(body))) as T
    return parsed
  } catch {
    return null
  }
}

export async function hashClientIp(ip: string, secret: string): Promise<string> {
  if (!ip) return ''
  return (await sha256Hex(`${secret}:ip:${ip}`)).slice(0, 24)
}
