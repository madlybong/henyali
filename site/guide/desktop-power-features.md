# System Tray, Global Hotkeys & Notifications

Henyali is built to stay quietly out of your way until the exact second you need a key or password.

## System Tray & Background Run

* **Close (`X`) hides to tray:** Clicking the window close button flushes pending saves and hides Henyali cleanly to the Windows notification area (toggleable in **Settings → Desktop**).
* **Explorer restart safe:** Listens for Windows `TaskbarCreated` so the tray icon automatically recovers if `explorer.exe` restarts.
* **Dynamic Tray Menu:** Right-click the shield icon to inspect your live Google Drive sync status, **Open Henyali**, launch **Quick Find**, **Sync with Google Drive Now**, **Lock Vault Now**, toggle **Start with Windows**, or **Quit Henyali** completely.
* **Start with Windows (`--background`):** Opt-in under **Settings → Desktop** (uses `HKCU\...\Run` — no administrator prompt required). Launches quietly hidden in the tray at login.
* **Periodic Background Check:** Checks Google Drive every 5 minutes while unlocked & connected.

## Global OS Shortcuts (Work Anywhere in Windows)

| Shortcut | Action |
| :--- | :--- |
| <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>H</kbd> | Restore Henyali from anywhere & open **Quick Find** immediately |
| <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Alt</kbd>+<kbd>L</kbd> | Lock Vault immediately & wipe decryption keys from memory |

Customize either combination under **Settings → Desktop**. If another application already uses a combo, Henyali detects the `RegisterHotKey` collision and displays **`Status: conflict`** so you can pick a clean shortcut.

## In-App Keyboard Shortcuts

Press <kbd>Ctrl</kbd>+<kbd>/</kbd> (or <kbd>F1</kbd>) anytime to open the cheat-sheet modal:

| Shortcut | Action |
| :--- | :--- |
| <kbd>Ctrl</kbd>+<kbd>K</kbd> | Quick Find & direct secret copy |
| <kbd>Ctrl</kbd>+<kbd>N</kbd> | Create a new page |
| <kbd>Ctrl</kbd>+<kbd>S</kbd> | Force immediate encrypted local save |
| <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>S</kbd> | Force immediate Google Drive sync |
| <kbd>Ctrl</kbd>+<kbd>L</kbd> | Lock Vault immediately |
| <kbd>Ctrl</kbd>+<kbd>,</kbd> | Open Settings |
| <kbd>Ctrl</kbd>+<kbd>/</kbd> or <kbd>F1</kbd> | Open Keyboard Shortcuts modal |
| <kbd>Ctrl</kbd>+<kbd>Q</kbd> | Quit Henyali completely (flushes saves first) |
| <kbd>Escape</kbd> | Close active dialog, popover, or Quick Find |

## Calm Native OS Notifications

Henyali sends quiet, native Windows 10/11 notifications **only** when something matters — never on routine saves, and **never containing secret values, passphrases, or tokens**:

* Sync conflict detected *(click to open Conflicts)*
* Sync error / offline retry exhausted *(click to open Sync popover)*
* Device revoked or Google permission expired *(click to reconnect)*
* Google sign-in completed
* Vault auto-locked because Windows locked (`WTS_SESSION_LOCK`)
* One-time reminder the first time you minimize to tray

Toggle notifications anytime under **Settings → Desktop**.
