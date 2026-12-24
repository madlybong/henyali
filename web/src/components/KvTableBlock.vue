<script setup lang="ts">
import { ref } from 'vue'
import { Copy, Download, Eye, EyeOff, Plus, Trash2, Upload } from 'lucide-vue-next'
import { generateUuidV4 } from '@/crypto/primitives'
import { exportDotenv, parseDotenv, type PageBlock } from '@/model/vaultDocument'
import { useVaultStore } from '@/stores/vaultStore'
import { useUiStore } from '@/stores/uiStore'

const props = defineProps<{
  block: PageBlock
}>()

const emit = defineEmits<{
  (e: 'change'): void
}>()

const vault = useVaultStore()
const ui = useUiStore()
const revealed = ref<Record<string, boolean>>({})
const envOpen = ref(false)
const envText = ref('')

function addRow(): void {
  props.block.kv_rows.push({
    id: generateUuidV4(),
    key: '',
    value: '',
    sensitive: true,
    note: '',
  })
  emit('change')
}

function removeRow(id: string): void {
  props.block.kv_rows = props.block.kv_rows.filter((r) => r.id !== id)
  emit('change')
}

async function copyRow(val: string, label: string): Promise<void> {
  await vault.copySecret(val)
  ui.startClipboardCountdown(vault.clipboardClearSeconds)
  ui.toast(`Copied ${label || 'value'}`, 'success')
}

async function copyAllEnv(): Promise<void> {
  await vault.copySecret(exportDotenv(props.block.kv_rows))
  ui.startClipboardCountdown(vault.clipboardClearSeconds)
  ui.toast('Copied all keys as .env', 'success')
}

function exportJson(): void {
  const obj: Record<string, string> = {}
  for (const row of props.block.kv_rows) {
    if (row.key) obj[row.key] = row.value
  }
  const blob = new Blob([JSON.stringify(obj, null, 2)], { type: 'application/json;charset=utf-8' })
  const url = URL.createObjectURL(blob)
  const a = document.createElement('a')
  a.href = url
  a.download = `${(props.block.label || 'keys').toLowerCase().replace(/[^a-z0-9]+/g, '-')}.json`
  a.click()
  URL.revokeObjectURL(url)
  ui.toast('Exported JSON file', 'success')
}

function openEnvModal(): void {
  envText.value = exportDotenv(props.block.kv_rows)
  envOpen.value = true
}

function importEnv(): void {
  const parsed = parseDotenv(envText.value)
  if (parsed.length > 0) {
    props.block.kv_rows.push(...parsed)
    emit('change')
    ui.toast(`Added ${parsed.length} entries`, 'success')
  }
  envOpen.value = false
}
</script>

<template>
  <div class="overflow-hidden rounded-xl border border-border-subtle bg-bg-panel">
    <div class="flex flex-wrap items-center justify-between gap-2 border-b border-border-subtle bg-bg-elevated/60 px-4 py-2.5">
      <input
        v-model="block.label"
        type="text"
        placeholder="Key-Value Table Title"
        class="min-w-0 flex-1 bg-transparent text-xs font-semibold text-text-primary placeholder:text-text-muted focus:outline-none"
        @input="emit('change')"
      />
      <div class="flex items-center gap-1.5">
        <button
          type="button"
          class="inline-flex items-center gap-1 rounded-md border border-border-subtle bg-bg-panel px-2 py-1 text-[11px] text-text-secondary hover:bg-bg-hover hover:text-text-primary cursor-pointer"
          @click="copyAllEnv"
        >
          <Copy class="h-3 w-3" />
          .env
        </button>
        <button
          type="button"
          class="inline-flex items-center gap-1 rounded-md border border-border-subtle bg-bg-panel px-2 py-1 text-[11px] text-text-secondary hover:bg-bg-hover hover:text-text-primary cursor-pointer"
          @click="openEnvModal"
        >
          <Upload class="h-3 w-3" />
          Paste .env
        </button>
        <button
          type="button"
          class="inline-flex items-center gap-1 rounded-md border border-border-subtle bg-bg-panel px-2 py-1 text-[11px] text-text-secondary hover:bg-bg-hover hover:text-text-primary cursor-pointer"
          @click="exportJson"
        >
          <Download class="h-3 w-3" />
          JSON
        </button>
        <button
          type="button"
          class="inline-flex items-center gap-1 rounded-md bg-accent-soft px-2 py-1 text-[11px] font-medium text-accent hover:opacity-90 cursor-pointer"
          @click="addRow"
        >
          <Plus class="h-3 w-3" />
          Add row
        </button>
      </div>
    </div>

    <div class="divide-y divide-border-subtle">
      <div
        v-for="row in block.kv_rows"
        :key="row.id"
        class="grid grid-cols-[1fr_1.5fr_auto] items-center gap-2 px-4 py-2"
      >
        <input
          v-model="row.key"
          type="text"
          placeholder="KEY_NAME"
          class="rounded-md bg-transparent px-1.5 py-1 font-mono text-xs text-text-primary placeholder:text-text-muted focus:bg-bg-elevated focus:outline-none"
          @input="emit('change')"
        />
        <div class="relative flex items-center">
          <input
            v-model="row.value"
            :type="row.sensitive && !revealed[row.id] ? 'password' : 'text'"
            placeholder="value"
            class="w-full rounded-md bg-transparent px-1.5 py-1 pr-7 font-mono text-xs text-text-primary placeholder:text-text-muted focus:bg-bg-elevated focus:outline-none"
            @input="emit('change')"
          />
          <button
            type="button"
            class="absolute right-1.5 text-text-muted hover:text-text-primary cursor-pointer"
            @click="revealed[row.id] = !revealed[row.id]"
          >
            <EyeOff v-if="revealed[row.id]" class="h-3.5 w-3.5" />
            <Eye v-else class="h-3.5 w-3.5" />
          </button>
        </div>
        <div class="flex items-center gap-1">
          <button
            type="button"
            title="Copy value"
            class="rounded p-1 text-text-muted hover:bg-accent-soft hover:text-accent cursor-pointer"
            @click="copyRow(row.value, row.key)"
          >
            <Copy class="h-3.5 w-3.5" />
          </button>
          <button
            type="button"
            title="Remove row"
            class="rounded p-1 text-text-muted hover:bg-danger-soft hover:text-danger cursor-pointer"
            @click="removeRow(row.id)"
          >
            <Trash2 class="h-3.5 w-3.5" />
          </button>
        </div>
      </div>
    </div>

    <div v-if="envOpen" class="border-t border-border-subtle bg-bg-elevated p-3.5">
      <textarea
        v-model="envText"
        rows="5"
        placeholder="KEY=VALUE"
        class="w-full rounded-lg border border-border-strong bg-bg-panel p-2.5 font-mono text-xs text-text-primary focus:border-accent focus:outline-none"
      />
      <div class="mt-2 flex justify-end gap-2">
        <button
          type="button"
          class="rounded-md px-2.5 py-1 text-xs text-text-muted hover:text-text-primary cursor-pointer"
          @click="envOpen = false"
        >
          Cancel
        </button>
        <button
          type="button"
          class="rounded-md bg-accent-fill px-3 py-1 text-xs font-semibold text-white hover:bg-accent-fill-hover cursor-pointer"
          @click="importEnv"
        >
          Append Rows
        </button>
      </div>
    </div>
  </div>
</template>
