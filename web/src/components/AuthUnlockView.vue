<script setup lang="ts">
import { computed, onBeforeUnmount, onMounted, ref } from 'vue'
import {
  ArrowRight,
  Cloud,
  Eye,
  EyeOff,
  KeyRound,
  Loader2,
  Moon,
  Sun,
} from 'lucide-vue-next'
import { useVaultStore } from '@/stores/vaultStore'
import HenyaliLogo from '@/components/HenyaliLogo.vue'
import { useUiStore } from '@/stores/uiStore'
import { scorePassphraseStrength } from '@/utils/passwordGenerator'

const vault = useVaultStore()
const ui = useUiStore()

type Step = 'welcome' | 'unlock' | 'recovery' | 'create'
const step = ref<Step>(vault.meta.exists ? 'unlock' : 'welcome')

const passphrase = ref('')
const confirmPassphrase = ref('')
const recoveryInput = ref('')
const showPw = ref(false)
const localError = ref('')
const restoring = ref(false)

const strength = computed(() => scorePassphraseStrength(passphrase.value))
const needsWebGoogleGate = computed(() => vault.mode === 'web' && !vault.auth.authenticated)

let unsubscribeLogin: (() => void) | null = null

onMounted(() => {
  unsubscribeLogin = vault.onGoogleLoginOutcome(async (ev) => {
    if (ev.type === 'cancelled') {
      localError.value = ''
      ui.toast('Google sign-in cancelled', 'info')
      return
    }
    if (ev.type === 'failed') {
      localError.value = ev.message
      return
    }
    // Completed! Check if an encrypted backup already exists in Google Drive
    localError.value = ''
    if (ev.status.remote_exists && !vault.meta.exists) {
      restoring.value = true
      try {
        await vault.pullFromCloud()
        step.value = 'unlock'
        ui.toast('Backup found in Google Drive', 'success', 'Enter your Vault Passphrase to unlock.')
      } catch (e) {
        localError.value = e instanceof Error ? e.message : String(e)
      } finally {
        restoring.value = false
      }
    } else if (!vault.meta.exists) {
      step.value = 'create'
      ui.toast(`Signed in as ${ev.status.user?.email ?? 'Google user'}`, 'success', 'Now choose your Vault Passphrase.')
    } else {
      ui.toast(`Connected ${ev.status.user?.email ?? 'Google Drive'}`, 'success')
    }
  })
})

onBeforeUnmount(() => {
  unsubscribeLogin?.()
})

async function beginGoogleSignIn(): Promise<void> {
  localError.value = ''
  try {
    const outcome = await vault.startGoogleLogin()
    if (outcome === 'needs_setup') {
      ui.googleSetupOpen = true
    }
  } catch (e) {
    localError.value = e instanceof Error ? e.message : String(e)
  }
}

async function handleUnlock(): Promise<void> {
  localError.value = ''
  try {
    await vault.unlock(passphrase.value, 'password')
    passphrase.value = ''
  } catch (e) {
    localError.value = e instanceof Error ? e.message : String(e)
  }
}

async function handleRecoveryUnlock(): Promise<void> {
  localError.value = ''
  try {
    await vault.unlock(recoveryInput.value, 'recovery_key')
    recoveryInput.value = ''
    ui.toast('Vault unlocked with Recovery Card', 'success')
  } catch (e) {
    localError.value = e instanceof Error ? e.message : String(e)
  }
}

async function handleCreate(): Promise<void> {
  localError.value = ''
  if (passphrase.value.length < 8) {
    localError.value = 'Please choose a passphrase of at least 8 characters.'
    return
  }
  if (passphrase.value !== confirmPassphrase.value) {
    localError.value = 'Those two passphrases do not match.'
    return
  }
  try {
    await vault.createVault(passphrase.value)
    passphrase.value = ''
    confirmPassphrase.value = ''
  } catch (e) {
    localError.value = e instanceof Error ? e.message : String(e)
  }
}

async function restoreLatestFromDrive(): Promise<void> {
  localError.value = ''
  try {
    if (!vault.auth.authenticated) {
      await beginGoogleSignIn()
      return
    }
    restoring.value = true
    const found = await vault.pullFromCloud()
    if (found) {
      step.value = 'unlock'
      ui.toast('Downloaded your latest encrypted backup', 'success')
    } else {
      ui.toast('No backup found in Google Drive yet', 'info')
    }
  } catch (e) {
    localError.value = e instanceof Error ? e.message : String(e)
  } finally {
    restoring.value = false
  }
}
</script>

<template>
  <div class="relative flex h-full w-full items-center justify-center bg-bg-base p-6">
    <!-- Subtle Theme Toggle in corner -->
    <button
      type="button"
      :title="ui.isDark ? 'Switch to Light Mode' : 'Switch to Dark Mode'"
      class="absolute right-5 top-5 rounded-full border border-border-subtle bg-bg-panel p-2 text-text-muted transition hover:bg-bg-hover hover:text-text-primary cursor-pointer"
      @click="ui.toggleTheme()"
    >
      <Sun v-if="ui.isDark" class="h-4 w-4" />
      <Moon v-else class="h-4 w-4" />
    </button>

    <div class="w-full max-w-[420px] rounded-2xl border border-border-subtle bg-bg-panel p-8 shadow-xl">
      <!-- Calm Brand Header -->
      <div class="mb-7 text-center">
        <div class="mx-auto mb-3 flex justify-center">
          <HenyaliLogo variant="squircle" :size="52" />
        </div>
        <h1 class="text-2xl font-semibold tracking-tight text-text-primary">Henyali</h1>
        <p class="mt-1 text-sm text-text-secondary">
          Your private, encrypted workspace for passwords, keys &amp; notes.
        </p>
      </div>

      <!-- Waiting for Google Browser Sign-In -->
      <div v-if="vault.loginInProgress" class="space-y-4 text-center">
        <div class="rounded-xl border border-border-subtle bg-bg-elevated px-5 py-6">
          <Loader2 class="mx-auto mb-3 h-7 w-7 animate-spin text-accent" />
          <p class="text-sm font-medium text-text-primary">Finish signing in in your browser</p>
          <p class="mt-1 text-xs text-text-secondary">
            Choose your Google account and approve access so Henyali can save your encrypted backups in Drive.
          </p>
        </div>
        <button
          type="button"
          class="w-full rounded-xl border border-border-strong bg-bg-panel px-4 py-2.5 text-sm font-medium text-text-secondary transition hover:bg-bg-hover hover:text-text-primary cursor-pointer"
          @click="vault.cancelGoogleLogin()"
        >
          Cancel Sign-In
        </button>
      </div>

      <!-- Web App Single-User Google Gate -->
      <div v-else-if="needsWebGoogleGate" class="space-y-4">
        <button
          type="button"
          :disabled="vault.busy"
          class="flex w-full items-center justify-center gap-2.5 rounded-xl bg-accent-fill px-4 py-3 text-sm font-semibold text-white transition hover:bg-accent-fill-hover disabled:opacity-50 cursor-pointer"
          @click="beginGoogleSignIn"
        >
          <Cloud class="h-4 w-4" />
          Continue with Google
        </button>
        <p v-if="!vault.auth.oauth_configured" class="text-center text-xs text-warning">
          Google sign-in isn't configured on this server yet.
        </p>
      </div>

      <!-- Step 1: First-Run Welcome (WhatsApp-style Google First) -->
      <div v-else-if="step === 'welcome' && !vault.meta.exists" class="space-y-3.5">
        <button
          type="button"
          :disabled="restoring"
          class="flex w-full items-center justify-center gap-2.5 rounded-xl bg-accent-fill px-4 py-3 text-sm font-semibold text-white transition hover:bg-accent-fill-hover disabled:opacity-50 cursor-pointer"
          @click="beginGoogleSignIn"
        >
          <Cloud class="h-4 w-4" />
          Continue with Google
        </button>
        <p class="text-center text-xs text-text-muted">
          Automatically backs up encrypted copies to your personal Google Drive. Only you can read them.
        </p>

        <div v-if="localError" class="rounded-lg bg-danger-soft px-3 py-2 text-xs text-danger">
          {{ localError }}
        </div>

        <div class="relative py-2">
          <div class="absolute inset-0 flex items-center">
            <div class="w-full border-t border-border-subtle" />
          </div>
          <div class="relative flex justify-center">
            <span class="bg-bg-panel px-3 text-[11px] text-text-muted">or</span>
          </div>
        </div>

        <button
          type="button"
          class="flex w-full items-center justify-center gap-1.5 rounded-xl border border-border-strong bg-bg-elevated px-4 py-2.5 text-sm font-medium text-text-primary transition hover:bg-bg-hover cursor-pointer"
          @click="step = 'create'; localError = ''"
        >
          Start offline on this PC
          <ArrowRight class="h-3.5 w-3.5 text-text-muted" />
        </button>
      </div>

      <!-- Returning Lock Screen -->
      <div v-else-if="step === 'unlock'" class="space-y-4">
        <div
          v-if="vault.auth.authenticated && vault.auth.user"
          class="flex items-center justify-between rounded-xl border border-border-subtle bg-bg-elevated px-3.5 py-2.5 text-xs"
        >
          <div class="flex items-center gap-2 truncate">
            <Cloud class="h-3.5 w-3.5 shrink-0 text-accent" />
            <span class="truncate font-medium text-text-primary">
              {{ vault.auth.user.name || vault.auth.user.email }}
            </span>
          </div>
          <button
            type="button"
            class="text-text-muted hover:text-text-primary cursor-pointer"
            @click="vault.logout()"
          >
            Switch
          </button>
        </div>

        <form class="space-y-3.5" @submit.prevent="handleUnlock">
          <div>
            <label class="mb-1.5 block text-xs font-medium text-text-secondary">Vault Passphrase</label>
            <div class="relative">
              <input
                v-model="passphrase"
                autofocus
                :type="showPw ? 'text' : 'password'"
                autocomplete="current-password"
                placeholder="Enter your passphrase"
                class="w-full rounded-xl border border-border-strong bg-bg-elevated px-3.5 py-2.5 pr-10 text-sm text-text-primary placeholder:text-text-muted focus:border-accent focus:outline-none"
              />
              <button
                type="button"
                class="absolute right-3 top-1/2 -translate-y-1/2 text-text-muted hover:text-text-primary cursor-pointer"
                @click="showPw = !showPw"
              >
                <EyeOff v-if="showPw" class="h-4 w-4" />
                <Eye v-else class="h-4 w-4" />
              </button>
            </div>
          </div>

          <p v-if="localError || vault.lastError" class="rounded-lg bg-danger-soft px-3 py-2 text-xs text-danger">
            {{ localError || vault.lastError }}
          </p>

          <button
            type="submit"
            :disabled="vault.busy || !passphrase"
            class="flex w-full items-center justify-center gap-2 rounded-xl bg-accent-fill px-4 py-2.5 text-sm font-semibold text-white transition hover:bg-accent-fill-hover disabled:opacity-50 cursor-pointer"
          >
            <Loader2 v-if="vault.busy" class="h-4 w-4 animate-spin" />
            <span>{{ vault.busy ? 'Unlocking...' : 'Unlock Henyali' }}</span>
          </button>
        </form>

        <div class="flex items-center justify-between pt-1 text-xs">
          <button
            type="button"
            class="text-text-muted hover:text-text-primary cursor-pointer"
            @click="step = 'recovery'; localError = ''"
          >
            Use Recovery Card
          </button>
          <button
            v-if="vault.mode === 'desktop'"
            type="button"
            class="inline-flex items-center gap-1 text-text-muted hover:text-accent cursor-pointer"
            @click="restoreLatestFromDrive"
          >
            <Cloud class="h-3 w-3" />
            {{ vault.auth.authenticated ? 'Check Drive backup' : 'Restore from Google' }}
          </button>
        </div>
      </div>

      <!-- Recovery Card Unlock -->
      <div v-else-if="step === 'recovery'" class="space-y-4">
        <form class="space-y-3.5" @submit.prevent="handleRecoveryUnlock">
          <div>
            <label class="mb-1.5 block text-xs font-medium text-text-secondary">
              Emergency Recovery Card Key
            </label>
            <textarea
              v-model="recoveryInput"
              autofocus
              rows="3"
              placeholder="XXXX-XXXX-XXXX-XXXX-..."
              class="w-full rounded-xl border border-border-strong bg-bg-elevated px-3.5 py-2.5 font-mono text-xs text-text-primary placeholder:text-text-muted focus:border-accent focus:outline-none"
            />
          </div>
          <p v-if="localError || vault.lastError" class="rounded-lg bg-danger-soft px-3 py-2 text-xs text-danger">
            {{ localError || vault.lastError }}
          </p>
          <button
            type="submit"
            :disabled="vault.busy || !recoveryInput.trim()"
            class="flex w-full items-center justify-center gap-2 rounded-xl bg-accent-fill px-4 py-2.5 text-sm font-semibold text-white transition hover:bg-accent-fill-hover disabled:opacity-50 cursor-pointer"
          >
            <KeyRound class="h-4 w-4" />
            {{ vault.busy ? 'Checking Recovery Card...' : 'Unlock with Recovery Card' }}
          </button>
        </form>
        <button
          type="button"
          class="w-full text-center text-xs text-text-muted hover:text-text-primary cursor-pointer"
          @click="step = vault.meta.exists ? 'unlock' : 'welcome'; localError = ''"
        >
          Back
        </button>
      </div>

      <!-- Create New Vault Passphrase -->
      <div v-else class="space-y-4">
        <div
          v-if="vault.auth.authenticated && vault.auth.user"
          class="flex items-center gap-2 rounded-xl border border-accent/25 bg-accent-soft px-3.5 py-2 text-xs text-text-primary"
        >
          <Cloud class="h-3.5 w-3.5 text-accent" />
          <span class="truncate">Backup ready for <strong>{{ vault.auth.user.email }}</strong></span>
        </div>

        <form class="space-y-3.5" @submit.prevent="handleCreate">
          <div>
            <label class="mb-1.5 block text-xs font-medium text-text-secondary">
              Create your Vault Passphrase
            </label>
            <div class="relative">
              <input
                v-model="passphrase"
                autofocus
                :type="showPw ? 'text' : 'password'"
                autocomplete="new-password"
                placeholder="e.g., three or four memorable words"
                class="w-full rounded-xl border border-border-strong bg-bg-elevated px-3.5 py-2.5 pr-10 text-sm text-text-primary placeholder:text-text-muted focus:border-accent focus:outline-none"
              />
              <button
                type="button"
                class="absolute right-3 top-1/2 -translate-y-1/2 text-text-muted hover:text-text-primary cursor-pointer"
                @click="showPw = !showPw"
              >
                <EyeOff v-if="showPw" class="h-4 w-4" />
                <Eye v-else class="h-4 w-4" />
              </button>
            </div>
            <div v-if="passphrase" class="mt-2 space-y-1">
              <div class="flex items-center gap-2">
                <div class="h-1.5 flex-1 overflow-hidden rounded-full bg-bg-elevated">
                  <div
                    class="h-full transition-all"
                    :class="strength.color"
                    :style="{ width: `${strength.pct}%` }"
                  />
                </div>
                <span class="text-[11px] font-medium text-text-secondary">{{ strength.label }}</span>
              </div>
              <p class="text-[11px] text-text-muted">{{ strength.hint }}</p>
            </div>
          </div>

          <div>
            <label class="mb-1.5 block text-xs font-medium text-text-secondary">Confirm Passphrase</label>
            <input
              v-model="confirmPassphrase"
              :type="showPw ? 'text' : 'password'"
              autocomplete="new-password"
              placeholder="Type it once more"
              class="w-full rounded-xl border border-border-strong bg-bg-elevated px-3.5 py-2.5 text-sm text-text-primary placeholder:text-text-muted focus:border-accent focus:outline-none"
            />
          </div>

          <p v-if="localError || vault.lastError" class="rounded-lg bg-danger-soft px-3 py-2 text-xs text-danger">
            {{ localError || vault.lastError }}
          </p>

          <button
            type="submit"
            :disabled="vault.busy || !passphrase"
            class="flex w-full items-center justify-center gap-2 rounded-xl bg-accent-fill px-4 py-2.5 text-sm font-semibold text-white transition hover:bg-accent-fill-hover disabled:opacity-50 cursor-pointer"
          >
            <Loader2 v-if="vault.busy" class="h-4 w-4 animate-spin" />
            <span>{{ vault.busy ? 'Creating your private vault...' : 'Create My Vault' }}</span>
          </button>
        </form>

        <button
          v-if="!vault.meta.exists"
          type="button"
          class="w-full text-center text-xs text-text-muted hover:text-text-primary cursor-pointer"
          @click="step = 'welcome'; localError = ''"
        >
          Back
        </button>
      </div>
    </div>
  </div>
</template>
