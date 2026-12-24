# Sync and Google Drive Backup

When connected to Google Drive, Henyali stores encrypted vault files exclusively inside your hidden **`appDataFolder`** (`https://www.googleapis.com/auth/drive.appdata`):

* `vault.v1.enc`: Current encrypted vault snapshot.
* `vault.v1.prev.enc`: Previous encrypted snapshot rotated on updates.

Henyali cannot list, read, modify, or delete any other file in your Google Drive.

## Interactive 6-State Sync Explorer

Select each state below to inspect the corresponding sidebar status card, Windows system tray tooltip, and native notification behavior:

<SyncStateDemo />

## Inspecting Local vs. Google Drive State

Click the bottom-left **Google Drive** card to open the comparison popover:

* Revision number, encrypted file size, and last saved timestamp for both **This PC** and **Google Drive**.
* SHA-256 checksum comparison (`SHA-256 match` or `Local ahead of Drive`) and confirmation that `vault.v1.prev.enc` exists.
* Recent sync activity log (last 5 events in the current session).
* Actions to run **Sync Now** (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>S</kbd>), **Review Conflicts**, or open **Manage Devices & Security**.

## Optimistic Locking and Safe Multi-Device Merge

Every upload uses HTTP **`If-Match`** optimistic concurrency control. If two computers modify the vault offline:

1. Google Drive rejects the stale write with `HTTP 412`.
2. Henyali downloads the remote encrypted file, decrypts it in memory, and executes a deterministic 3-way per-item merge.
3. Disjoint edits combine automatically with no data loss. Concurrent edits to the same page preserve both versions by creating a labeled `(Conflict Copy)` for explicit review.
