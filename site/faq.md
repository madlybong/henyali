# Frequently Asked Questions

## Is Henyali free for teams and businesses?

Yes. Henyali is licensed under **Apache-2.0** with no paid tiers, seat limits, or license keys. You can use it personally, deploy it for a team, or self-host it inside an organization. Ongoing development is supported through [GitHub Sponsors](https://github.com/sponsors/madlybong).

## Why does Windows SmartScreen warn about an "Unknown publisher"?

Public beta builds (`v0.2.0-beta.1`) are currently unsigned. Authenticode code-signing certificates require an annual fee, and funding one is the first milestone on [GitHub Sponsors](https://github.com/sponsors/madlybong). In the meantime, verify `SHA256SUMS.txt` on the [Download](/download) page or compile directly from source.

## Can Henyali or Google read my passwords and notes?

No. Every note, secret card, `.env` table, and folder is compressed and encrypted locally using `AES-256-GCM` and `Argon2id` before leaving your machine. Google Drive receives only opaque `vault.v1.enc` ciphertext inside your hidden `appDataFolder`, and an optional self-hosted `apps/cloud-auth` broker never receives vault bytes or decryption keys.

## Why use Google Drive `appDataFolder` instead of a custom cloud database?

1. **You own the storage.** Your encrypted snapshot sits in your own Google Drive. Even if every Henyali server shuts down, your file stays in your account.
2. **Scoped access.** Google classifies `https://www.googleapis.com/auth/drive.appdata` as a **Sensitive** scope rather than a Restricted scope. It cannot read, list, or edit any other file in your Drive, and personal or team self-hosting in External Testing mode (up to 100 test users) avoids paid CASA audits.
3. **Zero blob hosting cost.** Because vault files never pass through the broker, self-hosting runs within free tiers on Deno Deploy and Neon Postgres with no credit card required.

## What happens if the author stops maintaining Henyali?

The full source code is public under Apache-2.0. The `AVLT` v1 binary format is documented openly on the [Architecture](/architecture) page, and any browser can decrypt your `vault.v1.enc` file using your passphrase or Emergency Recovery Card without contacting a central server.

## What happens if my computer dies?

If Google Drive backup is enabled:

1. Install Henyali Desktop on your new Windows PC, or open `/vault` on your self-hosted server in any browser on macOS, Linux, or Windows.
2. Sign in with the same Google account.
3. Unlock `vault.v1.enc` with your Vault Passphrase or your printed Emergency Recovery Card.

See [Recovery & Security](/guide/recovery-and-security) for the full walkthrough.

## What if I forget my passphrase and lose my Recovery Card?

Because Henyali is zero-knowledge, nobody can reset or recover your vault without at least one of those two credentials. Print your Emergency Recovery Card during setup and store it offline.

## Why native C++20 instead of Electron?

Electron applications bundle a full Chromium runtime for every desktop install. By pairing a thin native C++20 Win32 and WebView2 executable (**945 KB**, **5.6 MB** complete portable ZIP with OpenSSL 3 and libcurl) with a shared Vue 3 interface, Henyali launches fast, locks key memory with `VirtualLock`, excludes secrets from `Win+V`, and integrates natively with the Windows system tray and global hotkeys.

## Are macOS builds and hardware security keys planned?

Yes. Native macOS builds and Phase 2 hardware security key support (Windows Hello, TPM 2.0, FIDO2) are tracked alongside [GitHub Sponsors](https://github.com/sponsors/madlybong) milestones. Today, macOS and Linux users can access their Google Drive vault through the browser-based `/vault` recovery page.

## Does Henyali collect telemetry or analytics?

No. The desktop executable, Linux server, Cloud Auth broker, and this documentation website contain zero analytics, tracking pixels, ad cookies, or crash-reporting SDKs.
