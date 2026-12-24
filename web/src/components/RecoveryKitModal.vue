<script setup lang="ts">
import { computed, ref } from 'vue'
import { Check, Copy, Download, KeyRound, Printer, ShieldAlert } from 'lucide-vue-next'
import {
  DialogContent,
  DialogDescription,
  DialogOverlay,
  DialogPortal,
  DialogRoot,
  DialogTitle,
} from 'reka-ui'
import { useVaultStore } from '@/stores/vaultStore'
import { renderQrSvg } from '@/utils/qrSvg'

const props = defineProps<{
  open: boolean
  recoveryKey: string
}>()

const emit = defineEmits<{
  (e: 'confirmed'): void
}>()

const vault = useVaultStore()
const acknowledged = ref(false)
const copied = ref(false)
const formattedDate = computed(() => new Date().toISOString().slice(0, 10))
const accountEmail = computed(() => vault.auth.user?.email || 'Local offline vault')

const qrSvg = computed(() => {
  if (!props.recoveryKey) return ''
  try {
    return renderQrSvg(props.recoveryKey, 132, 3)
  } catch {
    return ''
  }
})

async function copyKey(): Promise<void> {
  await navigator.clipboard.writeText(props.recoveryKey)
  copied.value = true
  globalThis.setTimeout(() => {
    copied.value = false
  }, 2000)
}

function escapeHtml(s: string): string {
  return s
    .replaceAll('&', '&amp;')
    .replaceAll('<', '&lt;')
    .replaceAll('>', '&gt;')
    .replaceAll('"', '&quot;')
    .replaceAll("'", '&#39;')
}

function downloadKit(): void {
  const qr = qrSvg.value
  const safeEmail = escapeHtml(accountEmail.value)
  const safeKey = escapeHtml(props.recoveryKey)
  const html = `<!doctype html>
<html><head><meta charset="utf-8"><title>Henyali Emergency Recovery Card</title>
<style>body{font-family:system-ui,sans-serif;max-width:680px;margin:40px auto;padding:32px;color:#18181b;border:1px solid #d4cec3;border-radius:16px;background:#faf9f7}
.grid{display:flex;gap:20px;align-items:center;margin:20px 0;padding:18px;background:#fff;border:1px dashed #71717a;border-radius:12px}
.key{font-family:ui-monospace,monospace;font-size:15px;letter-spacing:1px;word-break:break-all;line-height:1.6}
.steps{font-size:13px;line-height:1.6;margin:16px 0;padding-left:20px}
.warn{background:#fef3c7;border-left:4px solid #d97706;padding:12px 16px;font-size:13px;border-radius:6px}</style></head>
<body><h1>Henyali Emergency Recovery Card</h1>
<p><strong>Account:</strong> ${safeEmail} &nbsp;|&nbsp; <strong>Created:</strong> ${formattedDate.value}</p>
<p>Print this card or store it somewhere safe offline. If your computer dies or you forget your passphrase, this card gets you back into your encrypted Google Drive vault.</p>
<div class="grid">
  ${qr ? `<div>${qr}</div>` : ''}
  <div class="key">${safeKey}</div>
</div>
<h3>How to recover if your computer dies</h3>
<ol class="steps">
  <li>On a new PC, install Henyali Desktop (or open your Henyali Web Vault in any browser).</li>
  <li>Click <strong>Continue with Google</strong> using <strong>${safeEmail}</strong>.</li>
  <li>Henyali downloads your encrypted backup (<code>vault.v1.enc</code>) from your Google Drive.</li>
  <li>Choose <strong>Unlock with Recovery Card</strong> and enter or scan the key above.</li>
</ol>
<div class="warn"><strong>Keep it private:</strong> Anyone with this card can unlock your encrypted backup. Henyali and Google never receive this key and cannot reset your passphrase.</div>
</body></html>`
  const blob = new Blob([html], { type: 'text/html;charset=utf-8' })
  const url = URL.createObjectURL(blob)
  const a = document.createElement('a')
  a.href = url
  a.download = `henyali-recovery-card-${formattedDate.value}.html`
  a.click()
  URL.revokeObjectURL(url)
}

function printKit(): void {
  window.print()
}

async function confirmSaved(): Promise<void> {
  // Sends confirmation timestamp only — NEVER transmits the Recovery Key!
  void vault.confirmRecoveryKit().catch(() => {})
  emit('confirmed')
}
</script>

<template>
  <DialogRoot :open="open">
    <DialogPortal>
      <DialogOverlay class="fixed inset-0 z-50 bg-black/60 backdrop-blur-xs" />
      <DialogContent
        class="fixed left-1/2 top-1/2 z-50 w-[92vw] max-w-lg -translate-x-1/2 -translate-y-1/2 rounded-2xl border border-border-strong bg-bg-panel p-6 shadow-2xl"
        @escape-key-down.prevent
        @pointer-down-outside.prevent
      >
        <div class="mb-4 flex items-start gap-3">
          <div class="flex h-10 w-10 shrink-0 items-center justify-center rounded-xl bg-warning-soft text-warning">
            <KeyRound class="h-5 w-5" />
          </div>
          <div>
            <DialogTitle class="text-lg font-semibold text-text-primary">
              Save Your Emergency Recovery Card
            </DialogTitle>
            <DialogDescription class="mt-1 text-sm text-text-secondary">
              Account: <strong class="text-text-primary">{{ accountEmail }}</strong>. If your PC dies or you forget your passphrase, this card is your lifeline.
            </DialogDescription>
          </div>
        </div>

        <div class="flex flex-col items-center gap-4 rounded-xl border border-border-strong bg-bg-elevated p-4 sm:flex-row">
          <div v-if="qrSvg" class="shrink-0 overflow-hidden rounded-lg bg-white p-1" v-html="qrSvg" />
          <div class="min-w-0 flex-1 font-mono text-xs leading-relaxed tracking-wider text-text-primary select-all break-all">
            {{ recoveryKey }}
          </div>
        </div>

        <div class="mt-4 flex flex-wrap gap-2">
          <button
            type="button"
            class="inline-flex items-center gap-1.5 rounded-lg border border-border-strong bg-bg-elevated px-3 py-1.5 text-xs font-medium text-text-primary transition hover:bg-bg-hover cursor-pointer"
            @click="copyKey"
          >
            <Check v-if="copied" class="h-3.5 w-3.5 text-accent" />
            <Copy v-else class="h-3.5 w-3.5" />
            {{ copied ? 'Copied' : 'Copy Key' }}
          </button>
          <button
            type="button"
            class="inline-flex items-center gap-1.5 rounded-lg border border-border-strong bg-bg-elevated px-3 py-1.5 text-xs font-medium text-text-primary transition hover:bg-bg-hover cursor-pointer"
            @click="downloadKit"
          >
            <Download class="h-3.5 w-3.5" />
            Save Printable Card
          </button>
          <button
            type="button"
            class="inline-flex items-center gap-1.5 rounded-lg border border-border-strong bg-bg-elevated px-3 py-1.5 text-xs font-medium text-text-primary transition hover:bg-bg-hover cursor-pointer"
            @click="printKit"
          >
            <Printer class="h-3.5 w-3.5" />
            Print
          </button>
        </div>

        <ol class="mt-3 list-decimal space-y-1 pl-5 text-[11px] text-text-secondary">
          <li>On a new PC or browser, click <strong>Continue with Google</strong>.</li>
          <li>Choose <strong>Unlock with Recovery Card</strong> and scan or paste this key.</li>
        </ol>

        <div class="mt-3 flex items-start gap-2 rounded-xl bg-warning-soft/80 p-3 text-xs text-text-primary">
          <ShieldAlert class="mt-0.5 h-4 w-4 shrink-0 text-warning" />
          <span>Zero-knowledge guarantee: this key stays strictly on this card and never touches Henyali or Google servers.</span>
        </div>

        <label class="mt-4 flex cursor-pointer items-center gap-2.5 text-sm text-text-secondary">
          <input v-model="acknowledged" type="checkbox" class="h-4 w-4 rounded accent-accent" />
          <span>I've saved this recovery card somewhere safe.</span>
        </label>

        <div class="mt-5 flex justify-end">
          <button
            type="button"
            :disabled="!acknowledged"
            class="rounded-xl bg-accent-fill px-5 py-2 text-sm font-semibold text-white transition hover:bg-accent-fill-hover disabled:cursor-not-allowed disabled:opacity-40 cursor-pointer"
            @click="confirmSaved"
          >
            Open My Workspace
          </button>
        </div>
      </DialogContent>
    </DialogPortal>
  </DialogRoot>
</template>
