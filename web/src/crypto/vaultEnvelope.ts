import {
  AES_256_KEY_BYTES,
  AES_GCM_IV_BYTES,
  AES_GCM_TAG_BYTES,
  DEFAULT_SALT_BYTES,
  RECOVERY_KEY_BYTES,
  aes256GcmDecrypt,
  aes256GcmEncrypt,
  argon2idDerive,
  base64Decode,
  base64Encode,
  formatRecoveryKey,
  generateUuidV4,
  gzipCompress,
  gzipDecompress,
  hkdfSha256Derive,
  parseRecoveryKey,
  pbkdf2Sha256Derive,
  randomBytes,
  utf8Decode,
  utf8Encode,
} from './primitives'

export const VAULT_MAGIC = 'AVLT'
export const VAULT_FORMAT_VERSION = 1
export const VAULT_PREFIX_BYTES = 10
export const MAX_HEADER_BYTES = 1024 * 1024
export const PAYLOAD_INFO = 'avlt-payload-v1'
export const RECOVERY_SLOT_INFO = 'avlt-recovery-slot-v1'

export interface KdfParams {
  m_kib?: number
  t?: number
  p?: number
  iterations?: number
  info?: string
  salt_b64: string
}

export interface KeySlot {
  slot_id: string
  type: string
  label: string
  kdf: 'argon2id' | 'pbkdf2-sha256' | 'hkdf-sha256' | string
  kdf_params: KdfParams
  wrap_iv_b64: string
  wrapped_dek_b64: string
}

export interface VaultHeader {
  vault_id: string
  revision: number
  cipher: 'aes-256-gcm'
  compression: 'gzip' | 'none'
  payload_salt_b64: string
  payload_iv_b64: string
  key_slots: KeySlot[]
}

export interface KdfConfig {
  kdf?: 'argon2id' | 'pbkdf2-sha256'
  memoryKib?: number
  iterations?: number
  parallelism?: number
  pbkdf2Iterations?: number
}

export interface UnlockedVaultKey {
  header: VaultHeader
  dek: Uint8Array
}

export interface UnlockResult {
  unlocked: UnlockedVaultKey
  plaintextJson: string
}

export function buildSlotAad(vaultId: string, slotId: string, slotType: string): Uint8Array {
  return utf8Encode(`avlt-slot-v1:${vaultId}:${slotId}:${slotType}`)
}

export async function wrapPasswordSlot(
  vaultId: string,
  dek: Uint8Array,
  password: string,
  label = 'Master Password',
  config: KdfConfig = {},
): Promise<KeySlot> {
  const kdf = config.kdf ?? 'argon2id'
  const slotId = generateUuidV4()
  const salt = randomBytes(DEFAULT_SALT_BYTES)
  const wrapIv = randomBytes(AES_GCM_IV_BYTES)
  let kek: Uint8Array
  let kdfParams: KdfParams

  if (kdf === 'argon2id') {
    const m = config.memoryKib ?? 65536
    const t = config.iterations ?? 3
    const p = config.parallelism ?? 1
    kek = await argon2idDerive(password, salt, m, t, p, AES_256_KEY_BYTES)
    kdfParams = { m_kib: m, t, p, salt_b64: base64Encode(salt) }
  } else {
    const iterations = config.pbkdf2Iterations ?? 600000
    kek = await pbkdf2Sha256Derive(password, salt, iterations, AES_256_KEY_BYTES)
    kdfParams = { iterations, salt_b64: base64Encode(salt) }
  }

  const aad = buildSlotAad(vaultId, slotId, 'password')
  const wrapped = await aes256GcmEncrypt(kek, wrapIv, aad, dek)
  kek.fill(0)

  return {
    slot_id: slotId,
    type: 'password',
    label,
    kdf,
    kdf_params: kdfParams,
    wrap_iv_b64: base64Encode(wrapIv),
    wrapped_dek_b64: base64Encode(wrapped),
  }
}

export async function wrapRecoverySlot(
  vaultId: string,
  dek: Uint8Array,
  label = 'Emergency Recovery Key',
): Promise<{ slot: KeySlot; formattedRecoveryKey: string }> {
  const recBytes = randomBytes(RECOVERY_KEY_BYTES)
  const formattedRecoveryKey = await formatRecoveryKey(recBytes)
  const slotId = generateUuidV4()
  const salt = randomBytes(DEFAULT_SALT_BYTES)
  const wrapIv = randomBytes(AES_GCM_IV_BYTES)
  const kek = await hkdfSha256Derive(recBytes, salt, RECOVERY_SLOT_INFO, AES_256_KEY_BYTES)
  recBytes.fill(0)

  const aad = buildSlotAad(vaultId, slotId, 'recovery_key')
  const wrapped = await aes256GcmEncrypt(kek, wrapIv, aad, dek)
  kek.fill(0)

  return {
    slot: {
      slot_id: slotId,
      type: 'recovery_key',
      label,
      kdf: 'hkdf-sha256',
      kdf_params: { salt_b64: base64Encode(salt), info: RECOVERY_SLOT_INFO },
      wrap_iv_b64: base64Encode(wrapIv),
      wrapped_dek_b64: base64Encode(wrapped),
    },
    formattedRecoveryKey,
  }
}

export async function createNewVaultKeys(
  masterPassword: string,
  config: KdfConfig = {},
): Promise<{ unlocked: UnlockedVaultKey; formattedRecoveryKey: string }> {
  const vaultId = generateUuidV4()
  const dek = randomBytes(AES_256_KEY_BYTES)
  const pwSlot = await wrapPasswordSlot(vaultId, dek, masterPassword, 'Master Password', config)
  const { slot: recSlot, formattedRecoveryKey } = await wrapRecoverySlot(vaultId, dek)
  const header: VaultHeader = {
    vault_id: vaultId,
    revision: 1,
    cipher: 'aes-256-gcm',
    compression: 'gzip',
    payload_salt_b64: '',
    payload_iv_b64: '',
    key_slots: [pwSlot, recSlot],
  }
  return { unlocked: { header, dek }, formattedRecoveryKey }
}

export function parseEnvelope(blob: Uint8Array): {
  header: VaultHeader
  aad: Uint8Array
  ciphertextTag: Uint8Array
} {
  if (blob.length < VAULT_PREFIX_BYTES + AES_GCM_TAG_BYTES) {
    throw new Error('Vault envelope too short')
  }
  const magic = utf8Decode(blob.subarray(0, 4))
  if (magic !== VAULT_MAGIC) {
    throw new Error('Invalid vault envelope magic')
  }
  const dv = new DataView(blob.buffer, blob.byteOffset, blob.byteLength)
  const version = dv.getUint16(4, false)
  if (version !== VAULT_FORMAT_VERSION) {
    throw new Error(`Unsupported vault version: ${version}`)
  }
  const headerLen = dv.getUint32(6, false)
  if (headerLen === 0 || headerLen > MAX_HEADER_BYTES) {
    throw new Error('Vault header length out of bounds')
  }
  if (blob.length < VAULT_PREFIX_BYTES + headerLen + AES_GCM_TAG_BYTES) {
    throw new Error('Vault envelope truncated')
  }
  const headerJson = utf8Decode(blob.subarray(VAULT_PREFIX_BYTES, VAULT_PREFIX_BYTES + headerLen))
  const header = JSON.parse(headerJson) as VaultHeader
  if (header.cipher !== 'aes-256-gcm') {
    throw new Error(`Unsupported cipher: ${header.cipher}`)
  }
  if (!header.vault_id || !Array.isArray(header.key_slots) || header.key_slots.length === 0) {
    throw new Error('Malformed vault header')
  }
  const aadLen = VAULT_PREFIX_BYTES + headerLen
  return {
    header,
    aad: blob.subarray(0, aadLen),
    ciphertextTag: blob.subarray(aadLen),
  }
}

export async function sealEnvelope(
  header: VaultHeader,
  dek: Uint8Array,
  plaintextJson: string,
): Promise<Uint8Array> {
  const payloadSalt = randomBytes(DEFAULT_SALT_BYTES)
  const payloadIv = randomBytes(AES_GCM_IV_BYTES)
  header.payload_salt_b64 = base64Encode(payloadSalt)
  header.payload_iv_b64 = base64Encode(payloadIv)

  const headerBytes = utf8Encode(JSON.stringify(header))
  if (headerBytes.length > MAX_HEADER_BYTES) {
    throw new Error('Header exceeds maximum size')
  }

  const aad = new Uint8Array(VAULT_PREFIX_BYTES + headerBytes.length)
  aad.set(utf8Encode(VAULT_MAGIC), 0)
  const dv = new DataView(aad.buffer)
  dv.setUint16(4, VAULT_FORMAT_VERSION, false)
  dv.setUint32(6, headerBytes.length, false)
  aad.set(headerBytes, VAULT_PREFIX_BYTES)

  const payloadKey = await hkdfSha256Derive(dek, payloadSalt, PAYLOAD_INFO, AES_256_KEY_BYTES)
  const rawPlain = utf8Encode(plaintextJson)
  const body = header.compression === 'gzip' ? await gzipCompress(rawPlain) : rawPlain
  const ctTag = await aes256GcmEncrypt(payloadKey, payloadIv, aad, body)
  payloadKey.fill(0)

  const out = new Uint8Array(aad.length + ctTag.length)
  out.set(aad, 0)
  out.set(ctTag, aad.length)
  return out
}

async function decryptPayloadWithDek(
  env: ReturnType<typeof parseEnvelope>,
  dek: Uint8Array,
): Promise<string> {
  const salt = base64Decode(env.header.payload_salt_b64)
  const iv = base64Decode(env.header.payload_iv_b64)
  const payloadKey = await hkdfSha256Derive(dek, salt, PAYLOAD_INFO, AES_256_KEY_BYTES)
  const compressed = await aes256GcmDecrypt(payloadKey, iv, env.aad, env.ciphertextTag)
  payloadKey.fill(0)
  if (!compressed) {
    throw new Error('Payload authentication failed')
  }
  const plain = env.header.compression === 'gzip' ? await gzipDecompress(compressed) : compressed
  return utf8Decode(plain)
}

export async function decryptEnvelopeWithDek(
  blob: Uint8Array,
  dek: Uint8Array,
): Promise<{ header: VaultHeader; plaintextJson: string } | null> {
  try {
    const env = parseEnvelope(blob)
    const plaintextJson = await decryptPayloadWithDek(env, dek)
    return { header: env.header, plaintextJson }
  } catch {
    return null
  }
}

export async function unlockWithPassword(blob: Uint8Array, password: string): Promise<UnlockResult | null> {
  const env = parseEnvelope(blob)
  for (const slot of env.header.key_slots) {
    if (slot.type !== 'password') continue
    try {
      const salt = base64Decode(slot.kdf_params.salt_b64)
      let kek: Uint8Array
      if (slot.kdf === 'argon2id') {
        kek = await argon2idDerive(
          password,
          salt,
          slot.kdf_params.m_kib ?? 65536,
          slot.kdf_params.t ?? 3,
          slot.kdf_params.p ?? 1,
          AES_256_KEY_BYTES,
        )
      } else if (slot.kdf === 'pbkdf2-sha256') {
        kek = await pbkdf2Sha256Derive(password, salt, slot.kdf_params.iterations ?? 600000, AES_256_KEY_BYTES)
      } else {
        continue
      }
      const aad = buildSlotAad(env.header.vault_id, slot.slot_id, slot.type)
      const dek = await aes256GcmDecrypt(
        kek,
        base64Decode(slot.wrap_iv_b64),
        aad,
        base64Decode(slot.wrapped_dek_b64),
      )
      kek.fill(0)
      if (!dek || dek.length !== AES_256_KEY_BYTES) continue
      const plaintextJson = await decryptPayloadWithDek(env, dek)
      return { unlocked: { header: env.header, dek }, plaintextJson }
    } catch {
      continue
    }
  }
  return null
}

export async function unlockWithRecoveryKey(
  blob: Uint8Array,
  recoveryKey: string,
): Promise<UnlockResult | null> {
  const recBytes = await parseRecoveryKey(recoveryKey)
  if (!recBytes) return null
  const env = parseEnvelope(blob)
  for (const slot of env.header.key_slots) {
    if (slot.type !== 'recovery_key' || slot.kdf !== 'hkdf-sha256') continue
    try {
      const salt = base64Decode(slot.kdf_params.salt_b64)
      const info = slot.kdf_params.info ?? RECOVERY_SLOT_INFO
      const kek = await hkdfSha256Derive(recBytes, salt, info, AES_256_KEY_BYTES)
      const aad = buildSlotAad(env.header.vault_id, slot.slot_id, slot.type)
      const dek = await aes256GcmDecrypt(
        kek,
        base64Decode(slot.wrap_iv_b64),
        aad,
        base64Decode(slot.wrapped_dek_b64),
      )
      kek.fill(0)
      if (!dek || dek.length !== AES_256_KEY_BYTES) continue
      const plaintextJson = await decryptPayloadWithDek(env, dek)
      recBytes.fill(0)
      return { unlocked: { header: env.header, dek }, plaintextJson }
    } catch {
      continue
    }
  }
  recBytes.fill(0)
  return null
}

export async function rotatePasswordSlot(
  header: VaultHeader,
  dek: Uint8Array,
  newPassword: string,
  config: KdfConfig = {},
): Promise<void> {
  const slot = await wrapPasswordSlot(header.vault_id, dek, newPassword, 'Master Password', config)
  header.key_slots = [slot, ...header.key_slots.filter((s) => s.type !== 'password')]
}

export async function rotateRecoverySlot(header: VaultHeader, dek: Uint8Array): Promise<string> {
  const { slot, formattedRecoveryKey } = await wrapRecoverySlot(header.vault_id, dek)
  header.key_slots = [...header.key_slots.filter((s) => s.type !== 'recovery_key'), slot]
  return formattedRecoveryKey
}
