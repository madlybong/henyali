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
  tone: 'ok' | 'warn' | 'err' | 'muted'
  trayTip: string
  notify: boolean
  notifyText: string
  detail: string
}

const states: SyncStateSpec[] = [
  {
    id: 'synced',
    tab: 'Synced',
    label: 'Synced · 2m ago',
    tone: 'ok',
    trayTip: 'Henyali — Synced with Drive (Unlocked)',
    notify: false,
    notifyText: 'Silent — routine clean syncs never spam your desktop.',
    detail: 'Local SHA-256 matches Google Drive appDataFolder exactly. Safety copy vault.v1.prev.enc is ready.',
  },
  {
    id: 'syncing',
    tab: 'Syncing',
    label: 'Syncing with Drive...',
    tone: 'ok',
    trayTip: 'Henyali — Syncing with Drive... (Unlocked)',
    notify: false,
    notifyText: 'Silent — visible in sidebar card and tray tooltip.',
    detail: 'Uploading encrypted vault.v1.enc directly to googleapis.com with If-Match optimistic locking.',
  },
  {
    id: 'pending',
    tab: 'Pending Local',
    label: 'Saved locally · Syncing soon',
    tone: 'warn',
    trayTip: 'Henyali — Pending backup (Unlocked)',
    notify: false,
    notifyText: 'Silent — edits are already encrypted on disk.',
    detail: 'Your change saved atomically on this PC within 600ms; Drive backup fires automatically after 3 seconds.',
  },
  {
    id: 'offline',
    tab: 'Offline',
    label: 'Offline · Saved locally',
    tone: 'muted',
    trayTip: 'Henyali — Offline · Saved locally (Unlocked)',
    notify: true,
    notifyText: 'Calm Windows alert if retry fails: "Drive Sync Paused — saved safely on this PC."',
    detail: 'No internet connection. Keep working normally — Henyali retries automatically when back online.',
  },
  {
    id: 'conflict',
    tab: 'Conflict',
    label: 'Sync conflict · Review',
    tone: 'warn',
    trayTip: 'Henyali — Sync conflict (Unlocked)',
    notify: true,
    notifyText: 'Warning alert (click opens Conflicts view): "1 page needs review."',
    detail: 'Two devices edited the same item offline. Deterministic 3-way merge preserved both versions safely.',
  },
  {
    id: 'error',
    tab: 'Reconnect',
    label: 'Sync paused · Reconnect',
    tone: 'err',
    trayTip: 'Henyali — Sign-in needed (Unlocked)',
    notify: true,
    notifyText: 'Warning alert (click opens Sign-In): "Device was revoked or Google permission expired."',
    detail: 'Local vault remains 100% readable offline. Re-authenticate with Google to resume Drive backup.',
  },
]

const activeId = ref('synced')
const active = computed(() => states.find((s) => s.id === activeId.value) ?? states[0]!)
</script>

<template>
  <div class="hy-sync-demo">
    <div class="hy-sync-demo__tabs">
      <button
        v-for="st in states"
        :key="st.id"
        type="button"
        class="hy-sync-demo__tab"
        :class="{ 'is-active': activeId === st.id }"
        @click="activeId = st.id"
      >
        {{ st.tab }}
      </button>
    </div>

    <div class="hy-sync-demo__grid">
      <div class="hy-sync-demo__card" :class="`tone-${active.tone}`">
        <div class="hy-sync-demo__k">Sidebar Status Card</div>
        <div class="hy-sync-demo__status">
          <IconCloudCheck v-if="active.id === 'synced'" :size="16" :stroke="1.9" />
          <IconRefresh v-else-if="active.id === 'syncing'" :size="16" :stroke="1.9" class="hy-spin" />
          <IconCloudUpload v-else-if="active.id === 'pending'" :size="16" :stroke="1.9" />
          <IconCloudOff v-else-if="active.id === 'offline'" :size="16" :stroke="1.9" />
          <IconAlertTriangle v-else-if="active.id === 'conflict'" :size="16" :stroke="1.9" />
          <IconX v-else :size="16" :stroke="1.9" />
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
          <span class="hy-sync-demo__k">Native OS Notification</span>
          <span class="hy-sync-demo__notif" :class="{ 'is-on': active.notify }">
            <IconBell v-if="active.notify" :size="14" :stroke="1.85" />
            <IconBellOff v-else :size="14" :stroke="1.85" />
            {{ active.notifyText }}
          </span>
        </div>
      </div>
    </div>
  </div>
</template>

<style scoped>
.hy-sync-demo {
  margin: 24px 0;
  padding: 18px;
  border-radius: var(--hy-radius-lg);
  border: 1px solid var(--hy-border);
  background: var(--hy-panel);
}
.hy-sync-demo__tabs {
  display: flex;
  flex-wrap: wrap;
  gap: 6px;
  margin-bottom: 14px;
}
.hy-sync-demo__tab {
  padding: 6px 12px;
  border-radius: 999px;
  border: 1px solid var(--hy-border);
  background: var(--hy-elevated);
  color: var(--hy-text-2);
  font-size: 12px;
  font-weight: 500;
  cursor: pointer;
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
.hy-sync-demo__card {
  padding: 16px;
  border-radius: var(--hy-radius-md);
  border: 1px solid var(--hy-border);
  background: var(--hy-elevated);
}
.hy-sync-demo__card.tone-ok { border-color: var(--hy-accent-border); }
.hy-sync-demo__card.tone-warn { border-color: color-mix(in srgb, var(--hy-warn) 45%, transparent); }
.hy-sync-demo__card.tone-err { border-color: color-mix(in srgb, var(--hy-danger) 45%, transparent); }
.hy-sync-demo__k {
  display: block;
  font-family: var(--vp-font-family-mono);
  font-size: 10.5px;
  font-weight: 600;
  letter-spacing: 0.05em;
  text-transform: uppercase;
  color: var(--hy-text-3);
  margin-bottom: 6px;
}
.hy-sync-demo__status {
  display: inline-flex;
  align-items: center;
  gap: 7px;
  font-size: 15px;
  font-weight: 600;
  color: var(--hy-text);
}
.tone-ok .hy-sync-demo__status { color: var(--hy-accent); }
.tone-warn .hy-sync-demo__status { color: var(--hy-warn); }
.tone-err .hy-sync-demo__status { color: var(--hy-danger); }
.hy-sync-demo__detail {
  margin: 8px 0 0;
  font-size: 12.5px;
  line-height: 1.55;
  color: var(--hy-text-2);
}
.hy-sync-demo__meta {
  display: flex;
  flex-direction: column;
  justify-content: center;
  gap: 12px;
  padding: 14px 16px;
  border-radius: var(--hy-radius-md);
  border: 1px solid var(--hy-border);
  background: var(--hy-elevated);
}
.hy-sync-demo__row code {
  display: inline-block;
  font-size: 11.5px;
  padding: 4px 8px;
  border-radius: 6px;
  background: var(--hy-panel);
  border: 1px solid var(--hy-border);
  color: var(--hy-text);
}
.hy-sync-demo__notif {
  display: flex;
  align-items: flex-start;
  gap: 6px;
  font-size: 12.5px;
  line-height: 1.45;
  color: var(--hy-text-2);
}
.hy-sync-demo__notif.is-on { color: var(--hy-text); }
.hy-spin { animation: hy-spin 1.4s linear infinite; }
@keyframes hy-spin { from { transform: rotate(0deg); } to { transform: rotate(360deg); } }

@media (max-width: 768px) {
  .hy-sync-demo__grid { grid-template-columns: 1fr; }
}
</style>
