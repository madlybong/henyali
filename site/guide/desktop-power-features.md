# System Tray, Global Hotkeys, and Alerts

Henyali runs quietly in the Windows notification area so credentials remain a single shortcut away without cluttering the taskbar.

## System Tray and Background Lifecycle

* **Close (`X`) hides to tray:** Closing the window flushes pending encrypted writes and minimizes Henyali to the notification area (configurable under **Settings -> Desktop**).
* **Explorer restart recovery:** Listens for Windows `TaskbarCreated` messages so the tray icon re-registers automatically if `explorer.exe` restarts.
* **Context menu:** Right-click the tray icon to view current Drive sync status, open Henyali, trigger Quick Find, run Sync Now, lock the vault immediately, toggle Start with Windows, or quit completely.
* **Start with Windows (`--background`):** Opt-in toggle writing to `HKCU\...\Run` with no administrator prompt. Launches hidden in the tray at sign-in.
* **Periodic background check:** Polls Google Drive every 5 minutes while unlocked and connected.

## Global Windows Shortcuts

| Shortcut | Action |
| :--- | :--- |
| <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>H</kbd> | Restore Henyali from anywhere in Windows and focus Quick Find |
| <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Alt</kbd>+<kbd>L</kbd> | Lock vault immediately and wipe decryption keys from memory |

Both combinations can be customized under **Settings -> Desktop**. If another program already binds a shortcut, Henyali detects the `RegisterHotKey` collision and reports `Status: conflict`.

## In-App Keyboard Shortcuts

Press <kbd>Ctrl</kbd>+<kbd>/</kbd> or <kbd>F1</kbd> anytime to open the shortcut reference modal:

| Shortcut | Action |
| :--- | :--- |
| <kbd>Ctrl</kbd>+<kbd>K</kbd> | Quick Find and direct secret copy |
| <kbd>Ctrl</kbd>+<kbd>N</kbd> | Create a new page |
| <kbd>Ctrl</kbd>+<kbd>S</kbd> | Force immediate encrypted local save |
| <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>S</kbd> | Force immediate Google Drive sync |
| <kbd>Ctrl</kbd>+<kbd>L</kbd> | Lock vault immediately |
| <kbd>Ctrl</kbd>+<kbd>,</kbd> | Open Settings |
| <kbd>Ctrl</kbd>+<kbd>/</kbd> or <kbd>F1</kbd> | Open Keyboard Shortcuts modal |
| <kbd>Ctrl</kbd>+<kbd>Q</kbd> | Quit Henyali completely (flushes saves first) |
| <kbd>Escape</kbd> | Close active dialog, popover, or Quick Find |

## Native Windows Notifications

Henyali triggers native Windows 10 and 11 notifications only when action is required. Routine clean saves remain silent, and alerts never contain secrets, passphrases, or tokens:

* Sync conflict detected (clicking opens Conflicts)
* Sync error or offline retry exhausted (clicking opens the Sync popover)
* Device revoked or Google authorization expired (clicking opens Sign-In)
* Google sign-in completed
* Vault auto-locked on Windows session lock (`WTS_SESSION_LOCK`)
* One-time notice the first time the window minimizes to the tray

Toggle notifications anytime under **Settings -> Desktop**.
