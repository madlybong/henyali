# Everyday Workspace

Henyali organizes API keys, credentials, environment variables, and notes into structured pages instead of flat spreadsheet rows.

## Structured Block Pages

Press <kbd>Ctrl</kbd>+<kbd>N</kbd> (or click **New Page**) and type `/` to add blocks:

* **Text and Headings:** Plain notes, runbooks, client briefs, and operational procedures.
* **Masked Secret Block:** Copy-first field that masks passwords, API tokens, and license keys until revealed, with a built-in CSPRNG password and passphrase generator.
* **Key-Value Table (`.env` Ready):** Store environment variables (`API_KEY`, `DB_URL`) with per-row masking and one-click `.env` copy or export.
* **Checklist:** Track rotation tasks, release checks, or travel documents.
* **Code Block:** Syntax-highlighted editor powered by CodeMirror 6 (JSON, YAML, Markdown, configuration files).
* **Divider:** Visual separation between sections on longer pages.

## Quick Find and Direct Copy

1. Press <kbd>Ctrl</kbd>+<kbd>K</kbd> inside the app, or <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>H</kbd> from anywhere in Windows.
2. Type a page title or secret label (for example `Stripe` or `API_KEY`).
3. Press <kbd>Enter</kbd> to copy the secret value straight to your clipboard without opening the page.

## Windows Clipboard Protection

Every secret copied inside Henyali is handled with two safeguards:

* Excluded from Windows Clipboard History (<kbd>Win</kbd>+<kbd>V</kbd>) and Cloud Clipboard sync.
* Automatically cleared after **30 seconds** (configurable under **Settings -> General**), only if you have not copied new content in the meantime.

## Atomic 600ms Local Auto-Save

Every edit is encrypted and written atomically to local disk **600ms** after you pause typing. Pending changes also flush immediately when switching pages, minimizing to the tray, locking the vault, or quitting.
