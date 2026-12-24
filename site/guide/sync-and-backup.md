# Sync & Google Drive Backup

When connected to Google Drive, Henyali stores encrypted backups exclusively inside your hidden **`appDataFolder`** (`https://www.googleapis.com/auth/drive.appdata`):

* `vault.v1.enc` — Your current encrypted vault snapshot.
* `vault.v1.prev.enc` — Automatic previous encrypted safety copy rotated on updates.

Henyali **cannot** see, read, modify, or delete any other file in your Google Drive.

## Interactive 6-State Sync Explorer

Click each state below to see the exact **Sidebar Status Card**, **Windows System Tray Tooltip**, and **Native OS Notification** behavior:

<SyncStateDemo />

## Inspecting Local vs. Google Drive Details

Click the bottom-left **Google Drive** card to open the **Local Vault ⇄ Google Drive** comparison popover:

* Revision number, encrypted file size, and last saved time on **This PC** vs. **Google Drive**.
* SHA-256 checksum verification (`SHA-256 match` / `Local ahead of Drive`) & **Safety copy present** badge.
* Recent sync activity log (last 5 events in your session).
* One-click **Sync Now** (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>S</kbd>), **Review Conflicts**, and **Manage Devices & Security**.

## Race-Free Multi-Device Merge

Every upload uses HTTP **`If-Match` optimistic locking**. If two computers edit your vault at the same time:

1. Google Drive rejects the stale write with `HTTP 412`.
2. Henyali downloads the remote encrypted vault, decrypts it in memory, and runs a **deterministic 3-way per-item merge**.
3. Disjoint edits merge seamlessly with zero data loss; concurrent edits on the same page save a labeled **`(Conflict Copy)`** for you to review cleanly.
