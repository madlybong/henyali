import {
  cloneDoc,
  folderContentEqual,
  itemContentEqual,
  type VaultDocument,
  type VaultFolder,
  type VaultItem,
} from '@/model/vaultDocument'

export interface MergeResult {
  merged: VaultDocument
  conflictItemIds: string[]
  changedFromRemote: boolean
}

function isLaterFolder(a: VaultFolder, b: VaultFolder): boolean {
  if (a.updated_at !== b.updated_at) return a.updated_at > b.updated_at
  if (a.name !== b.name) return a.name > b.name
  return a.id > b.id
}

function isLaterItem(a: VaultItem, b: VaultItem): boolean {
  if (a.updated_at !== b.updated_at) return a.updated_at > b.updated_at
  if (a.device_id !== b.device_id) return a.device_id > b.device_id
  return a.rev > b.rev
}

function breakFolderCycles(folderMap: Map<string, VaultFolder>): void {
  for (const [id, folder] of folderMap) {
    if (!folder.parent_id) continue
    if (!folderMap.has(folder.parent_id)) {
      folder.parent_id = null
      continue
    }
    const visited = new Set<string>([id])
    let cur: string | null = folder.parent_id
    let hasCycle = false
    while (cur) {
      if (visited.has(cur)) {
        hasCycle = true
        break
      }
      visited.add(cur)
      const next = folderMap.get(cur)
      cur = next ? next.parent_id : null
    }
    if (hasCycle) {
      folder.parent_id = null
    }
  }
}

export function threeWayMerge(
  base: VaultDocument | null,
  local: VaultDocument,
  remote: VaultDocument,
): MergeResult {
  let changedFromRemote = false
  const conflictItemIds: string[] = []

  const merged: VaultDocument = {
    schema_version: Math.max(local.schema_version, remote.schema_version),
    vault_id: remote.vault_id || local.vault_id,
    revision: Math.max(local.revision, remote.revision) + 1,
    updated_at: local.updated_at >= remote.updated_at ? local.updated_at : remote.updated_at,
    last_device_id: local.updated_at >= remote.updated_at ? local.last_device_id : remote.last_device_id,
    folders: [],
    items: [],
  }

  // 1. Folders
  const baseFolders = new Map((base?.folders ?? []).map((f) => [f.id, f]))
  const localFolders = new Map(local.folders.map((f) => [f.id, f]))
  const remoteFolders = new Map(remote.folders.map((f) => [f.id, f]))
  const allFolderIds = Array.from(new Set([...localFolders.keys(), ...remoteFolders.keys()])).sort()

  const mergedFolders = new Map<string, VaultFolder>()
  for (const id of allFolderIds) {
    const l = localFolders.get(id)
    const r = remoteFolders.get(id)
    const b = baseFolders.get(id)
    if (l && !r) {
      mergedFolders.set(id, cloneDoc(l))
      changedFromRemote = true
    } else if (!l && r) {
      mergedFolders.set(id, cloneDoc(r))
    } else if (l && r) {
      const lChanged = !b || !folderContentEqual(l, b)
      const rChanged = !b || !folderContentEqual(r, b)
      if (folderContentEqual(l, r)) {
        mergedFolders.set(id, cloneDoc(isLaterFolder(l, r) ? l : r))
      } else if (lChanged && !rChanged) {
        mergedFolders.set(id, cloneDoc(l))
        changedFromRemote = true
      } else if (!lChanged && rChanged) {
        mergedFolders.set(id, cloneDoc(r))
      } else {
        const takeLocal = isLaterFolder(l, r)
        mergedFolders.set(id, cloneDoc(takeLocal ? l : r))
        if (takeLocal) changedFromRemote = true
      }
    }
  }
  breakFolderCycles(mergedFolders)
  for (const id of allFolderIds) {
    const f = mergedFolders.get(id)!
    const r = remoteFolders.get(id)
    if (!r || !folderContentEqual(f, r)) changedFromRemote = true
    merged.folders.push(f)
  }

  // 2. Items
  const baseItems = new Map((base?.items ?? []).map((i) => [i.id, i]))
  const localItems = new Map(local.items.map((i) => [i.id, i]))
  const remoteItems = new Map(remote.items.map((i) => [i.id, i]))
  const allItemIdsSet = new Set([...localItems.keys(), ...remoteItems.keys()])
  const allItemIds = Array.from(allItemIdsSet).sort()

  const mergedItems = new Map<string, VaultItem>()
  for (const id of allItemIds) {
    const l = localItems.get(id)
    const r = remoteItems.get(id)
    const b = baseItems.get(id)

    if (l && !r) {
      mergedItems.set(id, cloneDoc(l))
      changedFromRemote = true
      continue
    }
    if (!l && r) {
      mergedItems.set(id, cloneDoc(r))
      continue
    }
    if (!l || !r) continue

    if (itemContentEqual(l, r)) {
      mergedItems.set(id, cloneDoc(isLaterItem(l, r) ? l : r))
      continue
    }

    const lChanged = !b || !itemContentEqual(l, b)
    const rChanged = !b || !itemContentEqual(r, b)
    if (lChanged && !rChanged) {
      mergedItems.set(id, cloneDoc(l))
      changedFromRemote = true
    } else if (!lChanged && rChanged) {
      mergedItems.set(id, cloneDoc(r))
    } else {
      const localWins = isLaterItem(l, r)
      const primary = localWins ? l : r
      const loser = localWins ? r : l
      mergedItems.set(id, cloneDoc(primary))

      let conflictId = `${loser.id}-conflict-${loser.device_id || 'peer'}-${loser.rev}`
      if (mergedItems.has(conflictId) || allItemIdsSet.has(conflictId)) {
        conflictId += '-dup'
      }
      const copy = cloneDoc(loser)
      copy.id = conflictId
      copy.title = `${loser.title} (Conflict Copy)`
      copy.deleted_at = null
      copy.updated_at = loser.updated_at >= primary.updated_at ? loser.updated_at : primary.updated_at
      if (!copy.tags.includes('sync-conflict')) {
        copy.tags.push('sync-conflict')
      }
      conflictItemIds.push(conflictId)
      mergedItems.set(conflictId, copy)
      changedFromRemote = true
    }
  }

  for (const id of Array.from(mergedItems.keys()).sort()) {
    const item = mergedItems.get(id)!
    if (item.folder_id && !mergedFolders.has(item.folder_id)) {
      item.folder_id = null
      changedFromRemote = true
    }
    merged.items.push(item)
  }

  conflictItemIds.sort()
  if (!changedFromRemote) {
    merged.revision = remote.revision
  }
  return { merged, conflictItemIds, changedFromRemote }
}
