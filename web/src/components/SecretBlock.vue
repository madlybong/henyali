<script setup lang="ts">
import { computed, ref } from 'vue'
import {
  Check,
  Copy,
  ExternalLink,
  Eye,
  EyeOff,
  KeyRound,
  Link,
  Mail,
  Pencil,
  Shield,
  Sparkles,
  User,
} from 'lucide-vue-next'
import type { PageBlock, SecretFieldKind } from '@/model/vaultDocument'
import { useVaultStore } from '@/stores/vaultStore'
import { useUiStore } from '@/stores/uiStore'
import { generatePassphrase, generateRandomPassword, scorePassphraseStrength } from '@/utils/passwordGenerator'

const props = defineProps<{
  block: PageBlock
}>()

const emit = defineEmits<{
  (e: 'change'): void
}>()

const vault = useVaultStore()
const ui = useUiStore()

const revealed = ref(!props.block.masked)
const editing = ref(!props.block.value && !props.block.label)
const copied = ref(false)
const genOpen = ref(false)
const genLength = ref(20)

const isUrl = computed(
  () =>
    props.block.field_kind === 'url' ||
    props.block.value.startsWith('https://') ||
    props.block.value.startsWith('http://'),
)

const strength = computed(() =>
  props.block.field_kind === 'password' ? scorePassphraseStrength(props.block.value) : null,
)

const fieldIcon = computed(() => {
  switch (props.block.field_kind) {
    case 'password':
      return KeyRound
    case 'url':
      return Link
    case 'email':
      return Mail
    case 'username':
      return User
    default:
      return Shield
  }
})

async function copyValue(): Promise<void> {
  if (!props.block.value) return
  await vault.copySecret(props.block.value)
  copied.value = true
  ui.startClipboardCountdown(vault.clipboardClearSeconds)
  ui.toast(`Copied ${props.block.label || 'value'}`, 'success')
  window.setTimeout(() => {
    copied.value = false
  }, 1800)
}

function applyRandom(): void {
  props.block.value = generateRandomPassword({ length: genLength.value, symbols: true })
  props.block.field_kind = 'password'
  props.block.masked = true
  revealed.value = true
  editing.value = true
  genOpen.value = false
  emit('change')
}

function applyMemorable(): void {
  props.block.value = generatePassphrase(4, '-')
  props.block.field_kind = 'password'
  props.block.masked = true
  revealed.value = true
  editing.value = true
  genOpen.value = false
  emit('change')
}

function updateFieldKind(kind: SecretFieldKind): void {
  props.block.field_kind = kind
  props.block.masked = kind === 'password' || kind === 'secret'
  if (!props.block.masked) revealed.value = true
  emit('change')
}
</script>

<template>
  <div class="rounded-xl border border-border-subtle bg-bg-panel px-4 py-3 transition hover:border-border-strong">
    <div class="flex items-center gap-3">
      <div class="flex h-8 w-8 shrink-0 items-center justify-center rounded-lg bg-bg-elevated text-text-secondary">
        <component :is="fieldIcon" class="h-4 w-4" />
      </div>

      <!-- Label + Value (Copy-first when not editing) -->
      <div class="min-w-0 flex-1">
        <div class="flex items-center gap-2">
          <input
            v-if="editing"
            v-model="block.label"
            type="text"
            placeholder="Label (e.g., Password, Wi-Fi, API Key)"
            class="w-full bg-transparent text-xs font-medium text-text-secondary placeholder:text-text-muted focus:outline-none"
            @input="emit('change')"
          />
          <span v-else class="text-xs font-medium text-text-muted">
            {{ block.label || 'Secret' }}
          </span>

          <select
            v-if="editing"
            :value="block.field_kind"
            class="rounded border border-border-subtle bg-bg-elevated px-1.5 py-0.5 text-[10px] text-text-secondary focus:outline-none"
            @change="updateFieldKind(($event.target as HTMLSelectElement).value as SecretFieldKind)"
          >
            <option value="password">Password</option>
            <option value="secret">Secret Key</option>
            <option value="email">Email</option>
            <option value="username">Username</option>
            <option value="url">Website URL</option>
            <option value="text">Text</option>
          </select>
        </div>

        <div class="mt-0.5 flex items-center gap-2">
          <input
            v-if="editing"
            v-model="block.value"
            :type="block.masked && !revealed ? 'password' : 'text'"
            placeholder="Paste or generate value..."
            class="w-full bg-transparent font-mono text-sm text-text-primary placeholder:text-text-muted focus:outline-none"
            @input="emit('change')"
            @keydown.enter="editing = false"
          />
          <div
            v-else
            class="truncate font-mono text-sm text-text-primary cursor-pointer"
            :class="block.masked && !revealed ? 'tracking-widest text-text-secondary' : ''"
            @click="copyValue"
          >
            {{
              !block.value
                ? 'Empty — click edit to add'
                : block.masked && !revealed
                  ? '••••••••••••••'
                  : block.value
            }}
          </div>
        </div>
      </div>

      <!-- Quiet Action Buttons -->
      <div class="flex shrink-0 items-center gap-1">
        <button
          v-if="isUrl && block.value"
          type="button"
          title="Open in browser"
          class="rounded-lg p-1.5 text-text-muted transition hover:bg-bg-hover hover:text-text-primary cursor-pointer"
          @click="vault.openExternalUrl(block.value)"
        >
          <ExternalLink class="h-3.5 w-3.5" />
        </button>

        <button
          v-if="block.masked"
          type="button"
          :title="revealed ? 'Hide value' : 'Reveal value'"
          class="rounded-lg p-1.5 text-text-muted transition hover:bg-bg-hover hover:text-text-primary cursor-pointer"
          @click="revealed = !revealed"
        >
          <EyeOff v-if="revealed" class="h-3.5 w-3.5" />
          <Eye v-else class="h-3.5 w-3.5" />
        </button>

        <button
          v-if="block.field_kind === 'password' || block.field_kind === 'secret'"
          type="button"
          title="Generate strong password"
          class="rounded-lg p-1.5 text-text-muted transition hover:bg-bg-hover hover:text-accent cursor-pointer"
          @click="genOpen = !genOpen"
        >
          <Sparkles class="h-3.5 w-3.5" />
        </button>

        <button
          type="button"
          :title="editing ? 'Done editing' : 'Edit field'"
          class="rounded-lg p-1.5 transition cursor-pointer"
          :class="editing ? 'bg-accent-soft text-accent' : 'text-text-muted hover:bg-bg-hover hover:text-text-primary'"
          @click="editing = !editing"
        >
          <Check v-if="editing" class="h-3.5 w-3.5" />
          <Pencil v-else class="h-3.5 w-3.5" />
        </button>

        <button
          type="button"
          :disabled="!block.value"
          class="inline-flex items-center gap-1 rounded-lg bg-bg-elevated px-2.5 py-1.5 text-xs font-medium text-text-primary transition hover:bg-accent-fill hover:text-white disabled:opacity-40 cursor-pointer"
          @click="copyValue"
        >
          <Check v-if="copied" class="h-3.5 w-3.5" />
          <Copy v-else class="h-3.5 w-3.5" />
          <span>{{ copied ? 'Copied' : 'Copy' }}</span>
        </button>
      </div>
    </div>

    <!-- Optional password strength bar when editing -->
    <div v-if="editing && strength && block.value" class="mt-2.5 flex items-center gap-2 border-t border-border-subtle pt-2">
      <div class="h-1 flex-1 overflow-hidden rounded-full bg-bg-elevated">
        <div class="h-full transition-all" :class="strength.color" :style="{ width: `${strength.pct}%` }" />
      </div>
      <span class="text-[10px] font-medium text-text-muted">{{ strength.label }}</span>
    </div>

    <!-- Inline Password Generator Popover -->
    <div v-if="genOpen" class="mt-2.5 flex flex-wrap items-center gap-2 rounded-lg border border-border-subtle bg-bg-elevated p-2.5 text-xs">
      <button
        type="button"
        class="inline-flex items-center gap-1 rounded-lg bg-accent-fill px-2.5 py-1 font-semibold text-white hover:bg-accent-fill-hover cursor-pointer"
        @click="applyRandom"
      >
        <Sparkles class="h-3 w-3" />
        Random ({{ genLength }} chars)
      </button>
      <input v-model.number="genLength" type="range" min="12" max="40" class="w-24 accent-accent" />
      <button
        type="button"
        class="rounded-lg border border-border-strong bg-bg-panel px-2.5 py-1 font-medium text-text-primary hover:bg-bg-hover cursor-pointer"
        @click="applyMemorable"
      >
        4-Word Passphrase
      </button>
    </div>
  </div>
</template>
