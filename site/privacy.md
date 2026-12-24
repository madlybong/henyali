# Privacy Policy

**Effective date:** December 2026

Henyali (হেঁয়ালি) is open-source, zero-knowledge encrypted software released under the Apache-2.0 License.

## 1. Documentation Website (`madlybong.github.io/henyali`)

This documentation and landing site is static HTML hosted on GitHub Pages. It uses **no cookies, no analytics, no tracking pixels, and no third-party ad scripts**. Local search runs entirely inside your browser.

## 2. Desktop Application (`henyali-desktop.exe`)

* Runs 100% locally and offline by default.
* Stores encrypted vaults in `%LOCALAPPDATA%\Henyali\vault.v1.enc` and OAuth/session tokens encrypted via Windows DPAPI.
* Sends **zero telemetry** and contains **zero crash-reporting or analytics SDKs**.

## 3. Google API & Drive `appDataFolder` Limited Use Disclosure

When you connect Google Drive (via your own Google Cloud OAuth credentials or a self-hosted Henyali Cloud Auth broker):

* `openid email profile` — Used solely to identify your Google account and manage authorized devices on your self-hosted instance.
* `https://www.googleapis.com/auth/drive.appdata` — Used solely to read, write, and rotate Henyali's own client-side encrypted backup files (`vault.v1.enc` and `vault.v1.prev.enc`) inside your hidden Drive application data folder.

Henyali's use of information received from Google APIs adheres to the Google API Services User Data Policy, including the Limited Use requirements.

## 4. Zero-Knowledge Guarantee

When you self-host the optional `apps/cloud-auth` broker, it never receives or stores your Vault Passphrase, Emergency Recovery Key, decryption keys, plaintext secrets, or `vault.v1.enc` file bytes. Encrypted backups travel directly between your device/browser and Google Drive over HTTPS.
