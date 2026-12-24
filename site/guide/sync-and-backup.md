# Sync & Google Drive Backup

When connected to Google Drive, Henyali stores encrypted backups exclusively inside your hidden **`appDataFolder`** (`https://www.googleapis.com/auth/drive.appdata`):

* `vault.v1.enc` — Your current encrypted vault snapshot.
* `vault.v1.prev.enc` — Automatic previous encrypted safety copy rotated on updates.

Henyali **cannot** see, read, modify, or delete any other file in your Google Drive.

## Visual 6-State Sync Status

Look at the bottom-left **Google Drive** card (mirrored live to your Windows system tray tooltip and menu):

| State | Meaning |
| :--- | :--- |
| **Synced · 2m ago** | Local vault checksum matches Google Drive exactly. |
| **Syncing with Drive...** | Encrypted upload or download is currently in progress. |
| **Saved locally · Syncing soon** | Changes are safely encrypted on this PC; Drive push is queued. |
| **Offline · Saved locally** | No internet connection — your work stays saved locally and retries automatically. |
| **Sync conflict · Review** | Two devices edited the exact same item while offline; both versions are preserved safely. |
| **Sync paused · Reconnect** | Device was revoked or Google permission expired — sign in again to resume backup. |

Click the status card to open the **Local Vault ⇄ Google Drive** details popover comparing:

* Revision number, encrypted file size, and last saved time on **This PC** vs. **Google Drive**.
* SHA-256 checksum match verification & **Safety copy present** badge.
* Recent sync activity log (last 5 events in your session).
* One-click **Sync Now (`Ctrl+Shift+S`)**, **Review Conflicts**, and **Manage Devices & Security**.

## Race-Free Multi-Device Merge

Every upload uses HTTP **`If-Match` optimistic locking**. If two computers edit your vault at the same time:

1. Google Drive rejects the stale write with `HTTP 412`.
2. Henyali downloads the remote encrypted vault, decrypts it in memory, and runs a **deterministic 3-way per-item merge**.
3. Disjoint edits merge seamlessly with zero data loss; concurrent edits on the same page save a labeled **`(Conflict Copy)`** for you to review cleanly.
