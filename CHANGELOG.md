# Changelog

All notable changes to **Henyali (হেঁয়ালি)** are documented in this file.

## [0.2.0-beta.1] — 2026-12-25 (Initial Open-Source Public Beta)

### Added
- **Rebranded to Henyali (`হেঁয়ালি`)** — open-sourced under the Apache-2.0 License with full documentation website (`site/`, Bun + VitePress) deployed to GitHub Pages.
- **Zero-Knowledge Cloud Auth & Security Broker (`apps/cloud-auth/`):**
  - Deno Deploy + Neon Postgres metadata broker keeping `GOOGLE_CLIENT_SECRET` off desktop binaries.
  - Fail-closed invite-only allowlist (`ALLOW_PUBLIC_SIGNUP=false`, `ALLOWED_EMAILS`, `ALLOWED_DOMAINS`).
  - Device-scoped sessions, instant remote revocation (`401 DEVICE_REVOKED`), security & sync audit log, and rollback warning detection.
  - Hosted Security Portal (`/account`) and Zero-Knowledge Emergency Web Vault (`/vault`) reading/writing directly to Google Drive via CORS.
- **Native Windows OS Notifications:** `NOTIFYICON_VERSION_4` `NIF_INFO` notifications with click-to-action routing for sync conflicts, errors, revoked/expired sessions, sign-in completion, auto-lock, and first tray hide.
- **System Tray, Background Run & Shortcuts:**
  - Single-instance enforcement, `TaskbarCreated` tray recovery, Close-to-tray with save flush, dynamic tray menu, opt-in Start with Windows (`--background`), and 5-minute background sync checks.
  - Global OS hotkeys (`Ctrl+Alt+H` summon & Quick Find, `Ctrl+Shift+Alt+L` instant lock) with live collision detection and full in-app shortcut suite (`Ctrl+/` cheat-sheet).
- **Visual Local ↔ Google Drive Sync Status:** Live 6-state sidebar card + clickable comparison popover (This PC vs. Drive revisions, file size, SHA-256 match, safety copy badge, recent activity) mirrored to the tray tooltip.
- **Upgraded Emergency Recovery Card:** Offline zero-dependency SVG QR code, HTML-escaped printable recovery card, dead-PC recovery steps, and timestamp-only confirmation.

### Fixed
- Eliminated stale chunk copying on desktop builds, fixed async cancellable Google OAuth loopback thread, fixed silent data loss on rapid item switching via debounced auto-save flush, and eliminated startup white flash with DWM theme sync.
