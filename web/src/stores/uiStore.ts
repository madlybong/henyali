import { defineStore } from 'pinia'
import { ref } from 'vue'
import { getTransport } from '@/transport'

export interface ToastMessage {
  id: number
  title: string
  detail?: string
  kind: 'success' | 'error' | 'info' | 'warning'
}

export const useUiStore = defineStore('ui', () => {
  const isDark = ref(true)
  const commandPaletteOpen = ref(false)
  const settingsOpen = ref(false)
  const shortcutsOpen = ref(false)
  const googleSetupOpen = ref(false)
  const focusMode = ref(false)
  const toasts = ref<ToastMessage[]>([])
  const clipboardCountdown = ref(0)

  let nextToastId = 1
  let countdownInterval: number | null = null

  function applyTheme(dark = isDark.value): void {
    isDark.value = dark
    if (typeof document !== 'undefined') {
      document.documentElement.classList.toggle('dark', dark)
    }
    void getTransport().setNativeTheme(dark).catch(() => {})
  }

  function toggleTheme(): void {
    applyTheme(!isDark.value)
  }

  function toast(title: string, kind: ToastMessage['kind'] = 'info', detail?: string): void {
    const id = nextToastId++
    toasts.value.push({ id, title, kind, detail })
    window.setTimeout(() => {
      toasts.value = toasts.value.filter((t) => t.id !== id)
    }, 4500)
  }

  function startClipboardCountdown(seconds: number): void {
    if (countdownInterval !== null) {
      window.clearInterval(countdownInterval)
      countdownInterval = null
    }
    clipboardCountdown.value = seconds
    if (seconds <= 0) return
    countdownInterval = window.setInterval(() => {
      clipboardCountdown.value = Math.max(0, clipboardCountdown.value - 1)
      if (clipboardCountdown.value === 0 && countdownInterval !== null) {
        window.clearInterval(countdownInterval)
        countdownInterval = null
      }
    }, 1000)
  }

  return {
    isDark,
    commandPaletteOpen,
    settingsOpen,
    shortcutsOpen,
    googleSetupOpen,
    focusMode,
    toasts,
    clipboardCountdown,
    applyTheme,
    toggleTheme,
    toast,
    startClipboardCountdown,
  }
})
