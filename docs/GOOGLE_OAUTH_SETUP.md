# Google OAuth 2.0 & Drive `appDataFolder` Setup

Henyali uses the Google Drive hidden app-data **Sensitive** scope (free Google review for public apps; no review needed for personal/team Testing mode up to 100 users, and avoids the paid **Restricted**-scope CASA audit):
```text
openid email profile https://www.googleapis.com/auth/drive.appdata
```
This restricts access strictly to Henyali's hidden `appDataFolder` (the same isolation model used by WhatsApp backups) and avoids Google's restricted-scope CASA audit.

## 1. Create a Google Cloud Project
1. Go to [Google Cloud Console](https://console.cloud.google.com/).
2. Create a new project (e.g., `Henyali Vault`).
3. Navigate to **APIs & Services → Library** and enable **Google Drive API**.
4. Configure **OAuth consent screen** (External or Internal), add the scopes above, and add your Google account as a Test User (while in Testing mode).

## 2. Create Desktop Client Credentials (Windows App)
1. **APIs & Services → Credentials → Create Credentials → OAuth client ID**.
2. Application type: **Desktop app**.
3. Save the generated `client_id` and `client_secret` *(Google's token endpoint still requires `client_secret` even for Desktop PKCE flows)*.
4. Provide them via environment variables:
   - `HENYALI_GOOGLE_CLIENT_ID`
   - `HENYALI_GOOGLE_CLIENT_SECRET`
   Or place `%LOCALAPPDATA%\Henyali\oauth_config.json`:
   ```json
   {
     "client_id": "YOUR_DESKTOP_CLIENT_ID.apps.googleusercontent.com",
     "client_secret": "YOUR_DESKTOP_CLIENT_SECRET"
   }
   ```

## 3. Create Web Client Credentials (Debian / Ubuntu Server)
1. **Create Credentials → OAuth client ID → Web application**.
2. Add Authorized Redirect URI:
   ```text
   https://vault.yourdomain.com/auth/google/callback
   ```
3. Store credentials securely on your server (never commit secrets to git):
   ```bash
   sudo systemd-creds encrypt /tmp/oauth.json /etc/henyali/oauth_secrets.cred
   sudo shred -u /tmp/oauth.json
   ```
   Uncomment `LoadCredentialEncrypted=` in `/lib/systemd/system/henyali-server.service`.
