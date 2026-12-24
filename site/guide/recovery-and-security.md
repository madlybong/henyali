# Recovery and Security

## Recovering After Hardware Failure

If Google Drive backup is enabled (via your self-hosted Cloud Auth broker or your own Google OAuth JSON):

1. Install Henyali Desktop on the replacement Windows PC, or open `/vault` on your self-hosted broker in any modern browser on macOS, Linux, or Windows.
2. Sign in with the same Google account.
3. Henyali downloads `vault.v1.enc` directly from your hidden Google Drive `appDataFolder`.
4. Unlock using either your **Vault Passphrase** or your printed **Emergency Recovery Card** (56-character Crockford Base32 key or QR code).

## Revoking a Lost or Stolen Device

When connected to the Cloud Auth Security Portal (`/account`):

1. Sign in with Google at your server's `/account` page.
2. Locate the lost computer under **Linked Devices** and click **Revoke** (or **Sign Out All Other Devices**).
3. Subsequent token requests from that computer return `401 DEVICE_REVOKED` immediately, preventing further Google Drive access.

## Security Summary (`AVLT` v1)

* **Authenticated header:** Magic `AVLT` v1 and JSON metadata are bound as AES-GCM Additional Authenticated Data. Any single-bit modification causes decryption to fail.
* **Cipher and IV:** `AES-256-GCM` with a fresh 96-bit CSPRNG IV per save and per key slot.
* **Key derivation:** `Argon2id` (`m=64 MiB`, `t=3`, `p=1`, RFC 9106) for passphrases and `HKDF-SHA-256` for recovery keys and payload subkeys.
* **Compression guard:** Gzip payload decompression enforces a 64 MiB expansion limit.
* **Memory cleanup:** Key buffers use `VirtualLock` on Windows (`mlock` on Linux) and `OPENSSL_cleanse` on lock, `WTS_SESSION_LOCK`, or exit.
* **Verified parity:** 19 C++20 Catch2 tests, 15 browser Vitest tests, and 5 Deno Cloud Auth tests verify shared golden vectors in `tests/vectors/`.
