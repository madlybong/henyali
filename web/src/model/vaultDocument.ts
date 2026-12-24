import { generateUuidV4, utcNowIso8601 } from '@/crypto/primitives'

export const VAULT_SCHEMA_VERSION = 1
export const MAX_ITEM_HISTORY = 10

export interface KvField {
  id: string
  key: string
  value: string
  sensitive: boolean
  note: string
}

export interface ChecklistItem {
  id: string
  text: string
  checked: boolean
}

export type BlockKind = 'text' | 'heading' | 'checklist' | 'secret' | 'kv_table' | 'code' | 'divider'
export type SecretFieldKind = 'password' | 'secret' | 'url' | 'email' | 'username' | 'text'

export interface PageBlock {
  id: string
  kind: BlockKind
  level: number
  text: string
  label: string
  value: string
  masked: boolean
  field_kind: SecretFieldKind
  note: string
  language: string
  checklist_items: ChecklistItem[]
  kv_rows: KvField[]
}

export interface ItemHistoryEntry {
  rev: number
  updated_at: string
  device_id: string
  title: string
  icon?: string
  summary: string
  kv_fields: KvField[]
  note_content: string
  note_format: string
  note_language: string
  blocks?: PageBlock[]
}

export interface VaultFolder {
  id: string
  parent_id: string | null
  name: string
  icon: string
  sort_order: number
  updated_at: string
  deleted_at: string | null
}

export interface VaultItem {
  id: string
  type: 'kv_set' | 'note'
  title: string
  icon?: string
  folder_id: string | null
  tags: string[]
  favorite: boolean
  created_at: string
  updated_at: string
  rev: number
  device_id: string
  deleted_at: string | null
  summary: string
  kv_fields: KvField[]
  note_content: string
  note_format: 'markdown' | 'plain' | 'code'
  note_language: string
  blocks?: PageBlock[]
  history: ItemHistoryEntry[]
}

export interface VaultDocument {
  schema_version: number
  vault_id: string
  revision: number
  updated_at: string
  last_device_id: string
  folders: VaultFolder[]
  items: VaultItem[]
}

export function createBlock(kind: BlockKind, overrides: Partial<PageBlock> = {}): PageBlock {
  const base: PageBlock = {
    id: generateUuidV4(),
    kind,
    level: kind === 'heading' ? 2 : 0,
    text: '',
    label: '',
    value: '',
    masked: true,
    field_kind: 'secret',
    note: '',
    language: 'plain',
    checklist_items:
      kind === 'checklist'
        ? [{ id: generateUuidV4(), text: '', checked: false }]
        : [],
    kv_rows:
      kind === 'kv_table'
        ? [{ id: generateUuidV4(), key: '', value: '', sensitive: true, note: '' }]
        : [],
  }
  return { ...base, ...overrides }
}

/**
 * Seamlessly migrates legacy `kv_set` and `note` items into Notion-style `blocks[]`
 * without losing any data or breaking Vault Format v1 backwards compatibility.
 */
export function ensureItemBlocks(item: VaultItem): PageBlock[] {
  if (Array.isArray(item.blocks) && item.blocks.length > 0) {
    return item.blocks
  }
  const migrated: PageBlock[] = []
  if (item.kv_fields && item.kv_fields.length > 0) {
    migrated.push(
      createBlock('kv_table', {
        label: item.title || 'Saved Keys',
        kv_rows: cloneDoc(item.kv_fields),
      }),
    )
  }
  if (item.note_content && item.note_content.trim().length > 0) {
    if (item.note_format === 'code' || (item.note_language && item.note_language !== 'markdown' && item.note_language !== 'plain')) {
      migrated.push(
        createBlock('code', {
          text: item.note_content,
          language: item.note_language || 'plain',
        }),
      )
    } else {
      migrated.push(createBlock('text', { text: item.note_content }))
    }
  }
  return migrated
}

export function createEmptyDocument(vaultId: string, deviceId = 'web'): VaultDocument {
  return {
    schema_version: VAULT_SCHEMA_VERSION,
    vault_id: vaultId,
    revision: 1,
    updated_at: utcNowIso8601(),
    last_device_id: deviceId,
    folders: [],
    items: [],
  }
}

export function cloneDoc<T>(val: T): T {
  return JSON.parse(JSON.stringify(val)) as T
}

export function kvFieldsEqual(a: KvField[], b: KvField[]): boolean {
  if (a.length !== b.length) return false
  for (let i = 0; i < a.length; i++) {
    const x = a[i]!
    const y = b[i]!
    if (x.id !== y.id || x.key !== y.key || x.value !== y.value || x.sensitive !== y.sensitive || x.note !== y.note) {
      return false
    }
  }
  return true
}

function checklistItemsEqual(a: ChecklistItem[], b: ChecklistItem[]): boolean {
  if (a.length !== b.length) return false
  for (let i = 0; i < a.length; i++) {
    const x = a[i]!
    const y = b[i]!
    if (x.id !== y.id || x.text !== y.text || x.checked !== y.checked) return false
  }
  return true
}

export function blocksEqual(a: PageBlock[] = [], b: PageBlock[] = []): boolean {
  if (a.length !== b.length) return false
  for (let i = 0; i < a.length; i++) {
    const x = a[i]!
    const y = b[i]!
    if (
      x.id !== y.id ||
      x.kind !== y.kind ||
      x.level !== y.level ||
      x.text !== y.text ||
      x.label !== y.label ||
      x.value !== y.value ||
      x.masked !== y.masked ||
      x.field_kind !== y.field_kind ||
      x.note !== y.note ||
      x.language !== y.language
    ) {
      return false
    }
    if (!checklistItemsEqual(x.checklist_items ?? [], y.checklist_items ?? [])) return false
    if (!kvFieldsEqual(x.kv_rows ?? [], y.kv_rows ?? [])) return false
  }
  return true
}

export function itemContentEqual(a: VaultItem, b: VaultItem): boolean {
  if (
    a.type !== b.type ||
    a.title !== b.title ||
    (a.icon ?? 'file') !== (b.icon ?? 'file') ||
    (a.folder_id ?? null) !== (b.folder_id ?? null) ||
    a.favorite !== b.favorite ||
    (a.deleted_at ?? null) !== (b.deleted_at ?? null) ||
    a.summary !== b.summary ||
    a.note_content !== b.note_content ||
    a.note_format !== b.note_format ||
    a.note_language !== b.note_language
  ) {
    return false
  }
  if (a.tags.length !== b.tags.length || a.tags.some((t, i) => t !== b.tags[i])) return false
  if (!kvFieldsEqual(a.kv_fields, b.kv_fields)) return false
  return blocksEqual(a.blocks ?? [], b.blocks ?? [])
}

export function folderContentEqual(a: VaultFolder, b: VaultFolder): boolean {
  return (
    (a.parent_id ?? null) === (b.parent_id ?? null) &&
    a.name === b.name &&
    a.icon === b.icon &&
    a.sort_order === b.sort_order &&
    (a.deleted_at ?? null) === (b.deleted_at ?? null)
  )
}

export function pushItemHistory(item: VaultItem): void {
  const entry: ItemHistoryEntry = {
    rev: item.rev,
    updated_at: item.updated_at,
    device_id: item.device_id,
    title: item.title,
    icon: item.icon ?? 'file',
    summary: item.summary,
    kv_fields: cloneDoc(item.kv_fields),
    note_content: item.note_content,
    note_format: item.note_format,
    note_language: item.note_language,
    blocks: cloneDoc(item.blocks ?? []),
  }
  item.history = [entry, ...item.history].slice(0, MAX_ITEM_HISTORY)
}

export function buildFolderPath(folderId: string | null, folders: VaultFolder[]): string {
  if (!folderId) return ''
  const map = new Map(folders.map((f) => [f.id, f]))
  const parts: string[] = []
  let cur: string | null = folderId
  let guard = 0
  while (cur && guard++ < 64) {
    const f = map.get(cur)
    if (!f) break
    parts.push(f.name)
    cur = f.parent_id
  }
  return parts.reverse().join(' / ')
}

export function countItemSecrets(item: VaultItem): number {
  let count = 0
  if (Array.isArray(item.blocks) && item.blocks.length > 0) {
    for (const b of item.blocks) {
      if (b.kind === 'secret') count++
      else if (b.kind === 'kv_table') count += b.kv_rows.filter((r) => r.key || r.value).length
    }
    return count
  }
  return item.kv_fields?.filter((f) => f.key || f.value).length ?? 0
}

export function getItemPreviewText(item: VaultItem): string {
  if (item.summary && item.summary.trim()) return item.summary.trim()
  if (Array.isArray(item.blocks)) {
    for (const b of item.blocks) {
      if (b.kind === 'text' && b.text.trim()) return b.text.trim().slice(0, 90)
      if (b.kind === 'heading' && b.text.trim()) return b.text.trim().slice(0, 90)
      if (b.kind === 'secret' && b.label.trim()) {
        return b.masked ? `${b.label}: ••••••` : `${b.label}: ${b.value}`
      }
      if (b.kind === 'kv_table' && b.kv_rows.length > 0) {
        const keys = b.kv_rows.map((r) => r.key).filter(Boolean).slice(0, 3)
        if (keys.length) return keys.join(', ')
      }
      if (b.kind === 'checklist') {
        const done = b.checklist_items.filter((c) => c.checked).length
        return `${done}/${b.checklist_items.length} completed`
      }
    }
  }
  if (item.note_content && item.note_content.trim()) {
    return item.note_content.trim().slice(0, 90)
  }
  return 'Empty page'
}

export function parseDotenv(text: string): KvField[] {
  const fields: KvField[] = []
  for (const rawLine of text.split(/\r?\n/)) {
    let trimmed = rawLine.trim()
    if (!trimmed || trimmed.startsWith('#')) continue
    if (trimmed.startsWith('export ')) trimmed = trimmed.slice(7).trim()
    const eq = trimmed.indexOf('=')
    if (eq <= 0) continue
    const key = trimmed.slice(0, eq).trim()
    let val = trimmed.slice(eq + 1).trim()
    if (
      val.length >= 2 &&
      ((val.startsWith('"') && val.endsWith('"')) || (val.startsWith("'") && val.endsWith("'")))
    ) {
      const quote = val[0]
      val = val.slice(1, -1)
      if (quote === '"') {
        val = val
          .replace(/\\n/g, '\n')
          .replace(/\\r/g, '\r')
          .replace(/\\t/g, '\t')
          .replace(/\\"/g, '"')
          .replace(/\\\\/g, '\\')
      }
    }
    fields.push({ id: generateUuidV4(), key, value: val, sensitive: true, note: '' })
  }
  return fields
}

export function exportDotenv(fields: KvField[]): string {
  const lines: string[] = []
  for (const f of fields) {
    if (!f.key) continue
    const needsQuote = /[\s#"=\\'$]/.test(f.value)
    if (needsQuote) {
      const esc = f.value
        .replace(/\\/g, '\\\\')
        .replace(/"/g, '\\"')
        .replace(/\n/g, '\\n')
        .replace(/\r/g, '\\r')
      lines.push(`${f.key}="${esc}"`)
    } else {
      lines.push(`${f.key}=${f.value}`)
    }
  }
  return lines.join('\n') + (lines.length ? '\n' : '')
}
