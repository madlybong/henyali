# Frequently Asked Questions

## Is Henyali really free for teams and businesses?

Yes. Henyali is licensed under **Apache-2.0** — no paid tiers, no seat limits, no license keys. You can use it personally, deploy it for your team, or self-host it across your organization. If you find it useful, consider [buying me a beer on GitHub Sponsors](https://github.com/sponsors/madlybong).

## Why does Windows show "Unknown publisher" (SmartScreen)?

Because `v0.2.0-beta.1` binaries are currently unsigned. Authenticode code-signing certificates cost money each year, and funding one is our **#1 GitHub Sponsors milestone**. In the meantime, you can verify `SHA256SUMS.txt` on the [Download](/download) page or build directly from source.

## Can Henyali or Google read my passwords and notes?

No. Every note, secret, `.env` table, and folder is compressed and encrypted locally on your device using `AES-256-GCM` + `Argon2id` before leaving your machine. Google Drive stores only unreadable `vault.v1.enc` bytes inside your hidden `appDataFolder`, and any optional self-hosted `apps/cloud-auth` server never receives vault bytes or decryption keys.

## Why Google Drive `appDataFolder` instead of your own cloud database?

1. **You own the storage:** Your encrypted backup lives inside your personal 15 GB Google Drive — even if every Henyali server disappears tomorrow, your encrypted file is still yours.
2. **Isolation:** `https://www.googleapis.com/auth/drive.appdata` cannot read, view, or touch any other file in your Drive.
3. **Zero hosting bill:** Because encrypted blobs never touch any Henyali server, self-hosting the optional OAuth broker stays well inside free tiers (Deno Deploy + Neon Postgres, zero credit card).

## What happens if my computer completely dies?

If you connected Google Drive backup:
1. Install Henyali Desktop on your new PC (or open `/vault` on your self-hosted server in any browser on macOS, Linux, or Windows).
2. Click **Continue with Google**.
3. Unlock `vault.v1.enc` with your **Vault Passphrase** or your printed **Emergency Recovery Card**.

See [Recovery & Security](/guide/recovery-and-security) for details.

## What if I forget my passphrase AND lose my Recovery Card?

Because Henyali is genuinely zero-knowledge, **nobody** can unlock your vault without at least one of them. Print your Emergency Recovery Card immediately after setup and store it somewhere safe offline.

## Why build with native C++20 instead of Electron?

Electron apps ship a full bundled Chromium browser (~200–350 MB RAM/disk) just to display text. By pairing a thin native **C++20 Win32 + WebView2** shell (~820 KB) with a shared Vue 3 interface, Henyali launches instantaneously, uses OpenSSL 3.5 directly, locks memory with `VirtualLock`, excludes secrets from `Win+V`, and integrates natively with the Windows tray and global hotkeys.

## Are macOS and mobile apps planned?

macOS native builds and Phase 2 hardware security keys (Windows Hello, TPM 2.0, YubiKey FIDO2 PRF) are on the roadmap — tracked alongside our [GitHub Sponsors milestones](https://github.com/sponsors/madlybong). Today, macOS and Linux users can already unlock and edit their Google Drive vault via the zero-knowledge Emergency Web Vault (`/vault`).

## Does Henyali collect any telemetry or analytics?

Zero. Neither the desktop app, the Linux server, the Cloud Auth broker, nor this documentation website uses analytics, tracking pixels, cookies for ads, or crash-reporting SDKs.
