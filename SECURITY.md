# Security Policy

Thank you for helping keep **Henyali (হেঁয়ালি)** and its users safe.

## Supported Versions

| Version | Supported |
| :--- | :--- |
| `0.2.x-beta` | Yes |
| `< 0.2.0` | No |

## Reporting a Vulnerability

**Please do not report security vulnerabilities through public GitHub issues.**

Use **GitHub Private Vulnerability Reporting** (`Security` tab → `Report a vulnerability`) or contact the maintainer privately through GitHub. Include:

- A clear description of the issue and affected component (`vault_core`, `desktop-win`, `server-linux`, `cloud-auth`, or `web`).
- Minimal reproduction steps (never include real credentials, secrets, or personal vault data).
- Your assessment of severity / impact.

## Security Design Guarantees

- **Zero-Knowledge Envelope (`AVLT` v1):** `AES-256-GCM` + `Argon2id` (`m=64 MiB, t=3, p=1`) + `HKDF-SHA-256`, verified bit-for-bit between C++20/OpenSSL 3.5 and TypeScript/WebCrypto via shared golden vectors (`tests/vectors/`).
- **Memory Hygiene:** Native `SecureBytes` uses `VirtualLock`/`mlock` + `OPENSSL_cleanse` and wipes keys immediately on lock, `WTS_SESSION_LOCK`, and exit.
- **Clipboard Protection:** Copied secrets on Windows are excluded from `Win+V` Clipboard History and Cloud Clipboard and auto-clear after timeout.
- **Fail-Closed Cloud Broker:** `apps/cloud-auth` defaults to `ALLOW_PUBLIC_SIGNUP=false`, keeps `GOOGLE_CLIENT_SECRET` server-side, encrypts refresh tokens with `AES-256-GCM`, enforces PKCE S256 + 60s single-use codes, and immediately blocks revoked devices (`401 DEVICE_REVOKED`).
- **Strict Hygiene:** No real secrets, tokens, or personal vault data may ever be committed to this repository.
