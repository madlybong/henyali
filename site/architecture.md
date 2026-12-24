# Architecture & Cryptography

Henyali is engineered so you never have to *trust* a cloud operator with your secrets. Click any segment below to inspect the `AVLT` v1 binary envelope:

<CryptoEnvelopeExplorer />

## Binary Envelope Specification (`AVLT` v1)

| Offset | Length | Field | Purpose |
| :--- | :--- | :--- | :--- |
| `0` | 4 B | Magic | ASCII `AVLT` — instant format check |
| `4` | 2 B | Version | Big-endian `uint16` (`1`) |
| `6` | 4 B | Header Length | Big-endian `uint32` (max 1 MiB) |
| `10` | `header_len` | JSON Header | `vault_id`, `revision`, `cipher`, `compression`, `payload_salt_b64`, `payload_iv_b64`, `key_slots[]` (authenticated as AES-GCM **AAD**) |
| `10 + header_len` | variable | Ciphertext | Gzip-compressed (64 MiB zip-bomb guarded) UTF-8 JSON sealed with `AES-256-GCM` |
| End | 16 B | Auth Tag | 128-bit GCM authentication tag over both header AAD and ciphertext |

## Key Derivation & Multi-Slot Wrapping

* **Primary Data Encryption Key (DEK):** 256-bit CSPRNG random key generated once per vault.
* **Password Slot:** `Argon2id` (`m=65536 KiB`, `t=3`, `p=1`, RFC 9106) with 32-byte random salt wraps the DEK using `AES-256-GCM` with slot-specific AAD (`avlt-slot-v1:<vault_id>:<slot_id>:password`).
* **Emergency Recovery Slot:** 32-byte random key formatted as 56-character Crockford Base32 with 2-byte SHA-256 checksum prefix derives its KEK via `HKDF-SHA-256` (`avlt-recovery-slot-v1`).
* **Payload Subkey:** Derived per save from `HKDF-SHA-256(DEK, payload_salt, "avlt-payload-v1")` with a fresh 96-bit CSPRNG IV.
* **Rotation:** Changing your passphrase or rotating your Recovery Card re-wraps the DEK inside `key_slots[]` without re-encrypting the vault payload.

## Cross-Language Golden Vector Parity

Every change to the crypto layer is tested in CI against shared fixtures inside `tests/vectors/`:

* **Native C++20:** OpenSSL 3.5 (`EVP_KDF-ARGON2ID`, `EVP_KDF-HKDF`, `EVP_aes_256_gcm`)
* **Browser / Web Vault:** WebCrypto `SubtleCrypto` + `hash-wasm` Argon2id WASM

Both engines decrypt each other's sealed envelopes **bit-for-bit**.

## Native Memory & OS Hygiene

* **`SecureBytes`:** Locks key material in RAM via `VirtualLock` (Windows) / `mlock` (Linux) and zeros with `OPENSSL_cleanse` on scope exit.
* **Immediate Lock & Wipe:** Clears DEK and decrypted document state on manual lock (<kbd>Ctrl</kbd>+<kbd>L</kbd>), global lock (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Alt</kbd>+<kbd>L</kbd>), idle timeout, Windows session lock (`WTS_SESSION_LOCK`), and exit.
* **Clipboard Isolation:** Marks copied secrets to exclude Windows Clipboard History (<kbd>Win</kbd>+<kbd>V</kbd>) and Cloud Clipboard sync, then clears them automatically if unchanged.
* **DPAPI Storage:** Windows OAuth/broker session tokens are protected with `CryptProtectData` (`CRYPTPROTECT_UI_FORBIDDEN`).

## Fail-Closed Cloud Auth Broker (`apps/cloud-auth`)

* **Invite-Only by Default:** `ALLOW_PUBLIC_SIGNUP=false` checks `ALLOWED_EMAILS` / `ALLOWED_DOMAINS` *before* writing any user row or saving any token.
* **Encrypted Token Storage:** Holds at most one Google refresh token per user encrypted with `AES-256-GCM` (`TOKEN_ENCRYPTION_KEY`).
* **PKCE + Single-Use Codes:** Desktop logins bind an ephemeral `127.0.0.1` loopback port with PKCE S256 and exchange a 60-second single-use code for a device-scoped session token.
* **Instant Revocation:** Every short-lived Drive access token request verifies `devices.revoked_at IS NULL` — revoking a lost PC returns `401 DEVICE_REVOKED` immediately.
