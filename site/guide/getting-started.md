# Getting Started (Beta)

::: warning Public Beta (`v0.2.0-beta.1`)
Henyali is open-source beta software under Apache-2.0. Windows portable builds are currently unsigned (Windows SmartScreen may display *"Unknown publisher"* — you can always inspect the source code and build from scratch on GitHub). Always save your **Emergency Recovery Card** offline!
:::

## 1. Download or Build Henyali Desktop (Windows 10/11 x64)

1. Download the latest portable ZIP from [GitHub Releases](https://github.com/madlybong/henyali/releases) (or [build from source](https://github.com/madlybong/henyali#quick-start)).
2. Extract the folder anywhere (no admin rights required) and launch **`henyali-desktop.exe`**.

> **Single-Instance Protection:** Opening `henyali-desktop.exe` a second time smoothly brings your running tray window to the front instead of creating duplicate icons.

## 2. Choose How You Want to Start

On first launch, Henyali offers two calm paths:

* **Start offline on this PC** — Create your encrypted vault immediately with zero account required. Your data lives in `%LOCALAPPDATA%\Henyali\vault.v1.enc`, encrypted locally with `AES-256-GCM` + `Argon2id`.
* **Continue with Google (Cloud Backup)** — Connect your Google Drive so an encrypted copy (`vault.v1.enc`) syncs automatically across your devices. See [Self-Hosting & Google OAuth Setup](/guide/self-hosting) to point Henyali at your own free Cloud Auth server or personal Google OAuth JSON.

## 3. Create Your Vault Passphrase

Pick a strong passphrase (at least 8 characters — a 4–6 word memorable phrase works best). Remember: **Henyali is strictly zero-knowledge.** Neither Google nor any self-hosted server can ever reset your passphrase.

## 4. Save Your Emergency Recovery Card

Immediately after creating your vault, Henyali displays your **Emergency Recovery Card** containing:

* A 56-character Crockford Base32 recovery key with built-in checksum verification.
* An **offline-generated SVG QR code** (generated entirely in memory — never sent anywhere).
* Printable step-by-step dead-PC recovery instructions.

Click **Save Printable Card** (or **Print**) and keep it somewhere safe offline.
