# Debian / Ubuntu Deployment Guide

## Option A: Native `.deb` Package + Hardened `systemd` + Caddy (Recommended)
1. Build and install the `.deb` package:
   ```bash
   cmake --preset linux-gcc-release
   cmake --build --preset linux-gcc-release
   cd build/linux-gcc-release && cpack -G DEB
   sudo dpkg -i henyali-0.1.0-Linux.deb
   ```
2. Create `/etc/henyali/henyali.env` (`chmod 0600`):
   ```env
   HENYALI_PUBLIC_URL=https://vault.yourdomain.com
   HENYALI_OWNER_GOOGLE_EMAIL=you@gmail.com
   HENYALI_GOOGLE_CLIENT_ID=your-web-client-id.apps.googleusercontent.com
   HENYALI_GOOGLE_CLIENT_SECRET=your-web-client-secret
   ```
   *(Or use `systemd-creds encrypt` with `LoadCredentialEncrypted=oauth_secrets` for TPM2-sealed secret storage.)*
3. Copy `packaging/debian/Caddyfile.example` to `/etc/caddy/Caddyfile`, replace `vault.yourdomain.com`, and reload Caddy.
4. Start Henyali:
   ```bash
   sudo systemctl enable --now henyali-server
   sudo systemctl status henyali-server
   ```

## Option B: Docker Compose
```bash
cd packaging/docker
export HENYALI_GOOGLE_CLIENT_ID="..."
export HENYALI_GOOGLE_CLIENT_SECRET="..."
docker compose up -d --build
```
Place Caddy or Nginx in front terminating TLS 1.3 and forwarding to `127.0.0.1:8440`.
