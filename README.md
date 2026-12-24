<p align="center">
  <img src="docs/assets/henyali-banner.svg" alt="Henyali (হেঁয়ালি) — Zero-Knowledge Native C++20 Encrypted Workspace" width="100%" />
</p>

<p align="center">
  <a href="https://madlybong.github.io/henyali/"><img src="https://img.shields.io/badge/Docs-Website%20%26%20Guide-c8102e?style=flat-square" alt="Documentation" /></a>
  <a href="https://github.com/madlybong/henyali/releases"><img src="https://img.shields.io/badge/Release-v0.2.0--beta.1-f59e0b?style=flat-square" alt="Beta Release" /></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-Apache--2.0-27272a?style=flat-square" alt="Apache-2.0 License" /></a>
  <img src="https://img.shields.io/badge/Core-C%2B%2B20%20%7C%20OpenSSL%203.5-27272a?style=flat-square" alt="C++20" />
  <img src="https://img.shields.io/badge/UI-Vue%203%20%7C%20Bun%20%7C%20VitePress-27272a?style=flat-square" alt="Vue 3 + Bun + VitePress" />
  <a href="https://github.com/sponsors/madlybong"><img src="https://img.shields.io/badge/Sponsor-GitHub%20Sponsors-c8102e?style=flat-square&logo=githubsponsors&logoColor=white" alt="Sponsor on GitHub" /></a>
</p>

<p align="center">
  <strong>Henyali</strong> (<em>হেঁয়ালি</em> — Bengali for <em>riddle, enigma, or cipher</em>) is a free, open-source, zero-knowledge encrypted workspace for <strong>API keys, passwords, <code>.env</code> secrets, and private notes</strong>.<br/>
  Native <strong>991 KB C++20</strong> desktop app (<strong>5.6 MB</strong> complete portable ZIP). Zero Electron bloat. Zero subscriptions. Synced directly to your own Google Drive.
</p>

> [!NOTE]
> **Public Beta (`v0.2.0-beta.1`):** Henyali is free for personal, team, business, and commercial self-hosting under **Apache-2.0**. Always keep an offline copy of your **Emergency Recovery Card** and periodic encrypted backup exports.

---

## Why Henyali?

Most tools force an awkward tradeoff:
- **Notion / Obsidian** feel calm for writing, but aren't purpose-built zero-knowledge secret vaults.
- **Bitwarden / 1Password** excel at browser logins, but feel stiff for `.env` blocks, API key tables, and project notes.
- **KeePassXC** is rock-solid, but looks dated for non-technical founders, designers, and teammates.

**Henyali bridges that gap:** Notion-calm block pages, native C++20 security ergonomics (`Win+V` clipboard exclusion, `WTS_SESSION_LOCK` memory wiping, `Ctrl+Alt+H` global summon), and direct zero-knowledge backup inside **your own Google Drive `appDataFolder`**.

---

## Zero-Knowledge Architecture

```mermaid
flowchart LR
    subgraph Device["Your PC / Browser (Plaintext ONLY Here)"]
        Desk["henyali-desktop.exe<br/>C++20 Win32 + WebView2 (991 KB)<br/>OpenSSL 3.5 (AES-256-GCM + Argon2id)"]
        Web["Emergency Web Vault (/vault)<br/>Vue 3 + WebCrypto + Argon2id WASM"]
    end

    subgraph Drive["Your Own Google Drive"]
        AppData["Hidden appDataFolder<br/>vault.v1.enc + vault.v1.prev.enc<br/>If-Match / 412 Optimistic Locking"]
    end

    subgraph Broker["Optional Self-Hosted Broker (Deno Deploy + Neon)"]
        Auth["apps/cloud-auth<br/>OAuth Broker & Device Revocation<br/>ZERO Vault Bytes · Invite-Only Default"]
    end

    Desk -- "Direct HTTPS (vault.v1.enc)" --> AppData
    Web -- "Direct CORS (vault.v1.enc)" --> AppData
    Desk -. "Short-lived token & metadata only" .-> Auth
    Web -. "Short-lived token & metadata only" .-> Auth
```

- **Strict Client-Side Encryption (`AVLT` v1):** `AES-256-GCM` + `Argon2id` (`m=64 MiB, t=3, p=1`) + `HKDF-SHA-256`, with **bit-for-bit C++ ↔ Browser WebCrypto parity** verified by shared golden test vectors (`tests/vectors/`).
- **Direct Google Drive Transfer:** Encrypted backups move strictly between your device/browser and Google Drive (`https://www.googleapis.com/auth/drive.appdata`). Note: Google classifies `drive.appdata` as a *Sensitive scope* (free review for public apps; no review needed for personal/team Testing mode up to 100 users).

---

## Highlights (`v0.2.0-beta.1`)

- **Notion-Style Block Workspace:** `/` slash menu, starter templates (Login, API Keys, License/ID, Checklist), masked Secret cards with CSPRNG password/passphrase generator, `.env` key-value tables, CodeMirror 6 code blocks, and instant **`Ctrl+K`** copy-without-opening.
- **Visual 6-State Local ↔ Drive Sync:** Live sidebar card + clickable details popover comparing **This PC** vs. **Google Drive** (revision, size, SHA-256 match, safety copy badge, recent sync log) — mirrored directly to the Windows system tray tooltip.
- **System Tray & Background Run:** Single-instance wake, `TaskbarCreated` recovery, Close (`X`) hides to tray after flushing saves, opt-in **Start with Windows** (`--background`, no UAC required), and 5-minute background sync checks.
- **Global & In-App Shortcuts:** **`Ctrl+Alt+H`** (summon & Quick Find anywhere in Windows) and **`Ctrl+Shift+Alt+L`** (instant lock) with live collision detection, plus full in-app shortcuts (**`Ctrl+/`** cheat-sheet).
- **Calm Native OS Notifications:** Quiet Windows 10/11 notifications for sync conflicts, errors, revoked devices, sign-in completion, and lock events — never containing secret values.
- **Dead-PC Recovery & Emergency Web Vault:** Printable **Emergency Recovery Card** with offline SVG QR code, remote lost-PC revocation (`/account`), and 100% in-browser decryption (`/vault`).
- **Self-Hostable for Free:** Deploy `apps/cloud-auth` on Deno Deploy + Neon Postgres (zero credit card, strict `ALLOW_PUBLIC_SIGNUP=false` invite-only default) or self-host `henyali-server` on Debian/Ubuntu/Docker.

---

## Quick Start

### Documentation & User Guide
Visit **[https://madlybong.github.io/henyali/](https://madlybong.github.io/henyali/)** for step-by-step setup, everyday usage, sync/recovery guides, and free team self-hosting instructions.

### 1. Web UI (`web/`) & Docs Site (`site/`) with Bun
```bash
# Web Workspace UI
cd web
bun install
bun run typecheck
bun run test
bun run build

# Landing Page & User Docs (VitePress)
cd ../site
bun install
bun run docs:dev     # local preview
bun run docs:build   # static output in site/.vitepress/dist
```

### 2. Native C++20 Desktop & Server (Windows MSVC + vcpkg)
Open a **Visual Studio 2022 Developer Command Prompt** (`vcvars64.bat`) with `VCPKG_ROOT` set:
```bat
cmake --preset windows-msvc-release -DCMAKE_CXX_COMPILER=cl
cmake --build --preset windows-msvc-release
ctest --preset windows-msvc-release --output-on-failure
```

### 3. Linux Server (Debian 12/13 or Ubuntu 22.04/24.04 LTS)
```bash
sudo apt-get install -y build-essential cmake ninja-build git curl zip unzip tar pkg-config perl autoconf automake libtool
cmake --preset linux-gcc-release
cmake --build --preset linux-gcc-release
ctest --preset linux-gcc-release --output-on-failure
cd build/linux-gcc-release && cpack -G DEB
```

### 4. Self-Hosted Cloud Auth Broker (`apps/cloud-auth/`) with Deno
```bash
cd apps/cloud-auth
deno task check
deno task test
```

---

## Repository Layout

```text
henyali/
├── apps/
│   ├── desktop-win/     # Thin native C++20 Win32 + WebView2 host (991 KB)
│   ├── server-linux/    # Single-user C++20 zero-knowledge relay + SPA server
│   └── cloud-auth/      # Optional Deno Deploy + Neon Postgres OAuth broker (invite-only default)
├── libs/vault_core/     # Shared C++20 crypto, merge, storage & sync engine
├── web/                 # Vue 3 + TypeScript + Tailwind v4 + Reka UI workspace
├── site/                # Bun + VitePress landing page & beta user docs
├── packaging/           # Debian systemd/.deb, Docker & Windows NSIS configs
├── tests/               # Catch2 C++ tests + shared C++ ↔ TS golden crypto vectors
└── docs/                # Architecture, deployment & OAuth verification guides
```

---

## Tech Stack (100% Permissive Licenses)

| Layer | Technology | License |
| :--- | :--- | :--- |
| Core Engine | C++20 (`CMake` + `Ninja` + `vcpkg`) | Apache-2.0 |
| Native Crypto | OpenSSL 3.5 (`AES-256-GCM`, `Argon2id`, `HKDF-SHA-256`) | Apache-2.0 |
| Browser Crypto | WebCrypto `SubtleCrypto` + `hash-wasm` Argon2id WASM | Built-in / MIT |
| Windows Host | Win32 + Microsoft Edge WebView2 SDK + WIL | BSD-3-Clause / MIT |
| Shared Web UI | Vue 3 + TypeScript + Tailwind CSS v4 + Reka UI + Pinia + CodeMirror 6 | MIT |
| Docs & Website | **Bun** + **VitePress** (GitHub Pages) | MIT |
| Optional Broker | **Deno** + Hono + Neon Postgres (invite-only default) | MIT |
| Testing | Catch2 + Vitest + Deno Test + libFuzzer | BSL-1.0 / MIT |

---

## Support This Project — Buy Me a Beer

Henyali is free forever with zero license walls — use it personally, with your team, or across your business. If you find it useful, consider **[buying me a beer on GitHub Sponsors](https://github.com/sponsors/madlybong)** or leaving a star on the repository!

## Security & License

- **Security Policy:** See [SECURITY.md](SECURITY.md) — please report vulnerabilities privately via GitHub Security Advisories.
- **Contributing:** See [CONTRIBUTING.md](CONTRIBUTING.md).
- **License:** [Apache-2.0](LICENSE) — free for personal, team, commercial, and organizational self-hosting.
