# Everyday Workspace

Henyali is designed so software developers, founders, art directors, and business owners can organize sensitive information comfortably without feeling like they are fighting a spreadsheet.

## Notion-Style Block Pages

Click **New Page** (or press `Ctrl+N`) and choose a starter template or type `/` to insert blocks:

* **Text & Headings** — Plain notes, runbooks, client briefs, onboarding checklists.
* **Masked Secret Block** — Copy-first card that hides passwords, API tokens, or license numbers until you click reveal, with a built-in **CSPRNG password & passphrase generator**.
* **Key-Value Table (`.env` Ready)** — Store environment variables (`API_KEY`, `DB_URL`, etc.) cleanly with individual secret masking and one-click `.env` copy/export.
* **Checklist** — Track launch tasks, rotation reminders, or travel documents.
* **Code Block** — Syntax-highlighted editor powered by CodeMirror 6 (JSON, YAML, Markdown, config snippets).
* **Divider** — Clean visual breathing room.

## Instant Copy Without Leaving Your Work

1. Press **`Ctrl+K`** (or **`Ctrl+Alt+H`** from anywhere in Windows!).
2. Type the page name or secret label (for example `Stripe` or `API_KEY`).
3. Hit Enter to copy the secret directly to your clipboard — **without even opening the page**.

## Clipboard Protection (Windows)

Whenever you copy a secret inside Henyali:

* It is excluded from **Windows Clipboard History (`Win+V`)** and **Cloud Clipboard sync**.
* A subtle countdown pill clears it automatically after **30 seconds** (configurable in Settings → General) — only if you haven't copied something else in the meantime.

## Continuous Auto-Save

Every edit saves **encrypted locally after 600ms** (and immediately flushes when switching pages, closing to tray, locking, or quitting) — zero manual save required.
