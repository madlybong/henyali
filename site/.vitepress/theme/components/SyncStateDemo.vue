<script setup lang="ts">
import { computed, ref } from 'vue'
import {
  IconAlertTriangle,
  IconBell,
  IconBellOff,
  IconCloudCheck,
  IconCloudOff,
  IconCloudUpload,
  IconRefresh,
  IconX,
} from '@tabler/icons-vue'

interface SyncStateSpec {
  id: string
  tab: string
  label: string
  tone: 'ok' | 'active' | 'warn' | 'err' | 'muted'
  trayTip: string
  notify: boolean
  notifyText: string
  detail: string
}

const states: SyncStateSpec[] = [
  {
    id: 'synced',
    tab: 'Synced',
    label: 'Synced, 2m ago',
    tone: 'ok',
    trayTip: 'Henyali: Synced with Drive (Unlocked)',
    notify: false,
    notifyText: 'Silent. Routine clean syncs never interrupt your work.',
    detail: 'Local SHA-256 matches Google Drive appDataFolder exactly. Previous snapshot vault.v1.prev.enc is stored alongside it.',
  },
  {
    id: 'syncing',
    tab: 'Syncing',
    label: 'Syncing with Drive...',
    tone: 'active',
    trayTip: 'Henyali: Syncing with Drive (Unlocked)',
    notify: false,
    notifyText: 'Silent. Reflected in the sidebar status card and tray tooltip.',
    detail: 'Uploading encrypted vault.v1.enc directly to googleapis.com with optimistic revision checks.',
  },
  {
    id: 'pending',
    tab: 'Pending Local',
    label: 'Saved locally, syncing soon',
    tone: 'warn',
    trayTip: 'Henyali: Pending backup (Unlocked)',
    notify: false,
    notifyText: 'Silent. Changes are already encrypted on local disk.',
    detail: 'Saved atomically to disk within 600ms. Background upload runs automatically after a short debounce window.',
  },
  {
    id: 'offline',
    tab: 'Offline',
    label: 'Offline, saved locally',
    tone: 'muted',
    trayTip: 'Henyali: Offline, saved locally (Unlocked)',
    notify: true,
    notifyText: 'Quiet Windows alert on retry failure: "Drive sync paused. Saved safely on this PC."',
    detail: 'No network connection. Keep working normally. Henyali retries automatically when connectivity returns.',
  },
  {
    id: 'conflict',
    tab: 'Conflict',
    label: 'Sync conflict, review',
    tone: 'warn',
    trayTip: 'Henyali: Sync conflict (Unlocked)',
    notify: true,
    notifyText: 'Actionable Windows alert (opens Conflicts view): "1 item needs review."',
    detail: 'Two devices modified the same item offline. Both versions are preserved for explicit review rather than overwritten.',
  },
  {
    id: 'error',
    tab: 'Reconnect',
    label: 'Sync paused, reconnect',
    tone: 'err',
    trayTip: 'Henyali: Sign-in needed (Unlocked)',
    notify: true,
    notifyText: 'Actionable Windows alert (opens Sign-In): "Device was revoked or Google permission expired."',
    detail: 'Your local vault remains completely readable offline. Re-authenticate with Google to resume Drive backup.',
  },
]

const activeId = ref('synced')
const active = computed(() => states.find((s) => s.id === activeId.value) ?? states[0]!)
</script>

<template>
  <div class="hy-sync-demo">
    <div class="hy-sync-demo__tabs" role="tablist" aria-label="Local to Drive sync states">
      <button
        v-for="st in states"
        :key="st.id"
        type="button"
        role="tab"
        :aria-selected="activeId === st.id"
        class="hy-sync-demo__tab"
        :class="{ 'is-active': activeId === st.id }"
        @click="activeId = st.id"
      >
        {{ st.tab }}
      </button>
    </div>

    <div class="hy-sync-demo__grid">
      <div class="hy-sync-demo__card" :class="`tone-${active.tone}`">
        <div class="hy-sync-demo__k">Sidebar Status</div>
        <div class="hy-sync-demo__status">
          <IconCloudCheck v-if="active.id === 'synced'" :size="17" :stroke="1.9" />
          <IconRefresh v-else-if="active.id === 'syncing'" :size="17" :stroke="1.9" class="hy-spin" />
          <IconCloudUpload v-else-if="active.id === 'pending'" :size="17" :stroke="1.9" />
          <IconCloudOff v-else-if="active.id === 'offline'" :size="17" :stroke="1.9" />
          <IconAlertTriangle v-else-if="active.id === 'conflict'" :size="17" :stroke="1.9" />
          <IconX v-else :size="17" :stroke="1.9" />
          <span>{{ active.label }}</span>
        </div>
        <p class="hy-sync-demo__detail">{{ active.detail }}</p>
      </div>

      <div class="hy-sync-demo__meta">
        <div class="hy-sync-demo__row">
          <span class="hy-sync-demo__k">Windows Tray Tooltip</span>
          <code class="hy-mono">{{ active.trayTip }}</code>
        </div>
        <div class="hy-sync-demo__row">
          <span class="hy-sync-demo__k">Native OS Alert</span>
          <span class="hy-sync-demo__notif" :class="{ 'is-on': active.notify }">
            <IconBell v-if="active.notify" :size="14" :stroke="1.8" />
            <IconBellOff v-else :size="14" :stroke="1.8" />
            <span>{{ active.notifyText }}</span>
          </span>
        </div>
      </div>
    </div>
  </div>
</template>

<style scoped>
.hy-sync-demo {
  margin: 24px 0;
  padding: 20px;
  border-radius: var(--hy-radius-lg);
  background: var(--hy-surface);
  border: 1px solid var(--hy-hairline);
}

.hy-sync-demo__tabs {
  display: flex;
  flex-wrap: wrap;
  gap: 8px;
  margin-bottom: 16px;
}

.hy-sync-demo__tab {
  padding: 7px 14px;
  border-radius: 999px;
  border: 1px solid var(--hy-hairline);
  background: var(--hy-surface-2);
  color: var(--hy-text-2);
  font-size: 12.5px;
  font-weight: 500;
  cursor: pointer;
  transition: background-color 150ms ease, border-color 150ms ease, color 150ms ease;
}

.hy-sync-demo__tab:hover {
  background: var(--hy-surface-hover);
  color: var(--hy-text);
}

.hy-sync-demo__tab.is-active {
  background: var(--hy-accent-soft);
  border-color: var(--hy-accent);
  color: var(--hy-accent);
  font-weight: 600;
}

.hy-sync-demo__grid {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 14px;
}

.hy-sync-demo__card,
.hy-sync-demo__meta {
  padding: 18px 20px;
  border-radius: var(--hy-radius-md);
  background: var(--hy-surface-2);
  border: 1px solid var(--hy-hairline-soft);
}

.hy-sync-demo__card.tone-ok { border-color: color-mix(in srgb, var(--hy-ok) 35%, transparent); }
.hy-sync-demo__card.tone-active { border-color: var(--hy-accent-ring); }
.hy-sync-demo__card.tone-warn { border-color: color-mix(in srgb, var(--hy-warn) 35%, transparent); }
.hy-sync-demo__card.tone-err { border-color: color-mix(in srgb, var(--hy-danger) 35%, transparent); }

.hy-sync-demo__k {
  display: block;
  font-size: 11px;
  font-weight: 600;
  color: var(--hy-text-3);
  margin-bottom: 8px;
}

.hy-sync-demo__status {
  display: inline-flex;
  align-items: center;
  gap: 8px;
  font-size: 15.5px;
  font-weight: 600;
  letter-spacing: -0.015em;
  color: var(--hy-text);
}

.tone-ok .hy-sync-demo__status { color: var(--hy-ok); }
.tone-active .hy-sync-demo__status { color: var(--hy-accent); }
.tone-warn .hy-sync-demo__status { color: var(--hy-warn); }
.tone-err .hy-sync-demo__status { color: var(--hy-danger); }

.hy-sync-demo__detail {
  margin: 10px 0 0;
  font-size: 13px;
  line-height: 1.58;
  color: var(--hy-text-2);
}

.hy-sync-demo__meta {
  display: flex;
  flex-direction: column;
  justify-content: center;
  gap: 14px;
}

.hy-sync-demo__row code {
  display: inline-block;
  font-size: 11.5px;
  padding: 5px 10px;
  border-radius: 8px;
  background: var(--hy-surface);
  border: 1px solid var(--hy-hairline);
  color: var(--hy-text);
}

.hy-sync-demo__notif {
  display: flex;
  align-items: flex-start;
  gap: 8px;
  font-size: 13px;
  line-height: 1.5;
  color: var(--hy-text-2);
}

.hy-sync-demo__notif.is-on {
  color: var(--hy-text);
}

.hy-spin {
  animation: hy-spin 1.4s linear infinite;
}

@keyframes hy-spin {
  from { transform: rotate(0deg); }
  to { transform: rotate(360deg); }
}

@media (max-width: 767px) {
  .hy-sync-demo__grid {
    grid-template-columns: 1fr;
  }
}
</style>
