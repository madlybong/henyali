<script setup lang="ts">
import { computed, ref, watch } from 'vue'
import {
  AlertTriangle,
  ArrowDown,
  ArrowUp,
  Check,
  CheckSquare,
  Cloud,
  Code2,
  Copy,
  CreditCard,
  FileText,
  Heading2,
  History,
  KeyRound,
  Maximize2,
  Minimize2,
  Minus,
  Plus,
  RotateCcw,
  Star,
  Table2,
  Tag,
  Terminal,
  Trash2,
  Type,
} from 'lucide-vue-next'
import { generateUuidV4 } from '@/crypto/primitives'
import {
  cloneDoc,
  createBlock,
  ensureItemBlocks,
  type BlockKind,
  type ItemHistoryEntry,
  type PageBlock,
  type VaultItem,
} from '@/model/vaultDocument'
import { buildStarterBlocks, useVaultStore, type PageStarter } from '@/stores/vaultStore'
import { useUiStore } from '@/stores/uiStore'
import KvTableBlock from './KvTableBlock.vue'
import SecretBlock from './SecretBlock.vue'

const vault = useVaultStore()
const ui = useUiStore()

const draft = ref<VaultItem | null>(null)
const blocks = ref<PageBlock[]>([])
const newTag = ref('')
const historyOpen = ref(false)
const slashMenuBlockId = ref<string | null>(null)

watch(
  () => vault.selectedItem,
  (item, prev) => {
    if (!item) {
      draft.value = null
      blocks.value = []
      historyOpen.value = false
      return
    }
    // Only reload draft when switching to a different page (never clobber active typing!)
    if (!prev || item.id !== prev.id || !draft.value) {
      draft.value = cloneDoc(item)
      blocks.value = ensureItemBlocks(draft.value)
      draft.value.blocks = blocks.value
      historyOpen.value = false
      slashMenuBlockId.value = null
    }
  },
  { immediate: true },
)

const isConflict = computed(() => Boolean(draft.value?.tags.includes('sync-conflict')))

const isBlankPage = computed(
  () =>
    blocks.value.length === 0 ||
    (blocks.value.length === 1 &&
      blocks.value[0]?.kind === 'text' &&
      !blocks.value[0].text.trim()),
)

const iconOptions = [
  { id: 'file', icon: FileText, label: 'Note' },
  { id: 'key', icon: KeyRound, label: 'Login' },
  { id: 'terminal', icon: Terminal, label: 'API' },
  { id: 'card', icon: CreditCard, label: 'License' },
  { id: 'check', icon: CheckSquare, label: 'Checklist' },
]

const currentIcon = computed(
  () => iconOptions.find((o) => o.id === (draft.value?.icon ?? 'file'))?.icon ?? FileText,
)

const blockPalette: Array<{ kind: BlockKind; label: string; desc: string; icon: typeof Type }> = [
  { kind: 'text', label: 'Text', desc: 'Plain writing paragraph', icon: Type },
  { kind: 'heading', label: 'Heading', desc: 'Section divider title', icon: Heading2 },
  { kind: 'secret', label: 'Secret / Password', desc: 'Masked copy-first field', icon: KeyRound },
  { kind: 'kv_table', label: 'Key-Value Table', desc: 'Structured secrets & .env', icon: Table2 },
  { kind: 'checklist', label: 'Checklist', desc: 'Interactive to-do list', icon: CheckSquare },
  { kind: 'code', label: 'Code / Certificate', desc: 'PEM keys, SSH & snippets', icon: Code2 },
  { kind: 'divider', label: 'Divider', desc: 'Subtle horizontal rule', icon: Minus },
]

function scheduleSave(recordHistory = true): void {
  if (!draft.value) return
  draft.value.blocks = cloneDoc(blocks.value)
  vault.scheduleAutoSave(draft.value, recordHistory)
}

function addBlock(kind: BlockKind, afterIndex?: number): void {
  const b = createBlock(kind)
  if (typeof afterIndex === 'number') {
    blocks.value.splice(afterIndex + 1, 0, b)
  } else {
    blocks.value.push(b)
  }
  slashMenuBlockId.value = null
  scheduleSave(true)
}

function replaceBlockKind(index: number, kind: BlockKind): void {
  blocks.value.splice(index, 1, createBlock(kind))
  slashMenuBlockId.value = null
  scheduleSave(true)
}

function removeBlock(index: number): void {
  blocks.value.splice(index, 1)
  scheduleSave(true)
}

function moveBlock(index: number, delta: -1 | 1): void {
  const target = index + delta
  if (target < 0 || target >= blocks.value.length) return
  const item = blocks.value.splice(index, 1)[0]!
  blocks.value.splice(target, 0, item)
  scheduleSave(false)
}

function applyStarter(starter: PageStarter): void {
  if (!draft.value) return
  const preset = buildStarterBlocks(starter)
  draft.value.icon = preset.icon
  if (!draft.value.title || draft.value.title === 'Untitled Page') {
    draft.value.title = preset.defaultTitle
  }
  blocks.value = preset.blocks
  scheduleSave(true)
}

function onTextInput(block: PageBlock): void {
  if (block.text === '/') {
    slashMenuBlockId.value = block.id
  } else if (slashMenuBlockId.value === block.id) {
    slashMenuBlockId.value = null
  }
  scheduleSave(true)
}

function addChecklistItem(block: PageBlock): void {
  block.checklist_items.push({ id: generateUuidV4(), text: '', checked: false })
  scheduleSave(false)
}

function removeChecklistItem(block: PageBlock, itemId: string): void {
  block.checklist_items = block.checklist_items.filter((c) => c.id !== itemId)
  scheduleSave(false)
}

function addTag(): void {
  if (!draft.value) return
  const t = newTag.value.trim().toLowerCase()
  if (!t || draft.value.tags.includes(t)) {
    newTag.value = ''
    return
  }
  draft.value.tags.push(t)
  newTag.value = ''
  scheduleSave(false)
}

function removeTag(tag: string): void {
  if (!draft.value) return
  draft.value.tags = draft.value.tags.filter((t) => t !== tag)
  scheduleSave(false)
}

async function copyCode(text: string): Promise<void> {
  await vault.copySecret(text)
  ui.startClipboardCountdown(vault.clipboardClearSeconds)
  ui.toast('Copied code block', 'success')
}

function restoreRevision(entry: ItemHistoryEntry): void {
  if (!draft.value) return
  draft.value.title = entry.title
  draft.value.icon = entry.icon ?? draft.value.icon
  draft.value.summary = entry.summary
  draft.value.kv_fields = cloneDoc(entry.kv_fields)
  draft.value.note_content = entry.note_content
  blocks.value = entry.blocks && entry.blocks.length > 0 ? cloneDoc(entry.blocks) : ensureItemBlocks(draft.value)
  scheduleSave(true)
  historyOpen.value = false
  ui.toast('Restored earlier version', 'success')
}

async function handleResolveConflict(): Promise<void> {
  if (!draft.value) return
  await vault.resolveConflictKeep(draft.value.id)
  ui.toast('Conflict copy kept as normal page', 'success')
}

const statusLabel = computed(() => {
  if (vault.saveStatus === 'saving') return 'Saving...'
  if (vault.saveStatus === 'error') return 'Save error'
  if (vault.backupStatus === 'backing_up') return 'Backing up...'
  if (vault.backupStatus === 'backed_up') return 'Backed up'
  if (vault.backupStatus === 'offline') return 'Saved on this PC'
  return 'Saved'
})

function cycleIcon(): void {
  if (!draft.value) return
  const idx = iconOptions.findIndex((o) => o.id === (draft.value?.icon ?? 'file'))
  draft.value.icon = iconOptions[(idx + 1) % iconOptions.length]!.id
  scheduleSave(false)
}
</script>

<template>
  <!-- Calm Empty Workspace Prompt -->
  <div v-if="!draft" class="flex h-full flex-col items-center justify-center bg-bg-base p-10 text-center">
    <div class="max-w-md space-y-5">
      <div class="mx-auto flex h-12 w-12 items-center justify-center rounded-2xl bg-accent-soft text-accent">
        <Plus class="h-6 w-6" />
      </div>
      <div>
        <h2 class="text-lg font-semibold text-text-primary">Start a new private page</h2>
        <p class="mt-1 text-sm text-text-secondary">
          Mix notes, passwords, checklists, and API keys on one clean page. Everything saves and encrypts automatically.
        </p>
      </div>
      <div class="flex flex-wrap justify-center gap-2">
        <button
          v-for="s in ([
            { id: 'login', label: 'Login & Password' },
            { id: 'api_keys', label: 'API Keys / .env' },
            { id: 'license', label: 'License / Card' },
            { id: 'checklist', label: 'Checklist' },
            { id: 'blank', label: 'Blank Note' },
          ] as const)"
          :key="s.id"
          type="button"
          class="rounded-xl border border-border-strong bg-bg-panel px-3.5 py-2 text-xs font-medium text-text-primary transition hover:border-accent hover:bg-bg-elevated cursor-pointer"
          @click="vault.createPage(s.id)"
        >
          {{ s.label }}
        </button>
      </div>
    </div>
  </div>

  <!-- Notion-Style Centered Page Canvas -->
  <div v-else class="flex h-full flex-col overflow-hidden bg-bg-base">
    <!-- Conflict Banner -->
    <div
      v-if="isConflict"
      class="flex items-center justify-between gap-3 border-b border-warning/30 bg-warning-soft px-6 py-2 text-xs text-text-primary"
    >
      <div class="flex items-center gap-2">
        <AlertTriangle class="h-4 w-4 text-warning" />
        <span>This page was edited on another device at the same time. Both versions were kept safely.</span>
      </div>
      <button
        type="button"
        class="inline-flex items-center gap-1 rounded-lg bg-warning px-2.5 py-1 text-xs font-semibold text-slate-950 cursor-pointer"
        @click="handleResolveConflict"
      >
        <Check class="h-3.5 w-3.5" />
        Keep page
      </button>
    </div>

    <!-- Trash Banner -->
    <div
      v-if="draft.deleted_at"
      class="flex items-center justify-between border-b border-danger/30 bg-danger-soft px-6 py-2 text-xs text-text-primary"
    >
      <span>This page is in Trash.</span>
      <button
        type="button"
        class="inline-flex items-center gap-1 rounded-lg bg-bg-panel px-2.5 py-1 font-medium cursor-pointer"
        @click="vault.restoreItem(draft.id)"
      >
        <RotateCcw class="h-3.5 w-3.5" />
        Restore
      </button>
    </div>

    <!-- Quiet Top Utility Strip -->
    <header class="flex items-center justify-between gap-3 border-b border-border-subtle bg-bg-base/90 px-6 py-2.5 text-xs">
      <div class="flex items-center gap-2 min-w-0">
        <select
          v-model="draft.folder_id"
          class="max-w-[180px] truncate rounded-lg border border-transparent bg-transparent px-2 py-1 text-xs text-text-secondary hover:border-border-subtle hover:bg-bg-panel focus:border-accent focus:outline-none"
          @change="scheduleSave(false)"
        >
          <option :value="null">No folder</option>
          <option v-for="f in vault.activeFolders" :key="f.id" :value="f.id">{{ f.name }}</option>
        </select>

        <span
          class="inline-flex items-center gap-1.5 rounded-full px-2.5 py-0.5 text-[11px] font-medium"
          :class="{
            'text-text-muted': vault.saveStatus === 'saved' && vault.backupStatus !== 'backed_up',
            'text-accent bg-accent-soft': vault.backupStatus === 'backed_up' && vault.saveStatus === 'saved',
            'text-warning bg-warning-soft': vault.saveStatus === 'saving' || vault.backupStatus === 'backing_up',
            'text-danger bg-danger-soft': vault.saveStatus === 'error',
          }"
        >
          <Cloud v-if="vault.backupStatus === 'backed_up' || vault.backupStatus === 'backing_up'" class="h-3 w-3" />
          {{ statusLabel }}
        </span>
      </div>

      <div class="flex items-center gap-1">
        <button
          type="button"
          :title="ui.focusMode ? 'Show page list' : 'Focus mode'"
          class="rounded-lg p-1.5 text-text-muted hover:bg-bg-hover hover:text-text-primary cursor-pointer"
          @click="ui.focusMode = !ui.focusMode"
        >
          <Minimize2 v-if="ui.focusMode" class="h-4 w-4" />
          <Maximize2 v-else class="h-4 w-4" />
        </button>

        <button
          type="button"
          title="Pin page"
          class="rounded-lg p-1.5 text-text-muted hover:bg-bg-hover hover:text-warning cursor-pointer"
          @click="draft.favorite = !draft.favorite; scheduleSave(false)"
        >
          <Star class="h-4 w-4" :class="draft.favorite ? 'fill-warning text-warning' : ''" />
        </button>

        <button
          type="button"
          title="Version history"
          class="inline-flex items-center gap-1 rounded-lg px-2 py-1.5 text-xs text-text-muted hover:bg-bg-hover hover:text-text-primary cursor-pointer"
          @click="historyOpen = !historyOpen"
        >
          <History class="h-4 w-4" />
          <span v-if="draft.history.length">{{ draft.history.length }}</span>
        </button>

        <button
          v-if="!draft.deleted_at"
          type="button"
          title="Move to Trash"
          class="rounded-lg p-1.5 text-text-muted hover:bg-danger-soft hover:text-danger cursor-pointer"
          @click="vault.softDeleteItem(draft.id)"
        >
          <Trash2 class="h-4 w-4" />
        </button>
      </div>
    </header>

    <!-- Main Scrollable Canvas + Optional History Drawer -->
    <div class="flex flex-1 overflow-hidden">
      <div class="flex-1 overflow-y-auto">
        <div class="mx-auto max-w-3xl px-8 py-10 pb-24">
          <!-- Page Icon + Large Borderless Title -->
          <div class="flex items-start gap-3">
            <button
              type="button"
              title="Change page icon"
              class="mt-1.5 flex h-10 w-10 shrink-0 items-center justify-center rounded-xl bg-bg-panel border border-border-subtle text-text-secondary transition hover:border-border-strong hover:text-accent cursor-pointer"
              @click="cycleIcon"
            >
              <component :is="currentIcon" class="h-5 w-5" />
            </button>
            <input
              v-model="draft.title"
              type="text"
              placeholder="Untitled Page"
              class="w-full bg-transparent text-3xl font-bold tracking-tight text-text-primary placeholder:text-text-muted/60 focus:outline-none"
              @input="scheduleSave(true)"
            />
          </div>

          <!-- Tag Chips Row -->
          <div class="mt-3 flex flex-wrap items-center gap-1.5 pl-[52px]">
            <span
              v-for="tag in draft.tags"
              :key="tag"
              class="inline-flex items-center gap-1 rounded-full border border-border-subtle bg-bg-panel px-2.5 py-0.5 text-[11px] text-text-secondary"
            >
              <Tag class="h-2.5 w-2.5" />
              {{ tag }}
              <button
                type="button"
                class="text-text-muted hover:text-danger cursor-pointer"
                @click="removeTag(tag)"
              >
                &times;
              </button>
            </span>
            <input
              v-model="newTag"
              type="text"
              placeholder="+ Add tag"
              class="w-24 rounded-full bg-transparent px-2 py-0.5 text-[11px] text-text-secondary placeholder:text-text-muted focus:bg-bg-panel focus:outline-none"
              @keydown.enter.prevent="addTag"
            />
          </div>

          <!-- Starter Template Pills (shown cleanly on blank pages) -->
          <div v-if="isBlankPage" class="mt-8 rounded-2xl border border-dashed border-border-strong bg-bg-panel/60 p-5">
            <p class="mb-3 text-xs font-medium text-text-muted">Quick start this page with a template</p>
            <div class="flex flex-wrap gap-2">
              <button
                v-for="s in ([
                  { id: 'login', label: 'Login & Password' },
                  { id: 'api_keys', label: 'API Keys / .env' },
                  { id: 'license', label: 'License / Card' },
                  { id: 'checklist', label: 'Checklist' },
                ] as const)"
                :key="s.id"
                type="button"
                class="rounded-xl border border-border-subtle bg-bg-elevated px-3 py-1.5 text-xs font-medium text-text-primary transition hover:border-accent hover:bg-accent-soft cursor-pointer"
                @click="applyStarter(s.id)"
              >
                {{ s.label }}
              </button>
            </div>
          </div>

          <!-- Freeform Inline Blocks -->
          <div class="mt-8 space-y-3">
            <div
              v-for="(block, index) in blocks"
              :key="block.id"
              class="group relative pl-1"
            >
              <!-- Subtle Hover Block Controls -->
              <div class="absolute -left-14 top-1 hidden items-center gap-0.5 group-hover:flex">
                <button
                  type="button"
                  title="Move up"
                  class="rounded p-1 text-text-muted hover:bg-bg-hover hover:text-text-primary cursor-pointer"
                  @click="moveBlock(index, -1)"
                >
                  <ArrowUp class="h-3 w-3" />
                </button>
                <button
                  type="button"
                  title="Move down"
                  class="rounded p-1 text-text-muted hover:bg-bg-hover hover:text-text-primary cursor-pointer"
                  @click="moveBlock(index, 1)"
                >
                  <ArrowDown class="h-3 w-3" />
                </button>
                <button
                  type="button"
                  title="Remove block"
                  class="rounded p-1 text-text-muted hover:bg-danger-soft hover:text-danger cursor-pointer"
                  @click="removeBlock(index)"
                >
                  <Trash2 class="h-3 w-3" />
                </button>
              </div>

              <!-- TEXT BLOCK -->
              <div v-if="block.kind === 'text'" class="relative">
                <textarea
                  v-model="block.text"
                  rows="1"
                  placeholder="Write anything, or type '/' to insert a secret, table, or checklist..."
                  class="page-block-input w-full resize-none bg-transparent text-[15px] leading-relaxed text-text-primary placeholder:text-text-muted/60 focus:outline-none"
                  @input="onTextInput(block)"
                />
                <!-- Inline Slash Command Menu -->
                <div
                  v-if="slashMenuBlockId === block.id"
                  class="absolute left-0 top-full z-20 mt-1 w-72 rounded-xl border border-border-strong bg-bg-panel p-1.5 shadow-2xl"
                >
                  <button
                    v-for="opt in blockPalette"
                    :key="opt.kind"
                    type="button"
                    class="flex w-full items-center gap-2.5 rounded-lg px-2.5 py-2 text-left transition hover:bg-bg-hover cursor-pointer"
                    @click="replaceBlockKind(index, opt.kind)"
                  >
                    <component :is="opt.icon" class="h-4 w-4 text-accent" />
                    <div>
                      <div class="text-xs font-medium text-text-primary">{{ opt.label }}</div>
                      <div class="text-[10px] text-text-muted">{{ opt.desc }}</div>
                    </div>
                  </button>
                </div>
              </div>

              <!-- HEADING BLOCK -->
              <input
                v-else-if="block.kind === 'heading'"
                v-model="block.text"
                type="text"
                placeholder="Section heading"
                class="w-full bg-transparent pt-3 text-xl font-semibold tracking-tight text-text-primary placeholder:text-text-muted/60 focus:outline-none"
                @input="scheduleSave(true)"
              />

              <!-- CHECKLIST BLOCK -->
              <div v-else-if="block.kind === 'checklist'" class="space-y-1.5 py-1">
                <div
                  v-for="ci in block.checklist_items"
                  :key="ci.id"
                  class="flex items-center gap-2.5"
                >
                  <input
                    v-model="ci.checked"
                    type="checkbox"
                    class="h-4 w-4 rounded accent-accent cursor-pointer"
                    @change="scheduleSave(false)"
                  />
                  <input
                    v-model="ci.text"
                    type="text"
                    placeholder="To-do item..."
                    class="flex-1 bg-transparent text-sm focus:outline-none"
                    :class="ci.checked ? 'text-text-muted line-through' : 'text-text-primary'"
                    @input="scheduleSave(false)"
                    @keydown.enter.prevent="addChecklistItem(block)"
                  />
                  <button
                    type="button"
                    class="rounded p-0.5 text-text-muted opacity-0 hover:text-danger group-hover:opacity-100 cursor-pointer"
                    @click="removeChecklistItem(block, ci.id)"
                  >
                    &times;
                  </button>
                </div>
                <button
                  type="button"
                  class="pl-6 text-xs text-text-muted hover:text-text-primary cursor-pointer"
                  @click="addChecklistItem(block)"
                >
                  + Add item
                </button>
              </div>

              <!-- SECRET / PASSWORD BLOCK -->
              <SecretBlock
                v-else-if="block.kind === 'secret'"
                :block="block"
                @change="scheduleSave(true)"
              />

              <!-- KEY-VALUE / .ENV TABLE BLOCK -->
              <KvTableBlock
                v-else-if="block.kind === 'kv_table'"
                :block="block"
                @change="scheduleSave(true)"
              />

              <!-- CODE / CERTIFICATE BLOCK -->
              <div v-else-if="block.kind === 'code'" class="overflow-hidden rounded-xl border border-border-subtle bg-bg-elevated">
                <div class="flex items-center justify-between border-b border-border-subtle px-3 py-1.5 text-[11px]">
                  <select
                    v-model="block.language"
                    class="bg-transparent text-text-secondary focus:outline-none"
                    @change="scheduleSave(false)"
                  >
                    <option value="plain">Plain / PEM / SSH Key</option>
                    <option value="json">JSON</option>
                    <option value="yaml">YAML</option>
                    <option value="bash">Shell / Bash</option>
                  </select>
                  <button
                    type="button"
                    class="inline-flex items-center gap-1 rounded px-2 py-0.5 text-text-secondary hover:bg-bg-panel hover:text-text-primary cursor-pointer"
                    @click="copyCode(block.text)"
                  >
                    <Copy class="h-3 w-3" />
                    Copy
                  </button>
                </div>
                <textarea
                  v-model="block.text"
                  rows="5"
                  placeholder="Paste certificates, SSH keys, recovery codes, or snippets..."
                  class="w-full resize-y bg-transparent p-3.5 font-mono text-xs leading-relaxed text-text-primary placeholder:text-text-muted focus:outline-none"
                  @input="scheduleSave(true)"
                />
              </div>

              <!-- DIVIDER BLOCK -->
              <hr v-else-if="block.kind === 'divider'" class="my-4 border-border-subtle" />
            </div>
          </div>

          <!-- Quiet Add-Block Bar -->
          <div class="mt-8 flex flex-wrap items-center gap-1.5 border-t border-border-subtle pt-5">
            <span class="mr-1 text-[11px] font-medium text-text-muted">Add:</span>
            <button
              v-for="opt in blockPalette"
              :key="opt.kind"
              type="button"
              class="inline-flex items-center gap-1.5 rounded-lg border border-border-subtle bg-bg-panel px-2.5 py-1.5 text-xs text-text-secondary transition hover:border-border-strong hover:bg-bg-hover hover:text-text-primary cursor-pointer"
              @click="addBlock(opt.kind)"
            >
              <component :is="opt.icon" class="h-3.5 w-3.5" />
              {{ opt.label }}
            </button>
          </div>
        </div>
      </div>

      <!-- Optional Revision History Drawer -->
      <aside
        v-if="historyOpen"
        class="w-64 shrink-0 overflow-y-auto border-l border-border-subtle bg-bg-panel p-4"
      >
        <h3 class="mb-3 text-xs font-semibold uppercase tracking-wider text-text-muted">
          Earlier Versions
        </h3>
        <p v-if="draft.history.length === 0" class="text-xs text-text-muted">
          Previous versions appear here automatically as you edit.
        </p>
        <div v-else class="space-y-2">
          <div
            v-for="(entry, idx) in draft.history"
            :key="idx"
            class="rounded-xl border border-border-subtle bg-bg-elevated p-3 text-xs"
          >
            <div class="font-medium text-text-primary">{{ entry.title || 'Untitled' }}</div>
            <div class="mt-0.5 text-[10px] text-text-muted">
              {{ entry.updated_at.slice(0, 19).replace('T', ' ') }} UTC
            </div>
            <button
              type="button"
              class="mt-2 inline-flex w-full items-center justify-center gap-1 rounded-lg bg-bg-panel px-2 py-1 text-[11px] font-medium text-accent hover:bg-bg-hover cursor-pointer"
              @click="restoreRevision(entry)"
            >
              <RotateCcw class="h-3 w-3" />
              Restore this version
            </button>
          </div>
        </div>
      </aside>
    </div>
  </div>
</template>
