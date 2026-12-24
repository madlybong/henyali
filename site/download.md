# Download Henyali (Beta)

Henyali is distributed as a portable, zero-installer binary — no admin rights, no Electron runtime, and zero telemetry.

::: warning Public Beta (`v0.2.0-beta.1`) — Windows SmartScreen Note
Beta Windows builds are currently **unsigned** while we fund a code-signing certificate via [GitHub Sponsors](https://github.com/sponsors/madlybong). Windows Defender SmartScreen may display *"Windows protected your PC — Unknown publisher"*. You can always verify the SHA-256 checksum below or build directly from source.
:::

## Windows 10 / 11 (x64 Portable)

1. Open [GitHub Releases](https://github.com/madlybong/henyali/releases).
2. Download `henyali-0.2.0-windows-x64.zip` and `SHA256SUMS.txt`.
3. Verify integrity in PowerShell before extracting:
   ```powershell
   Get-FileHash .\henyali-0.2.0-windows-x64.zip -Algorithm SHA256
   ```
   Confirm the printed hash matches `SHA256SUMS.txt`.
4. Extract to any folder and run **`henyali-desktop.exe`**.

* **Binary size:** ~820 KB native C++20 Win32 + WebView2 host (requires Microsoft Edge WebView2 Runtime, built into Windows 10/11).
* **Data location:** `%LOCALAPPDATA%\Henyali\vault.v1.enc`.
* **Upgrading:** Close Henyali via Tray → **Quit Henyali** (or <kbd>Ctrl</kbd>+<kbd>Q</kbd>), extract the new version over the old folder, and relaunch — your encrypted vault stays untouched.

## Linux (Debian 12/13 & Ubuntu 22.04/24.04 Server)

Download the `.deb` package from [GitHub Releases](https://github.com/madlybong/henyali/releases) for `henyali-server`, or build from source below. See [Self-Host for Free](/guide/self-hosting) for deployment details.

## Build From Source

```bash
git clone https://github.com/madlybong/henyali.git
cd henyali

# 1. Build Vue 3 workspace UI with Bun
cd web && bun install && bun run build && cd ..

# 2. Build Windows MSVC Release (from VS 2022 Developer Prompt with VCPKG_ROOT set)
cmake --preset windows-msvc-release -DCMAKE_CXX_COMPILER=cl
cmake --build --preset windows-msvc-release
ctest --preset windows-msvc-release --output-on-failure
```

## Next Steps

* Follow [Getting Started](/guide/getting-started) to set your passphrase and print your Emergency Recovery Card.
* Read [Architecture & Crypto](/architecture) to inspect the zero-knowledge envelope design.
