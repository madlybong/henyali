# Download Henyali (Beta)

Henyali ships as a portable native Windows application. There is no installer, no bundled Electron browser runtime, and no telemetry.

::: warning Public Beta (v0.2.0-beta.1): SmartScreen Notice
Windows beta builds are currently unsigned while code-signing is funded through [GitHub Sponsors](https://github.com/sponsors/madlybong). Windows Defender SmartScreen may display an "Unknown publisher" warning. Verify the SHA-256 checksum below or build directly from source before launching.
:::

## Verified Artifact Sizes

| Artifact | Measured Size | Contents |
| :--- | :--- | :--- |
| `henyali-desktop.exe` | **991 KB** (1,014,784 bytes) | Native C++20 Win32 and WebView2 host |
| `henyali-server.exe` | **627 KB** (642,048 bytes) | Standalone C++20 server binary |
| `henyali-0.2.0-windows-x64.zip` | **5.6 MB** (5,892,433 bytes) | Portable bundle: executables, OpenSSL 3 (`libcrypto-3-x64.dll`), `libcurl.dll`, `WebView2Loader.dll`, `spdlog.dll`, `fmt.dll`, `zlib1.dll`, and compiled Vue 3 UI |

## Windows 10 and 11 (x64 Portable)

1. Open [GitHub Releases](https://github.com/madlybong/henyali/releases).
2. Download `henyali-0.2.0-windows-x64.zip` and `SHA256SUMS.txt`.
3. Verify the checksum in PowerShell before extracting:

   ```powershell
   Get-FileHash .\henyali-0.2.0-windows-x64.zip -Algorithm SHA256
   ```

   Confirm the output matches `SHA256SUMS.txt`.
4. Extract to any folder and run `henyali-desktop.exe`.

* **Requirement:** Microsoft Edge WebView2 Runtime (preinstalled on Windows 10 and 11).
* **Vault path:** `%LOCALAPPDATA%\Henyali\vault.v1.enc`.
* **Upgrading:** Quit from the system tray (or press <kbd>Ctrl</kbd>+<kbd>Q</kbd>), extract the new release over the existing folder, and relaunch. Your encrypted vault file is preserved.

## Linux (Debian and Ubuntu Server)

Download the release package for `henyali-server` from [GitHub Releases](https://github.com/madlybong/henyali/releases) or build from source. See [Self-Host for Free](/guide/self-hosting) for deployment instructions using either the Deno Deploy OAuth broker or the native Linux server.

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

* Follow [Getting Started](/guide/getting-started) to create your first vault and print your Emergency Recovery Card.
* Read [Architecture & Crypto](/architecture) to inspect the `AVLT` v1 binary envelope.
