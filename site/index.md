---
layout: home

hero:
  name: Henyali
  text: Your calm, zero-knowledge vault for keys, passwords & private notes.
  tagline: "হেঁয়ালি (Bengali for riddle / cipher) — A native C++20 (~820 KB) Notion-calm workspace encrypted locally with AES-256-GCM + Argon2id and backed up directly to your own Google Drive. Zero Electron. Zero subscription. 100% open source."
  image:
    src: /logo.svg
    alt: Henyali shield emblem
  actions:
    - theme: brand
      text: Get Started (Beta)
      link: /guide/getting-started
    - theme: alt
      text: Self-Host for Free
      link: /guide/self-hosting
    - theme: alt
      text: View on GitHub
      link: https://github.com/madlybong/henyali

features:
  - icon: "\U0001F510"
    title: True Zero-Knowledge Crypto
    details: OpenSSL 3.5 (AES-256-GCM, Argon2id, HKDF-SHA-256) natively on Windows and WebCrypto + Argon2id WASM in the browser — verified bit-for-bit via shared golden test vectors.
  - icon: "\U000026A1"
    title: Native C++20, Not Electron
    details: The Windows desktop executable is ~820 KB (using native Win32 + WebView2), starts instantly, excludes copied secrets from Win+V / Cloud Clipboard, and locks when Windows locks.
  - icon: "\U0001F4D3"
    title: Calm Workspace, Not a Clunky Table
    details: Notion-style block pages with / slash commands, masked Secret cards, .env key-value tables, checklists, CodeMirror 6 code blocks, and instant Ctrl+K secret copying.
  - icon: "\U00002601\U0000FE0F"
    title: Syncs to Your Own Google Drive
    details: Encrypted vault.v1.enc backups live strictly inside your hidden Google Drive appDataFolder with If-Match optimistic locking, 3-way merge, and visual 6-state Local vs. Drive status.
  - icon: "\U0001F5A5\U0000FE0F"
    title: Tray, Global Hotkeys & Alerts
    details: Close to system tray, optional Start with Windows (--background), customizable Ctrl+Alt+H Quick Find & Ctrl+Shift+Alt+L instant lock, and calm native OS notifications.
  - icon: "\U0001F511"
    title: Dead-PC Recovery & Self-Hosting
    details: Printable offline QR Emergency Recovery Card, Emergency Web Vault decryption in browser memory, and free Apache-2.0 self-hosting for individuals, teams, and organizations.
---

<div class="henyali-beta-strip">
  <strong>Public Beta (v0.2.0-beta.1):</strong> Henyali is free, open source (Apache-2.0), and actively evolving. Always keep an offline Emergency Recovery Card and periodic encrypted backup exports.
</div>

<div class="henyali-section">

## Why `Henyali` (হেঁয়ালি)?

In Bengali, **হেঁয়ালি** (*he-n-ya-li*) means a **riddle, enigma, or cipher** — the `n` preserves the nasal *chandrabindu* (`ঁ`) sound so the name reads effortlessly as a single word in English. Like *Enigma* before it, Henyali turns your private notes, `.env` keys, and passwords into an unbreakable riddle to everyone except you.

## How Henyali Compares

| Tool | Notion-calm secret blocks | Native < 2 MB C++20 | Zero-knowledge E2EE | Stored in your own Drive | Free for teams & business |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **Henyali (Beta)** | Yes | Yes (~820 KB) | Yes | Yes | Yes (Apache-2.0) |
| Notion | Partial | No (Electron) | No | No | Paid |
| KeePassXC | No | Yes (C++) | Yes | Manual | Yes |
| Bitwarden | Limited | No (Electron) | Yes | No | Paid for orgs |

## Free Forever — Buy Me a Beer?

Henyali has **no license walls, no paid tiers, and no tracking**. Use it personally, share the self-hosted setup with your team, or deploy it across your organization under **Apache-2.0**.

If Henyali saves you time or keeps your keys calm and organized, consider buying me a beer on [GitHub Sponsors](https://github.com/sponsors/madlybong) — or starring the repo on [GitHub](https://github.com/madlybong/henyali)!

</div>
