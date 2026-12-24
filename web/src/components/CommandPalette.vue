<script setup lang="ts">
import { computed, ref, watch } from 'vue'
import { Copy, FileText, KeyRound, Lock, Plus, RefreshCw, Search } from 'lucide-vue-next'
import { DialogContent, DialogOverlay, DialogPortal, DialogRoot, DialogTitle } from 'reka-ui'
import { useVaultStore, type QuickSecretEntry } from '@/stores/vaultStore'
import { useUiStore } from '@/stores/uiStore'

const vault = useVaultStore()
const ui = useUiStore()
const query = ref('')

watch(
  () => ui.commandPaletteOpen,
  (open) => {
    if (open) query.value = ''
  },
)

const matchedPages = computed(() => {
  const q = query.value.trim().toLowerCase()
  const items = (vault.doc?.items ?? []).filter((i) => !i.deleted_at)
  if (!q) return items.slice(0, 6)
  return items
    .filter(
      (i) =>
        i.title.toLowerCase().includes(q) ||
        i.tags.some((t) => t.toLowerCase().includes(q)),
    )
    .slice(0, 6)
})

const matchedSecrets = computed(() => {
  const q = query.value.trim().toLowerCase()
  if (!q) return vault.quickSecrets.slice(0, 5)
  return vault.quickSecrets
    .filter(
      (s) =>
        s.label.toLowerCase().includes(q) ||
        s.pageTitle.toLowerCase().includes(q),
    )
    .slice(0, 6)
})

async function selectPage(id: string): Promise<void> {
  vault.navFilter = { kind: 'all' }
  await vault.selectItem(id)
  ui.commandPaletteOpen = false
}

async function quickCopy(entry: QuickSecretEntry): Promise<void> {
  await vault.copySecret(entry.value)
  ui.startClipboardCountdown(vault.clipboardClearSeconds)
  ui.toast(`Copied ${entry.label}`, 'success', `From "${entry.pageTitle}"`)
  ui.commandPaletteOpen = false
}

async function createQuickPage(): Promise<void> {
  ui.commandPaletteOpen = false
  await vault.createPage('blank')
}

async function runSync(): Promise<void> {
  ui.commandPaletteOpen = false
  try {
    const res = await vault.syncNow()
    ui.toast(
      'Backed up to Google Drive',
      res.conflictCount ? 'warning' : 'success',
      res.conflictCount ? `${res.conflictCount} conflict copy saved for review` : undefined,
    )
  } catch (e) {
    ui.toast('Backup failed', 'error', e instanceof Error ? e.message : String(e))
  }
}

async function runLock(): Promise<void> {
  ui.commandPaletteOpen = false
  await vault.lock()
}
</script>

<template>
  <DialogRoot v-model:open="ui.commandPaletteOpen">
    <DialogPortal>
      <DialogOverlay class="fixed inset-0 z-50 bg-black/50 backdrop-blur-xs" />
      <DialogContent
        class="fixed left-1/2 top-[16%] z-50 w-[92vw] max-w-lg -translate-x-1/2 overflow-hidden rounded-2xl border border-border-strong bg-bg-panel shadow-2xl"
      >
        <DialogTitle class="sr-only">Quick Find</DialogTitle>
        <div class="flex items-center gap-2.5 border-b border-border-subtle px-4 py-3">
          <Search class="h-4 w-4 text-text-muted" />
          <input
            v-model="query"
            autofocus
            type="text"
            placeholder="Find a page, copy a password, or run an action..."
            class="w-full bg-transparent text-sm text-text-primary placeholder:text-text-muted focus:outline-none"
          />
          <kbd class="rounded border border-border-strong bg-bg-elevated px-1.5 py-0.5 font-mono text-[10px] text-text-muted">ESC</kbd>
        </div>

        <div class="max-h-96 overflow-y-auto p-2 space-y-2">
          <!-- Direct Secret Quick Copy -->
          <div v-if="matchedSecrets.length > 0">
            <div class="px-2.5 py-1 text-[10px] font-semibold uppercase tracking-wider text-text-muted">
              Quick Copy
            </div>
            <button
              v-for="s in matchedSecrets"
              :key="s.id"
              type="button"
              class="flex w-full items-center gap-2.5 rounded-xl px-3 py-2 text-left text-sm transition hover:bg-bg-hover cursor-pointer"
              @click="quickCopy(s)"
            >
              <KeyRound class="h-4 w-4 shrink-0 text-accent" />
              <div class="min-w-0 flex-1">
                <div class="truncate text-xs font-medium text-text-primary">{{ s.label }}</div>
                <div class="truncate text-[10px] text-text-muted">{{ s.pageTitle }}</div>
              </div>
              <span class="inline-flex items-center gap-1 rounded-md bg-bg-elevated px-2 py-0.5 text-[10px] font-medium text-text-secondary">
                <Copy class="h-2.5 w-2.5" />
                Copy
              </span>
            </button>
          </div>

          <!-- Pages -->
          <div v-if="matchedPages.length > 0">
            <div class="px-2.5 py-1 text-[10px] font-semibold uppercase tracking-wider text-text-muted">
              Pages
            </div>
            <button
              v-for="item in matchedPages"
              :key="item.id"
              type="button"
              class="flex w-full items-center gap-2.5 rounded-xl px-3 py-2 text-left text-xs text-text-primary transition hover:bg-bg-hover cursor-pointer"
              @click="selectPage(item.id)"
            >
              <FileText class="h-4 w-4 shrink-0 text-text-muted" />
              <span class="flex-1 truncate font-medium">{{ item.title }}</span>
            </button>
          </div>

          <!-- Quick Actions -->
          <div>
            <div class="px-2.5 py-1 text-[10px] font-semibold uppercase tracking-wider text-text-muted">
              Actions
            </div>
            <button
              type="button"
              class="flex w-full items-center gap-2.5 rounded-xl px-3 py-2 text-left text-xs text-text-primary transition hover:bg-bg-hover cursor-pointer"
              @click="createQuickPage"
            >
              <Plus class="h-4 w-4 text-accent" />
              <span>Create New Page</span>
            </button>
            <button
              v-if="vault.auth.authenticated"
              type="button"
              class="flex w-full items-center gap-2.5 rounded-xl px-3 py-2 text-left text-xs text-text-primary transition hover:bg-bg-hover cursor-pointer"
              @click="runSync"
            >
              <RefreshCw class="h-4 w-4 text-accent" />
              <span>Back up to Google Drive now</span>
            </button>
            <button
              type="button"
              class="flex w-full items-center gap-2.5 rounded-xl px-3 py-2 text-left text-xs text-danger transition hover:bg-danger-soft cursor-pointer"
              @click="runLock"
            >
              <Lock class="h-4 w-4" />
              <span>Lock Henyali</span>
            </button>
          </div>
        </div>
      </DialogContent>
    </DialogPortal>
  </DialogRoot>
</template>
