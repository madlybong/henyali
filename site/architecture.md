# Architecture & Cryptography

Henyali encrypts every vault on your device before a single byte touches cloud storage. Select a region below to inspect the `AVLT` v1 binary envelope:

<CryptoEnvelopeExplorer />

## Binary Envelope Specification (`AVLT` v1)

| Offset | Length | Field | Purpose |
| :--- | :--- | :--- | :--- |
| `0` | 4 B | Magic | ASCII `AVLT` for immediate format validation |
| `4` | 2 B | Version | Little-endian `uint16` (`1`) |
| `6` | 4 B | Header Length | Little-endian `uint32` (max 1 MiB) |
| `10` | `header_len` | JSON Header | `vault_id`, `revision`, `cipher`, `compression`, `payload_salt_b64`, `payload_iv_b64`, `key_slots[]` (authenticated as AES-GCM AAD) |
| `10 + header_len` | variable | Ciphertext | Gzip-compressed UTF-8 JSON (64 MiB expansion guard) sealed with `AES-256-GCM` |
| End | 16 B | Auth Tag | 128-bit GCM authentication tag over both header AAD and ciphertext |

## Key Derivation and Multi-Slot Wrapping

* **Primary Data Encryption Key (DEK):** 256-bit CSPRNG random key generated once per vault.
* **Password Slot:** `Argon2id` (`m=64 MiB`, `t=3`, `p=1`, RFC 9106) with a 32-byte random salt wraps the DEK using `AES-256-GCM` with slot-specific AAD (`avlt-slot-v1:<vault_id>:<slot_id>:password`).
* **Emergency Recovery Slot:** A 32-byte random key formatted as 56-character Crockford Base32 with a 2-byte SHA-256 checksum derives its KEK via `HKDF-SHA-256` (`avlt-recovery-slot-v1`).
* **Payload Subkey:** Derived per save from `HKDF-SHA-256(DEK, payload_salt, "avlt-payload-v1")` with a fresh 96-bit CSPRNG IV.
* **Passphrase Rotation:** Changing your passphrase or rotating your Recovery Card re-wraps only the DEK inside `key_slots[]` without re-encrypting the vault body.

## Automated Test Coverage and Cross-Language Parity

Henyali verifies behavior across 39 automated tests and shared golden vectors in `tests/vectors/`:

* **19 C++20 Catch2 tests** covering OpenSSL 3 crypto envelopes, key slots, zip-bomb guards, and desktop core utilities.
* **15 browser Vitest tests** covering WebCrypto `SubtleCrypto`, `hash-wasm` Argon2id, workspace state, and Drive sync logic.
* **5 Deno Cloud Auth tests** covering invite-only rejection, PKCE exchange, token encryption, and instant device revocation.

Both the native C++20 engine and the browser TypeScript engine decrypt each other's sealed envelopes identically.

## Native Memory and OS Hygiene

* **Locked Key Memory:** Key material is locked in RAM via `VirtualLock` on Windows (`mlock` on Linux) and cleared with `OPENSSL_cleanse` when released.
* **Immediate Lock and Wipe:** Clears the DEK and decrypted document state on manual lock (<kbd>Ctrl</kbd>+<kbd>L</kbd>), global lock (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Alt</kbd>+<kbd>L</kbd>), idle timeout, Windows session lock (`WTS_SESSION_LOCK`), and exit.
* **Clipboard Isolation:** Marks copied secrets to exclude Windows Clipboard History (<kbd>Win</kbd>+<kbd>V</kbd>) and Cloud Clipboard sync, then clears the clipboard after 30 seconds if unchanged.
* **DPAPI Token Protection:** Windows OAuth and broker session tokens are stored encrypted with `CryptProtectData` (`CRYPTPROTECT_UI_FORBIDDEN`).

## Fail-Closed Cloud Auth Broker (`apps/cloud-auth`)

* **Invite-Only Default:** `ALLOW_PUBLIC_SIGNUP=false` checks `ALLOWED_EMAILS` and `ALLOWED_DOMAINS` before inserting any database row or storing any token.
* **Encrypted Token Storage:** Stores at most one Google refresh token per user, encrypted with `AES-256-GCM` (`TOKEN_ENCRYPTION_KEY`).
* **PKCE and Single-Use Codes:** Desktop sign-in binds an ephemeral `127.0.0.1` loopback port with PKCE S256 and exchanges a 60-second single-use code for a device-scoped session token.
* **Instant Device Revocation:** Every short-lived Drive access token request verifies `devices.revoked_at IS NULL`. Revoking a lost computer immediately returns `401 DEVICE_REVOKED`.
