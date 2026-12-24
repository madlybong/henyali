<script setup lang="ts">
import { computed } from 'vue'
import { Folder, FolderPlus, Trash2 } from 'lucide-vue-next'
import type { VaultFolder } from '@/model/vaultDocument'

const props = defineProps<{
  folders: VaultFolder[]
  parentId: string | null
  depth: number
  selectedFolderId: string | null
}>()

const emit = defineEmits<{
  (e: 'select', folderId: string): void
  (e: 'createChild', parentId: string): void
  (e: 'delete', folderId: string): void
}>()

const children = computed(() =>
  props.folders.filter((f) => (f.parent_id ?? null) === props.parentId),
)
</script>

<template>
  <ul class="space-y-0.5">
    <li v-for="folder in children" :key="folder.id">
      <div
        class="group flex items-center gap-1.5 rounded-md px-2 py-1.5 text-xs transition cursor-pointer"
        :class="
          selectedFolderId === folder.id
            ? 'bg-bg-active text-accent font-medium'
            : 'text-text-secondary hover:bg-bg-hover hover:text-text-primary'
        "
        :style="{ paddingLeft: `${8 + depth * 14}px` }"
        @click="emit('select', folder.id)"
      >
        <Folder class="h-3.5 w-3.5 shrink-0" />
        <span class="truncate flex-1">{{ folder.name }}</span>
        <button
          type="button"
          title="New subfolder"
          class="hidden rounded p-0.5 text-text-muted hover:bg-bg-elevated hover:text-text-primary group-hover:block cursor-pointer"
          @click.stop="emit('createChild', folder.id)"
        >
          <FolderPlus class="h-3 w-3" />
        </button>
        <button
          type="button"
          title="Delete folder"
          class="hidden rounded p-0.5 text-text-muted hover:bg-danger-soft hover:text-danger group-hover:block cursor-pointer"
          @click.stop="emit('delete', folder.id)"
        >
          <Trash2 class="h-3 w-3" />
        </button>
      </div>
      <FolderTreeBranch
        v-if="folders.some((f) => (f.parent_id ?? null) === folder.id)"
        :folders="folders"
        :parent-id="folder.id"
        :depth="depth + 1"
        :selected-folder-id="selectedFolderId"
        @select="(id) => emit('select', id)"
        @create-child="(id) => emit('createChild', id)"
        @delete="(id) => emit('delete', id)"
      />
    </li>
  </ul>
</template>

<script lang="ts">
export default {
  name: 'FolderTreeBranch',
}
</script>
