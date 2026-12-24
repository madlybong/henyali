<script setup lang="ts">
import { ref } from 'vue'
import { ExternalLink, FileJson, ShieldCheck, Upload, X } from 'lucide-vue-next'
import { DialogClose, DialogContent, DialogDescription, DialogOverlay, DialogPortal, DialogRoot, DialogTitle } from 'reka-ui'
import { useVaultStore } from '@/stores/vaultStore'
import { useUiStore } from '@/stores/uiStore'

const vault = useVaultStore()
const ui = useUiStore()

const showManual = ref(false)
const clientId = ref('')
const clientSecret = ref('')
const dragging = ref(false)
const error = ref('')
const saving = ref(false)
const fileInput = ref<HTMLInputElement | null>(null)

const emit = defineEmits<{
  (e: 'configured'): void
}>()

async function processJsonText(rawJson: string): Promise<void> {
  error.value = ''
  saving.value = true
  try {
    await vault.configureGoogleOAuth({ raw_json: rawJson })
    ui.googleSetupOpen = false
    ui.toast('Google connection saved securely', 'success')
    emit('configured')
  } catch (e) {
    error.value = e instanceof Error ? e.message : String(e)
  } finally {
    saving.value = false
  }
}

async function handleFile(file: File | undefined): Promise<void> {
  if (!file) return
  const text = await file.text()
  await processJsonText(text)
}

function onDrop(ev: DragEvent): void {
  dragging.value = false
  const file = ev.dataTransfer?.files?.[0]
  void handleFile(file)
}

function onFileSelected(ev: Event): void {
  const input = ev.target as HTMLInputElement
  void handleFile(input.files?.[0])
  input.value = ''
}

async function saveManual(): Promise<void> {
  error.value = ''
  if (!clientId.value.trim()) {
    error.value = 'Please enter your Google OAuth Client ID.'
    return
  }
  saving.value = true
  try {
    await vault.configureGoogleOAuth({
      client_id: clientId.value.trim(),
      client_secret: clientSecret.value.trim(),
    })
    ui.googleSetupOpen = false
    clientId.value = ''
    clientSecret.value = ''
    ui.toast('Google connection saved securely', 'success')
    emit('configured')
  } catch (e) {
    error.value = e instanceof Error ? e.message : String(e)
  } finally {
    saving.value = false
  }
}
</script>

<template>
  <DialogRoot v-model:open="ui.googleSetupOpen">
    <DialogPortal>
      <DialogOverlay class="fixed inset-0 z-50 bg-black/50 backdrop-blur-xs" />
      <DialogContent
        class="fixed left-1/2 top-1/2 z-50 w-[92vw] max-w-lg -translate-x-1/2 -translate-y-1/2 rounded-2xl border border-border-strong bg-bg-panel p-6 shadow-2xl"
      >
        <div class="mb-4 flex items-start justify-between gap-3">
          <div>
            <DialogTitle class="text-lg font-semibold text-text-primary">
              Connect Google Drive Backup
            </DialogTitle>
            <DialogDescription class="mt-1 text-sm text-text-secondary">
              This build doesn't have a Google App ID attached yet. Drop your Desktop OAuth JSON file once and Henyali stores it encrypted on this PC.
            </DialogDescription>
          </div>
          <DialogClose class="rounded-lg p-1.5 text-text-muted hover:bg-bg-hover hover:text-text-primary cursor-pointer">
            <X class="h-4 w-4" />
          </DialogClose>
        </div>

        <!-- Drag & Drop JSON Zone -->
        <div
          class="flex flex-col items-center justify-center rounded-xl border-2 border-dashed px-6 py-8 text-center transition cursor-pointer"
          :class="
            dragging
              ? 'border-accent bg-accent-soft'
              : 'border-border-strong bg-bg-elevated hover:border-accent/60'
          "
          @dragover.prevent="dragging = true"
          @dragleave="dragging = false"
          @drop.prevent="onDrop"
          @click="fileInput?.click()"
        >
          <div class="mb-3 flex h-11 w-11 items-center justify-center rounded-xl bg-bg-panel text-accent shadow-xs">
            <FileJson class="h-5 w-5" />
          </div>
          <p class="text-sm font-medium text-text-primary">
            Drop your <span class="font-mono text-xs">client_secret_*.json</span> here
          </p>
          <p class="mt-1 text-xs text-text-muted">or click to browse files on your PC</p>
          <input ref="fileInput" type="file" accept=".json,application/json" class="hidden" @change="onFileSelected" />
        </div>

        <!-- Concise 3-step guide -->
        <div class="mt-4 rounded-xl border border-border-subtle bg-bg-elevated/70 p-3.5 text-xs text-text-secondary space-y-1.5">
          <div class="font-semibold text-text-primary">Need a Google Desktop JSON file?</div>
          <ol class="list-decimal pl-4 space-y-1">
            <li>Open Google Cloud Console and enable the <strong>Google Drive API</strong>.</li>
            <li>Create an <strong>OAuth client ID</strong> with type <strong>Desktop app</strong>.</li>
            <li>Download the JSON file and drop it into the box above.</li>
          </ol>
          <button
            type="button"
            class="mt-1.5 inline-flex items-center gap-1 text-xs font-medium text-accent hover:underline cursor-pointer"
            @click="vault.openExternalUrl('https://console.cloud.google.com/apis/credentials')"
          >
            Open Google Cloud Console
            <ExternalLink class="h-3 w-3" />
          </button>
        </div>

        <!-- Collapsible Manual Entry -->
        <div class="mt-4">
          <button
            type="button"
            class="text-xs font-medium text-text-muted hover:text-text-primary cursor-pointer"
            @click="showManual = !showManual"
          >
            {{ showManual ? 'Hide manual entry' : 'Or paste Client ID & Secret manually' }}
          </button>

          <form v-if="showManual" class="mt-3 space-y-2.5" @submit.prevent="saveManual">
            <input
              v-model="clientId"
              type="text"
              placeholder="Client ID (xxx.apps.googleusercontent.com)"
              class="w-full rounded-lg border border-border-strong bg-bg-elevated px-3 py-2 text-xs text-text-primary focus:border-accent focus:outline-none"
            />
            <input
              v-model="clientSecret"
              type="password"
              placeholder="Client Secret"
              class="w-full rounded-lg border border-border-strong bg-bg-elevated px-3 py-2 text-xs text-text-primary focus:border-accent focus:outline-none"
            />
            <button
              type="submit"
              :disabled="saving"
              class="inline-flex w-full items-center justify-center gap-1.5 rounded-lg bg-accent-fill px-4 py-2 text-xs font-semibold text-white hover:bg-accent-fill-hover disabled:opacity-50 cursor-pointer"
            >
              <Upload class="h-3.5 w-3.5" />
              Save &amp; Continue
            </button>
          </form>
        </div>

        <p v-if="error" class="mt-3 rounded-lg bg-danger-soft px-3 py-2 text-xs text-danger">
          {{ error }}
        </p>

        <div class="mt-4 flex items-center gap-1.5 text-[11px] text-text-muted">
          <ShieldCheck class="h-3.5 w-3.5 text-accent" />
          Protected locally with Windows DPAPI — never leaves your PC unencrypted.
        </div>
      </DialogContent>
    </DialogPortal>
  </DialogRoot>
</template>
