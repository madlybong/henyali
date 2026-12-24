# Getting Started

::: warning Public Beta (v0.2.0-beta.1)
Henyali is open-source beta software under Apache-2.0. Portable Windows builds are currently unsigned, so Windows SmartScreen may show an "Unknown publisher" warning. Verify the SHA-256 checksum on the [Download](/download) page or build directly from source. Always save your Emergency Recovery Card offline.
:::

## 1. Extract and Launch Henyali Desktop (Windows 10 and 11 x64)

1. Download `henyali-0.2.0-windows-x64.zip` (**5.6 MB**) and `SHA256SUMS.txt` from the [Download](/download) page.
2. Verify the SHA-256 hash in PowerShell, extract the ZIP to any folder (no administrator privileges required), and run `henyali-desktop.exe` (**991 KB**).

Opening `henyali-desktop.exe` a second time brings the existing running window to the foreground instead of spawning a duplicate tray icon.

## 2. Choose Your Starting Mode

On first launch, pick either mode:

* **Start offline on this PC:** Create an encrypted vault immediately with no account required. Data is saved at `%LOCALAPPDATA%\Henyali\vault.v1.enc` using `AES-256-GCM` and `Argon2id`.
* **Continue with Google (Cloud Backup):** Sync an encrypted copy (`vault.v1.enc`) directly to your hidden Google Drive `appDataFolder`. See [Self-Host for Free](/guide/self-hosting) to connect an invite-only broker or your own Google OAuth JSON.

## 3. Set Your Vault Passphrase

Choose a strong passphrase (minimum 8 characters; a 4 to 6 word passphrase works well). Because Henyali is zero-knowledge, neither Google nor any broker server can reset a forgotten passphrase.

## 4. Save Your Emergency Recovery Card

Immediately after vault creation, Henyali generates an Emergency Recovery Card containing:

* A 56-character Crockford Base32 recovery key with a 2-byte SHA-256 checksum.
* An offline-rendered SVG QR code created strictly in local memory.
* Printed recovery instructions for opening your vault from a browser or new computer.

Click **Save Printable Card** or **Print**, and store the copy offline in a safe place.
