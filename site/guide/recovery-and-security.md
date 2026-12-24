# Recovery & Zero-Knowledge Security

## What Happens If My Computer Dies?

If you enabled Google Drive backup (either via your self-hosted Cloud Auth server or BYO Google OAuth):

1. Download **Henyali Desktop** on your new Windows PC (or open **`/vault`** on your self-hosted server in any browser on macOS, Linux, or Windows).
2. Click **Continue with Google** using the same Google account.
3. Henyali downloads `vault.v1.enc` directly from your hidden Google Drive `appDataFolder`.
4. Unlock with either your **Vault Passphrase** or your **Emergency Recovery Card** (56-character key or QR code).

## Revoking a Lost or Stolen Computer

When using the Cloud Auth Security Portal (`/account`):

1. Sign in with Google at your server's `/account` page.
2. Find the lost PC under **Linked Devices** and click **Revoke** (or **Sign Out All Other Devices**).
3. That PC immediately receives `401 DEVICE_REVOKED` and can no longer mint Google Drive access tokens.

## Cryptographic Envelope (`Vault Format v1`)

* **Header Magic:** `AVLT` v1 (authenticated as AES-GCM Additional Authenticated Data — tampering with a single byte fails decryption).
* **Symmetric Cipher:** `AES-256-GCM` with fresh 96-bit CSPRNG IV per save and per key slot.
* **Key Derivation:** `Argon2id` (`m=64 MiB, t=3, p=1`, RFC 9106) + `HKDF-SHA-256` per-purpose subkeys (`PBKDF2-SHA-256` supported as fallback slot).
* **Compression:** Gzip with strict 64 MiB zip-bomb guard.
* **Multi-Slot DEK Wrapping:** Password slot + Recovery Key slot wrap the same 256-bit random DEK independently (rotating your passphrase never forces re-encrypting the vault body).
* **Native Memory Hygiene:** `SecureBytes` uses `VirtualLock`/`mlock` + `OPENSSL_cleanse` and wipes immediately on lock, `WTS_SESSION_LOCK`, or quit.
* **Cross-Language Parity:** C++20 (OpenSSL 3.5) and Browser TypeScript (WebCrypto + `hash-wasm` Argon2id WASM) decrypt each other's envelopes bit-for-bit, verified in CI by shared golden test vectors (`tests/vectors/`).
