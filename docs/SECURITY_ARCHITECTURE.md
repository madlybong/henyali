# Security Architecture & Threat Model

## 1. Zero-Knowledge Trust Boundary
- **Google Drive (`appDataFolder`):** Sees only opaque encrypted `vault.v1.enc` and `vault.v1.prev.enc` blobs.
- **Self-Hosted Server (`henyali-server`):** Sees only opaque encrypted `vault.v1.enc` bytes, HTTP `ETag` metadata, and the owner's Google OAuth session/tokens (encrypted at rest via DPAPI on Windows or `systemd-creds` / AES-256-GCM keyfile on Linux). **Never** receives the Master Password, Emergency Recovery Key, DEK, or plaintext vault items.
- **Client Endpoints:** Decryption happens strictly in C++20 RAM (`SecureBytes` locked via `VirtualLock`/`mlock` and wiped with `OPENSSL_cleanse`) on Windows Desktop, or strictly in browser memory (`Uint8Array` wiped on lock) in Web App mode.

## 2. Binary Wire Format (`vault.v1.enc`)
```text
[MAGIC "AVLT" (4B)] [VER 0x0001 BE (2B)] [HEADER_LEN BE (4B)] [HEADER_JSON (N B)] [CIPHERTEXT (M B)] [GCM_TAG (16B)]
|<-------------------- Authenticated Additional Data (AAD) for AES-256-GCM ---------------------->|
```
- Any tampering with `MAGIC`, `VERSION`, `HEADER_LEN`, `HEADER_JSON` (including KDF parameters or key slots), ciphertext, or tag fails AES-256-GCM authentication before decompression or parsing proceeds.
- Decompression enforces a strict **64 MiB** maximum output limit to defeat zip-bomb payloads.

## 3. Two-Tier Key Hierarchy & Multi-Slot Envelope
- A cryptographically random 256-bit **DEK** encrypts the vault payload once.
- Each save generates a fresh 32-byte random `payload_salt` and 12-byte random `payload_iv`, deriving a unique subkey via `HKDF-SHA-256(DEK, payload_salt, "avlt-payload-v1")`. This eliminates AES-GCM 96-bit nonce collision risk across unlimited saves.
- **Slot 0 (`password`):** Default `Argon2id` (`m=65536 KiB, t=3, p=1`, RFC 9106). Schema also natively supports `pbkdf2-sha256` (`>=600,000` iterations) for strict FIPS 140-3 enterprise deployments.
- **Slot 1 (`recovery_key`):** 256-bit CSPRNG key formatted as Crockford Base32 with 20-bit SHA-256 checksum (14 groups of 4).
- **Phase 2 Hardware Key Slots (`IKeySlotProvider`):** Windows Hello/FIDO2 (`webauthn.h` PRF), Windows TPM 2.0 (`ncrypt.h`), Linux `libfido2`, Linux TPM 2.0 (`tss2-esys`), PKCS#11 HSMs attach directly as additional DEK-wrapping slots with zero vault format migration.

## 4. Platform Hardening
- **Windows Desktop:**
  - Google OAuth2 always opens the **system default browser** (never WebView2).
  - WebView2 release builds disable DevTools, default context menus, and status bar; navigation is strictly pinned to `https://henyali.app.local/`.
  - `ClipboardGuard` sets `ExcludeClipboardContentFromMonitorProcessing`, `CanIncludeInClipboardHistory = 0`, and `CanUploadToCloudClipboard = 0`, and auto-clears after timeout only if the clipboard hash still matches.
  - `WTS_SESSION_LOCK` immediately locks the vault and wipes `SecureBytes`.
- **Debian/Ubuntu Server:**
  - Strict single-user ownership lock (`HENYALI_OWNER_GOOGLE_EMAIL` + immutable Google `sub` pinning in `owner_sub.json`).
  - `HttpOnly; SameSite=Lax` (`; Secure` on HTTPS) opaque 256-bit session cookies + `Origin`/`Sec-Fetch-Site` CSRF validation.
  - Strict CSP including `'wasm-unsafe-eval'` (required solely for Argon2id WASM without enabling JS `eval()`).
  - `setrlimit(RLIMIT_CORE, 0)` + `prctl(PR_SET_DUMPABLE, 0)` + hardened `systemd` unit (`ProtectSystem=strict`, `NoNewPrivileges=yes`, `MemoryDenyWriteExecute=yes`, `CapabilityBoundingSet=`).
