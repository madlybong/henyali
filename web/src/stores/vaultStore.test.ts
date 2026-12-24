import { beforeEach, describe, expect, it, vi } from 'vitest'
import { createPinia, setActivePinia } from 'pinia'
import { cloneDoc, createEmptyDocument, ensureItemBlocks, type VaultDocument } from '@/model/vaultDocument'
import type { ITransport } from '@/transport/types'

let savedDoc: VaultDocument | null = null
let saveCalls = 0
let lockCallback: (() => void) | null = null
let nextSyncError: string | null = null
let nextConflictIds: string[] = []
let trayUpdates: Array<{ state: string; label: string }> = []
let osNotifications: Array<{ title: string; body: string; severity: string; action?: string }> = []

const mockTransport: ITransport = {
  mode: 'desktop',
  onVaultLockedExternally(cb) {
    lockCallback = cb
  },
  async updateTrayStatus(state, label) {
    trayUpdates.push({ state, label })
  },
  async sendNativeNotification(title, body, severity, action) {
    osNotifications.push({ title, body, severity, action })
  },
  async getAppInfo() {
    return {
      mode: 'desktop',
      version: '0.2.0',
      vault_exists: savedDoc !== null,
      unlocked: false,
      oauth_configured: true,
      system_dark: false,
    }
  },
  async setNativeTheme() {},
  async openExternalUrl() {},
  async getAuthStatus() {
    return {
      authenticated: true,
      single_user: true,
      oauth_configured: true,
      user: { sub: 's1', email: 'owner@example.com', name: 'Owner' },
    }
  },
  async configureGoogleOAuth() {
    return { ok: true, oauth_configured: true, client_id_preview: '123...com' }
  },
  async startGoogleLogin() {
    return { started: true }
  },
  async cancelGoogleLogin() {},
  async logout() {},
  async getVaultMeta() {
    return { exists: savedDoc !== null, key_slots: [] }
  },
  async createVault() {
    savedDoc = createEmptyDocument('v-store-test', 'desktop')
    return {
      document: cloneDoc(savedDoc),
      recovery_key: 'AAAA-BBBB-CCCC',
      key_slots: [],
    }
  },
  async unlockVault() {
    if (!savedDoc) throw new Error('missing')
    return { document: cloneDoc(savedDoc), key_slots: [] }
  },
  async pullFromCloud() {
    return { exists: savedDoc !== null }
  },
  async saveVault(document) {
    saveCalls++
    savedDoc = cloneDoc(document)
    savedDoc.revision += 1
    return cloneDoc(savedDoc)
  },
  async syncVault() {
    if (nextSyncError) {
      throw new Error(nextSyncError)
    }
    const conflicts = [...nextConflictIds]
    nextConflictIds = []
    return {
      ok: true,
      pushed: true,
      pulled: false,
      merged: conflicts.length > 0,
      conflict_item_ids: conflicts,
      last_sync_at: '2026-12-24T00:00:00.000Z',
      document: cloneDoc(savedDoc!),
      meta: {
        exists: true,
        local_sha256: 'a'.repeat(64),
        remote_sha256: 'a'.repeat(64),
        last_sync_at: '2026-12-24T00:00:00.000Z',
        key_slots: [],
      },
    }
  },
  async rotatePassword() {
    return []
  },
  async rotateRecoveryKey() {
    return { recovery_key: 'NEW-KEY', key_slots: [] }
  },
  async exportEncrypted() {
    return { bytes: new Uint8Array([1, 2, 3]), filename: 'henyali-vault.v1.enc' }
  },
  async importEncrypted() {},
  async lockVault() {},
  async copySecret() {},
}

vi.mock('@/transport', () => ({
  getTransport: () => mockTransport,
}))

import { useVaultStore } from './vaultStore'

describe('vaultStore Notion-style blocks, auto-save flush & security lifecycle', () => {
  beforeEach(() => {
    savedDoc = null
    saveCalls = 0
    lockCallback = null
    nextSyncError = null
    nextConflictIds = []
    trayUpdates = []
    osNotifications = []
    setActivePinia(createPinia())
  })

  it('supports starter templates, flushes auto-save on page switch, quickSecrets, and wipes memory on lock', async () => {
    const store = useVaultStore()
    await store.bootstrap()
    expect(store.systemDark).toBe(false)

    await store.createVault('MasterPass#123')
    const loginPage = await store.createPage('login', 'Figma Studio')
    expect(loginPage.blocks?.some((b) => b.kind === 'secret' && b.field_kind === 'password')).toBe(true)

    // Schedule auto-save edit and immediately switch pages -> MUST flush (zero silent data loss!)
    const edited = cloneDoc(loginPage)
    const pwBlock = edited.blocks!.find((b) => b.field_kind === 'password')!
    pwBlock.value = 'auto-saved-password-xyz'
    store.scheduleAutoSave(edited, true)
    const callsBeforeSwitch = saveCalls

    const secondPage = await store.createPage('checklist', 'Launch Checklist')
    expect(saveCalls).toBeGreaterThan(callsBeforeSwitch)

    // quickSecrets flattens secret blocks for instant Ctrl+K copy
    expect(store.quickSecrets.some((s) => s.value === 'auto-saved-password-xyz')).toBe(true)

    // Switch back to verify flushed edit survived intact
    await store.selectItem(loginPage.id)
    expect(store.selectedItem?.blocks?.find((b) => b.field_kind === 'password')?.value).toBe('auto-saved-password-xyz')
    expect(secondPage.blocks?.[0]?.kind).toBe('checklist')

    // Legacy migration check (kv_fields + note_content -> blocks[])
    const legacy = cloneDoc(loginPage)
    legacy.blocks = []
    legacy.kv_fields = [{ id: 'k1', key: 'TOKEN', value: 'tok_123', sensitive: true, note: '' }]
    legacy.note_content = 'Some legacy note'
    const migrated = ensureItemBlocks(legacy)
    expect(migrated.length).toBe(2)
    expect(migrated[0]?.kind).toBe('kv_table')
    expect(migrated[1]?.kind).toBe('text')

    // External lock notification wipes all decrypted state
    expect(lockCallback).not.toBeNull()
    lockCallback!()
    expect(store.unlocked).toBe(false)
    expect(store.doc).toBeNull()
    expect(store.pendingRecoveryKey).toBeNull()
  })

  it('tracks 6-state Local<->Drive sync status, mirrors to tray, and fires calm alerts only on conflict/error/revoked', async () => {
    const store = useVaultStore()
    await store.bootstrap()
    await store.createVault('MasterPass#123')

    // Local created, not yet synced -> pending_local
    expect(store.syncState).toBe('pending_local')

    // Clean sync -> synced, silent (no OS notification spam!)
    await store.syncNow()
    expect(store.syncState).toBe('synced')
    expect(osNotifications.length).toBe(0)
    expect(trayUpdates.some((u) => u.state === 'synced')).toBe(true)

    // Local hash diverges from remote hash -> pending_local
    store.meta = { ...store.meta, local_sha256: 'b'.repeat(64), remote_sha256: 'a'.repeat(64) }
    expect(store.syncState).toBe('pending_local')

    // Sync conflict triggers calm warning OS notification pointing to open_conflicts
    nextConflictIds = ['item-conflict-1']
    await store.syncNow()
    expect(osNotifications.some((n) => n.severity === 'warning' && n.action === 'open_conflicts')).toBe(true)

    // Offline / network failure -> offline state + calm error alert
    nextSyncError = 'Network unreachable'
    await expect(store.syncNow()).rejects.toThrow('Network unreachable')
    expect(store.syncState).toBe('offline')
    expect(osNotifications.some((n) => n.severity === 'error')).toBe(true)

    // Device revoked -> error state & signs out cleanly
    nextSyncError = 'DEVICE_REVOKED: This device was revoked.'
    await expect(store.syncNow()).rejects.toThrow('DEVICE_REVOKED')
    expect(store.auth.authenticated).toBe(false)
    expect(store.syncState).toBe('not_connected')
  })
})
