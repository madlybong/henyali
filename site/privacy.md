# Privacy Policy

**Effective date:** December 2026

Henyali (হেঁয়ালি) is open-source, zero-knowledge encrypted software released under the Apache-2.0 License.

## 1. Documentation Website (`madlybong.github.io/henyali`)

This documentation and landing site consists of static files hosted on GitHub Pages. It uses no cookies, no analytics, no tracking pixels, no third-party font CDNs, and no third-party embeds or iframes. Local search runs entirely inside your browser.

## 2. Desktop Application (`henyali-desktop.exe`)

* Runs offline by default with no account required.
* Stores encrypted vaults at `%LOCALAPPDATA%\Henyali\vault.v1.enc` and protects OAuth or broker session tokens with Windows DPAPI.
* Contains zero telemetry, analytics, or crash-reporting SDKs.

## 3. Google API and Drive `appDataFolder` Disclosure

When you connect Google Drive (using your own Google Cloud OAuth credentials or a self-hosted Henyali Cloud Auth broker):

* `openid email profile` is used solely to identify your Google account and manage authorized devices on your self-hosted instance.
* `https://www.googleapis.com/auth/drive.appdata` is used solely to read, write, and rotate Henyali's own encrypted backup files (`vault.v1.enc` and `vault.v1.prev.enc`) inside your hidden Drive application data folder.

Henyali's use of information received from Google APIs adheres to the Google API Services User Data Policy, including the Limited Use requirements.

## 4. Zero-Knowledge Boundary

When using a self-hosted `apps/cloud-auth` broker, the server never receives or stores your Vault Passphrase, Emergency Recovery Key, decryption keys, plaintext secrets, or `vault.v1.enc` bytes. Encrypted backups travel directly between your device or browser and Google Drive over HTTPS.
