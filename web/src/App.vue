<script setup lang="ts">
import { computed, onBeforeUnmount, onMounted, ref } from 'vue'
import {
  AlertTriangle,
  CheckSquare,
  CreditCard,
  FileText,
  FolderPlus,
  KeyRound,
  Keyboard,
  Layers,
  Lock,
  Moon,
  Plus,
  Search,
  Settings,
  ShieldCheck,
  Star,
  Sun,
  Tag,
  Terminal,
  Trash2,
} from 'lucide-vue-next'
import AuthUnlockView from '@/components/AuthUnlockView.vue'
import CommandPalette from '@/components/CommandPalette.vue'
import FolderTreeBranch from '@/components/FolderTreeBranch.vue'
import GoogleSetupSheet from '@/components/GoogleSetupSheet.vue'
import PageCanvas from '@/components/PageCanvas.vue'
import RecoveryKitModal from '@/components/RecoveryKitModal.vue'
import SettingsModal from '@/components/SettingsModal.vue'
import ShortcutsModal from '@/components/ShortcutsModal.vue'
import SyncStatusPopover from '@/components/SyncStatusPopover.vue'
import AccountSecurityView from '@/views/AccountSecurityView.vue'
import { countItemSecrets, getItemPreviewText } from '@/model/vaultDocument'
import { useUiStore } from '@/stores/uiStore'
import { useVaultStore } from '@/stores/vaultStore'

const isAccountRoute = computed(
  () => typeof window !== 'undefined' && window.location.pathname.startsWith('/account'),
)

const vault = useVaultStore()
const ui = useUiStore()
const newFolderPrompt = ref<{ parentId: string | null; name: string } | null>(null)
const syncPopoverRef = ref<{ openFromExternal: () => void } | null>(null)

let unsubscribeDesktopAction: (() => void) | null = null

async function onGlobalKeydown(ev: KeyboardEvent): Promise<void> {
  const mod = ev.ctrlKey || ev.metaKey
  const key = ev.key.toLowerCase()

  if (ev.key === 'F1' || (mod && key === '/')) {
    ev.preventDefault()
    ui.shortcutsOpen = !ui.shortcutsOpen
    return
  }

  if (mod && key === 'q' && vault.mode === 'desktop') {
    ev.preventDefault()
    await vault.quitDesktopApp()
    return
  }

  if (!vault.unlocked) return

  if (mod && key === 'k') {
    ev.preventDefault()
    ui.commandPaletteOpen = !ui.commandPaletteOpen
  } else if (mod && key === 'n') {
    ev.preventDefault()
    await vault.createPage('blank')
  } else if (mod && ev.shiftKey && key === 's') {
    ev.preventDefault()
    await handleManualSync()
  } else if (mod && !ev.shiftKey && key === 's') {
    ev.preventDefault()
    try {
      await vault.flushPendingSave()
      ui.toast('Saved encrypted locally', 'success')
    } catch (e) {
      ui.toast('Save failed', 'error', e instanceof Error ? e.message : String(e))
    }
  } else if (mod && key === 'l') {
    ev.preventDefault()
    await vault.lock()
  } else if (mod && ev.key === ',') {
    ev.preventDefault()
    ui.settingsOpen = true
  }
}

function onBeforeUnload(): void {
  void vault.flushPendingSave()
}

onMounted(async () => {
  if (isAccountRoute.value) {
    ui.applyTheme(true)
    return
  }
  window.addEventListener('keydown', onGlobalKeydown)
  window.addEventListener('beforeunload', onBeforeUnload)

  unsubscribeDesktopAction = vault.onDesktopAction((ev) => {
    if (ev.type === 'open_quick_find') {
      if (vault.unlocked) {
        ui.commandPaletteOpen = true
      }
    } else if (ev.type === 'notification_click') {
      if (ev.action === 'open_conflicts') {
        vault.navFilter = { kind: 'conflicts' }
      } else if (ev.action === 'open_sync_popover') {
        syncPopoverRef.value?.openFromExternal()
      } else if (ev.action === 'open_auth') {
        ui.settingsOpen = true
      }
    }
  })

  await vault.bootstrap()
  ui.applyTheme(vault.systemDark)
})

onBeforeUnmount(() => {
  window.removeEventListener('keydown', onGlobalKeydown)
  window.removeEventListener('beforeunload', onBeforeUnload)
  unsubscribeDesktopAction?.()
})

async function handleManualSync(): Promise<void> {
  try {
    if (!vault.auth.authenticated) {
      const outcome = await vault.startGoogleLogin()
      if (outcome === 'needs_setup') {
        ui.googleSetupOpen = true
      } else {
        ui.toast('Finish signing in in your browser', 'info')
      }
      return
    }
    const res = await vault.syncNow()
    ui.toast(
      'Synced with Google Drive',
      res.conflictCount ? 'warning' : 'success',
      res.conflictCount ? `${res.conflictCount} conflict copy saved for review` : undefined,
    )
  } catch (e) {
    ui.toast('Could not sync right now', 'error', e instanceof Error ? e.message : String(e))
  }
}

async function onGoogleConfigured(): Promise<void> {
  const outcome = await vault.startGoogleLogin()
  if (outcome === 'started') {
    ui.toast('Finish signing in in your browser', 'info')
  }
}

async function submitNewFolder(): Promise<void> {
  if (!newFolderPrompt.value || !newFolderPrompt.value.name.trim()) {
    newFolderPrompt.value = null
    return
  }
  await vault.createFolder(newFolderPrompt.value.name, newFolderPrompt.value.parentId)
  newFolderPrompt.value = null
}

function getItemIcon(iconName?: string, itemType?: string) {
  switch (iconName) {
    case 'key':
      return KeyRound
    case 'terminal':
      return Terminal
    case 'card':
      return CreditCard
    case 'check':
      return CheckSquare
    default:
      return itemType === 'kv_set' ? KeyRound : FileText
  }
}

function formatRelativeDate(iso: string): string {
  if (!iso) return ''
  const d = new Date(iso)
  const diffMin = Math.floor((Date.now() - d.getTime()) / 60000)
  if (diffMin < 1) return 'Just now'
  if (diffMin < 60) return `${diffMin}m ago`
  const diffHr = Math.floor(diffMin / 60)
  if (diffHr < 24) return `${diffHr}h ago`
  const diffDay = Math.floor(diffHr / 24)
  if (diffDay < 7) return `${diffDay}d ago`
  return iso.slice(0, 10)
}
</script>

<template>
  <AccountSecurityView v-if="isAccountRoute" />

  <div v-else class="relative flex h-full w-full flex-col bg-bg-base text-text-primary" @pointerdown="vault.touchActivity()">
    <!-- Gentle Loading State -->
    <div v-if="!vault.initialized" class="flex h-full items-center justify-center">
      <div class="flex items-center gap-2.5 text-sm text-text-secondary">
        <ShieldCheck class="h-5 w-5 animate-pulse text-accent" />
        Opening Henyali...
      </div>
    </div>

    <!-- Calm Welcome / Lock Screen -->
    <AuthUnlockView v-else-if="!vault.unlocked" />

    <!-- Warm-Neutral Studio 3-Pane Workspace -->
    <div v-else class="flex h-full overflow-hidden">
      <!-- Left Navigation Sidebar -->
      <aside class="flex w-60 shrink-0 flex-col border-r border-border-subtle bg-bg-panel">
        <div class="flex items-center gap-2.5 px-4 py-3.5">
          <div class="flex h-7 w-7 items-center justify-center rounded-lg bg-accent-soft text-accent">
            <ShieldCheck class="h-4 w-4" />
          </div>
          <span class="flex-1 truncate text-sm font-semibold tracking-tight">Henyali</span>
          <button
            type="button"
            title="Keyboard shortcuts (Ctrl+/)"
            class="rounded-lg p-1.5 text-text-muted transition hover:bg-bg-hover hover:text-text-primary cursor-pointer"
            @click="ui.shortcutsOpen = true"
          >
            <Keyboard class="h-3.5 w-3.5" />
          </button>
          <button
            type="button"
            :title="ui.isDark ? 'Switch to Light Mode' : 'Switch to Dark Mode'"
            class="rounded-lg p-1.5 text-text-muted transition hover:bg-bg-hover hover:text-text-primary cursor-pointer"
            @click="ui.toggleTheme()"
          >
            <Sun v-if="ui.isDark" class="h-3.5 w-3.5" />
            <Moon v-else class="h-3.5 w-3.5" />
          </button>
        </div>

        <!-- Quick Find + Primary New Page CTA -->
        <div class="space-y-2 px-3 pb-3">
          <button
            type="button"
            class="flex w-full items-center gap-2 rounded-xl border border-border-subtle bg-bg-elevated px-3 py-1.5 text-xs text-text-muted transition hover:border-border-strong hover:text-text-primary cursor-pointer"
            @click="ui.commandPaletteOpen = true"
          >
            <Search class="h-3.5 w-3.5" />
            <span class="flex-1 text-left">Quick Find...</span>
            <kbd class="font-mono text-[10px]">Ctrl+K</kbd>
          </button>

          <button
            type="button"
            class="flex w-full items-center justify-center gap-1.5 rounded-xl bg-accent px-3 py-2 text-xs font-semibold text-slate-950 transition hover:bg-accent-hover cursor-pointer"
            @click="vault.createPage('blank')"
          >
            <Plus class="h-4 w-4" />
            New Page
          </button>
        </div>

        <nav class="flex-1 overflow-y-auto px-2 py-1 space-y-5">
          <div class="space-y-0.5">
            <button
              type="button"
              class="flex w-full items-center gap-2 rounded-lg px-2.5 py-1.5 text-xs transition cursor-pointer"
              :class="vault.navFilter.kind === 'all' ? 'bg-bg-active text-accent font-medium' : 'text-text-secondary hover:bg-bg-hover hover:text-text-primary'"
              @click="vault.navFilter = { kind: 'all' }"
            >
              <Layers class="h-3.5 w-3.5" />
              <span class="flex-1 text-left">All Pages</span>
              <span class="font-mono text-[10px] text-text-muted">{{ vault.stats.all }}</span>
            </button>
            <button
              type="button"
              class="flex w-full items-center gap-2 rounded-lg px-2.5 py-1.5 text-xs transition cursor-pointer"
              :class="vault.navFilter.kind === 'favorites' ? 'bg-bg-active text-accent font-medium' : 'text-text-secondary hover:bg-bg-hover hover:text-text-primary'"
              @click="vault.navFilter = { kind: 'favorites' }"
            >
              <Star class="h-3.5 w-3.5" />
              <span class="flex-1 text-left">Pinned</span>
              <span class="font-mono text-[10px] text-text-muted">{{ vault.stats.favorites }}</span>
            </button>
            <button
              v-if="vault.stats.conflicts > 0 || vault.navFilter.kind === 'conflicts'"
              type="button"
              class="flex w-full items-center gap-2 rounded-lg px-2.5 py-1.5 text-xs transition cursor-pointer"
              :class="vault.navFilter.kind === 'conflicts' ? 'bg-warning-soft text-warning font-medium' : 'text-warning hover:bg-warning-soft/70'"
              @click="vault.navFilter = { kind: 'conflicts' }"
            >
              <AlertTriangle class="h-3.5 w-3.5" />
              <span class="flex-1 text-left">Conflicts</span>
              <span class="font-mono text-[10px]">{{ vault.stats.conflicts }}</span>
            </button>
            <button
              type="button"
              class="flex w-full items-center gap-2 rounded-lg px-2.5 py-1.5 text-xs transition cursor-pointer"
              :class="vault.navFilter.kind === 'trash' ? 'bg-bg-active text-accent font-medium' : 'text-text-secondary hover:bg-bg-hover hover:text-text-primary'"
              @click="vault.navFilter = { kind: 'trash' }"
            >
              <Trash2 class="h-3.5 w-3.5" />
              <span class="flex-1 text-left">Trash</span>
              <span class="font-mono text-[10px] text-text-muted">{{ vault.stats.trash }}</span>
            </button>
          </div>

          <!-- Nested Folders -->
          <div>
            <div class="mb-1 flex items-center justify-between px-2.5">
              <span class="text-[10px] font-semibold uppercase tracking-wider text-text-muted">Folders</span>
              <button
                type="button"
                title="New folder"
                class="rounded p-0.5 text-text-muted hover:bg-bg-hover hover:text-text-primary cursor-pointer"
                @click="newFolderPrompt = { parentId: null, name: '' }"
              >
                <FolderPlus class="h-3.5 w-3.5" />
              </button>
            </div>
            <div v-if="newFolderPrompt" class="mb-1.5 flex gap-1 px-1.5">
              <input
                v-model="newFolderPrompt.name"
                autofocus
                type="text"
                placeholder="Folder name"
                class="min-w-0 flex-1 rounded-lg border border-accent bg-bg-elevated px-2 py-1 text-xs text-text-primary focus:outline-none"
                @keydown.enter.prevent="submitNewFolder"
                @keydown.esc="newFolderPrompt = null"
              />
              <button
                type="button"
                class="rounded-lg bg-accent px-2 text-[10px] font-semibold text-slate-950 cursor-pointer"
                @click="submitNewFolder"
              >
                Add
              </button>
            </div>
            <FolderTreeBranch
              :folders="vault.activeFolders"
              :parent-id="null"
              :depth="0"
              :selected-folder-id="vault.navFilter.kind === 'folder' ? vault.navFilter.folderId : null"
              @select="(id) => (vault.navFilter = { kind: 'folder', folderId: id })"
              @create-child="(pid) => (newFolderPrompt = { parentId: pid, name: '' })"
              @delete="(id) => vault.deleteFolder(id)"
            />
          </div>

          <!-- Tags -->
          <div v-if="vault.allTags.length > 0">
            <div class="mb-1 px-2.5 text-[10px] font-semibold uppercase tracking-wider text-text-muted">Tags</div>
            <div class="space-y-0.5">
              <button
                v-for="t in vault.allTags"
                :key="t.tag"
                type="button"
                class="flex w-full items-center gap-2 rounded-lg px-2.5 py-1 text-xs transition cursor-pointer"
                :class="vault.navFilter.kind === 'tag' && vault.navFilter.tag === t.tag ? 'bg-bg-active text-accent font-medium' : 'text-text-secondary hover:bg-bg-hover hover:text-text-primary'"
                @click="vault.navFilter = { kind: 'tag', tag: t.tag }"
              >
                <Tag class="h-3 w-3" />
                <span class="flex-1 truncate text-left">{{ t.tag }}</span>
                <span class="font-mono text-[10px] text-text-muted">{{ t.count }}</span>
              </button>
            </div>
          </div>
        </nav>

        <!-- Visual Local <-> Google Drive Sync Card & Details Popover -->
        <div class="border-t border-border-subtle p-3 space-y-2">
          <SyncStatusPopover ref="syncPopoverRef" />

          <div class="flex items-center gap-1">
            <button
              type="button"
              class="flex flex-1 items-center justify-center gap-1.5 rounded-lg border border-border-subtle bg-bg-elevated py-1.5 text-xs text-text-secondary transition hover:bg-bg-hover hover:text-text-primary cursor-pointer"
              @click="ui.settingsOpen = true"
            >
              <Settings class="h-3.5 w-3.5" />
              Settings
            </button>
            <button
              type="button"
              title="Lock Vault (Ctrl+L)"
              class="flex flex-1 items-center justify-center gap-1.5 rounded-lg border border-border-subtle bg-bg-elevated py-1.5 text-xs text-text-secondary transition hover:bg-danger-soft hover:text-danger cursor-pointer"
              @click="vault.lock()"
            >
              <Lock class="h-3.5 w-3.5" />
              Lock
            </button>
          </div>
        </div>
      </aside>

      <!-- Collapsible Middle Page List -->
      <section
        v-if="!ui.focusMode"
        class="flex w-72 shrink-0 flex-col border-r border-border-subtle bg-bg-panel/60"
      >
        <div class="border-b border-border-subtle p-3">
          <div class="relative">
            <Search class="absolute left-2.5 top-1/2 h-3.5 w-3.5 -translate-y-1/2 text-text-muted" />
            <input
              v-model="vault.searchQuery"
              type="text"
              placeholder="Filter pages..."
              class="w-full rounded-xl border border-border-subtle bg-bg-elevated py-1.5 pl-8 pr-3 text-xs text-text-primary placeholder:text-text-muted focus:border-accent focus:outline-none"
            />
          </div>
        </div>

        <div class="flex-1 overflow-y-auto p-2 space-y-1">
          <p v-if="vault.filteredItems.length === 0" class="px-4 py-12 text-center text-xs text-text-muted">
            No pages here yet. Click <strong>New Page</strong> to start.
          </p>
          <button
            v-for="item in vault.filteredItems"
            :key="item.id"
            type="button"
            class="flex w-full items-start gap-2.5 rounded-xl border p-2.5 text-left transition cursor-pointer"
            :class="
              vault.selectedItemId === item.id
                ? 'border-accent/40 bg-bg-active'
                : 'border-transparent hover:bg-bg-hover'
            "
            @click="vault.selectItem(item.id)"
          >
            <div class="mt-0.5 flex h-7 w-7 shrink-0 items-center justify-center rounded-lg bg-bg-elevated text-text-secondary">
              <component :is="getItemIcon(item.icon, item.type)" class="h-3.5 w-3.5" />
            </div>
            <div class="min-w-0 flex-1">
              <div class="flex items-center gap-1">
                <span class="truncate text-xs font-semibold text-text-primary">{{ item.title || 'Untitled Page' }}</span>
                <Star v-if="item.favorite" class="h-3 w-3 shrink-0 fill-warning text-warning" />
                <AlertTriangle v-if="item.tags.includes('sync-conflict')" class="h-3 w-3 shrink-0 text-warning" />
              </div>
              <p class="mt-0.5 truncate text-[11px] text-text-muted">
                {{ getItemPreviewText(item) }}
              </p>
              <div class="mt-1 flex items-center gap-2 text-[10px] text-text-muted">
                <span>{{ formatRelativeDate(item.updated_at) }}</span>
                <span v-if="countItemSecrets(item) > 0" class="rounded bg-bg-elevated px-1.5 py-0.2 font-medium text-text-secondary">
                  {{ countItemSecrets(item) }} {{ countItemSecrets(item) === 1 ? 'secret' : 'secrets' }}
                </span>
              </div>
            </div>
          </button>
        </div>
      </section>

      <!-- Spacious Notion-Style Page Canvas -->
      <main class="min-w-0 flex-1 overflow-hidden">
        <PageCanvas />
      </main>
    </div>

    <!-- In-App Drag-and-Drop Google OAuth Setup Sheet -->
    <GoogleSetupSheet @configured="onGoogleConfigured" />

    <!-- Emergency Recovery Card Modal (with offline QR code) -->
    <RecoveryKitModal
      :open="Boolean(vault.pendingRecoveryKey)"
      :recovery-key="vault.pendingRecoveryKey || ''"
      @confirmed="vault.pendingRecoveryKey = null"
    />

    <!-- Quick Find Command Palette (Ctrl+K) -->
    <CommandPalette />

    <!-- Keyboard Shortcuts Cheat-Sheet (Ctrl+/) -->
    <ShortcutsModal v-model:open="ui.shortcutsOpen" />

    <!-- Settings Modal -->
    <SettingsModal />

    <!-- Clipboard Auto-Clear Countdown Pill -->
    <div
      v-if="ui.clipboardCountdown > 0"
      class="fixed bottom-4 left-1/2 z-40 -translate-x-1/2 rounded-full border border-accent/40 bg-bg-panel px-4 py-1.5 text-xs font-medium text-accent shadow-lg"
    >
      Copied &mdash; clears from clipboard in {{ ui.clipboardCountdown }}s
    </div>

    <!-- Calm Toast Notifications -->
    <div class="fixed bottom-4 right-4 z-50 flex flex-col gap-2">
      <div
        v-for="t in ui.toasts"
        :key="t.id"
        class="max-w-xs rounded-xl border px-3.5 py-2.5 text-xs shadow-xl backdrop-blur"
        :class="{
          'border-accent/40 bg-bg-panel text-text-primary': t.kind === 'success',
          'border-danger/40 bg-danger-soft text-text-primary': t.kind === 'error',
          'border-warning/40 bg-warning-soft text-text-primary': t.kind === 'warning',
          'border-border-strong bg-bg-panel text-text-primary': t.kind === 'info',
        }"
      >
        <div class="font-semibold">{{ t.title }}</div>
        <div v-if="t.detail" class="mt-0.5 text-[11px] text-text-secondary">{{ t.detail }}</div>
      </div>
    </div>
  </div>
</template>
