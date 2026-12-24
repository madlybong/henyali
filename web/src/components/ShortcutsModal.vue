<script setup lang="ts">
import { Keyboard, X } from 'lucide-vue-next'
import { DialogClose, DialogContent, DialogOverlay, DialogPortal, DialogRoot, DialogTitle } from 'reka-ui'
import { useVaultStore } from '@/stores/vaultStore'

const open = defineModel<boolean>('open', { required: true })
const vault = useVaultStore()

const inAppShortcuts = [
  { keys: 'Ctrl+K', desc: 'Quick Find & direct secret copy' },
  { keys: 'Ctrl+N', desc: 'Create a new page' },
  { keys: 'Ctrl+S', desc: 'Save encrypted changes locally now' },
  { keys: 'Ctrl+Shift+S', desc: 'Sync with Google Drive now' },
  { keys: 'Ctrl+L', desc: 'Lock vault immediately' },
  { keys: 'Ctrl+,', desc: 'Open Settings' },
  { keys: 'Ctrl+/', desc: 'Show this shortcuts cheat-sheet' },
  { keys: 'Ctrl+Q', desc: 'Quit Henyali completely (Desktop)' },
  { keys: 'Escape', desc: 'Close active dialog or menu' },
]
</script>

<template>
  <DialogRoot v-model:open="open">
    <DialogPortal>
      <DialogOverlay class="fixed inset-0 z-50 bg-black/50 backdrop-blur-xs" />
      <DialogContent
        class="fixed left-1/2 top-1/2 z-50 w-[92vw] max-w-md -translate-x-1/2 -translate-y-1/2 rounded-2xl border border-border-strong bg-bg-panel p-6 shadow-2xl"
      >
        <div class="mb-4 flex items-center justify-between">
          <DialogTitle class="flex items-center gap-2 text-base font-semibold text-text-primary">
            <Keyboard class="h-4 w-4 text-accent" />
            Keyboard Shortcuts
          </DialogTitle>
          <DialogClose class="rounded-lg p-1.5 text-text-muted hover:bg-bg-hover hover:text-text-primary cursor-pointer">
            <X class="h-4 w-4" />
          </DialogClose>
        </div>

        <div v-if="vault.mode === 'desktop'" class="mb-4 space-y-2">
          <div class="text-[10px] font-semibold uppercase tracking-wider text-text-muted">
            Global Shortcuts (Work Anywhere in Windows)
          </div>
          <div class="flex items-center justify-between rounded-xl border border-border-subtle bg-bg-elevated px-3 py-2 text-xs">
            <span class="text-text-secondary">Show Henyali &amp; Quick Find</span>
            <kbd class="rounded border border-border-strong bg-bg-panel px-2 py-0.5 font-mono text-[10.5px] text-text-primary">
              {{ vault.desktopPrefs?.global_hotkeys_enabled ? vault.desktopPrefs?.hotkey_summon : 'Disabled' }}
            </kbd>
          </div>
          <div class="flex items-center justify-between rounded-xl border border-border-subtle bg-bg-elevated px-3 py-2 text-xs">
            <span class="text-text-secondary">Lock Vault Instantly</span>
            <kbd class="rounded border border-border-strong bg-bg-panel px-2 py-0.5 font-mono text-[10.5px] text-text-primary">
              {{ vault.desktopPrefs?.global_hotkeys_enabled ? vault.desktopPrefs?.hotkey_lock : 'Disabled' }}
            </kbd>
          </div>
        </div>

        <div class="space-y-1.5">
          <div class="mb-1 text-[10px] font-semibold uppercase tracking-wider text-text-muted">
            In-App Shortcuts
          </div>
          <div
            v-for="s in inAppShortcuts"
            :key="s.keys"
            class="flex items-center justify-between rounded-lg px-2 py-1.5 text-xs hover:bg-bg-elevated"
          >
            <span class="text-text-secondary">{{ s.desc }}</span>
            <kbd class="rounded border border-border-strong bg-bg-elevated px-2 py-0.5 font-mono text-[10.5px] text-text-primary">
              {{ s.keys }}
            </kbd>
          </div>
        </div>
      </DialogContent>
    </DialogPortal>
  </DialogRoot>
</template>
