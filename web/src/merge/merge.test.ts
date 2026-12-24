import { mkdirSync, writeFileSync } from 'node:fs'
import { resolve } from 'node:path'
import { describe, expect, it } from 'vitest'
import { createEmptyDocument, exportDotenv, parseDotenv, type VaultDocument } from '@/model/vaultDocument'
import { threeWayMerge } from './threeWayMerge'

const MERGE_VECTORS_PATH = resolve(__dirname, '../../../tests/vectors/merge_vectors.json')

describe('Dotenv & Deterministic 3-Way Merge', () => {
  it('round-trips dotenv import/export', () => {
    const raw = '# header\nexport HOST=db.local\nPASS="p@ss\\nword"\nTOKEN=\'abc$123\'\n'
    const parsed = parseDotenv(raw)
    expect(parsed.length).toBe(3)
    expect(parsed[1]?.value).toBe('p@ss\nword')
    expect(parsed[2]?.value).toBe('abc$123')
    const exported = exportDotenv(parsed)
    const reparsed = parseDotenv(exported)
    expect(reparsed[1]?.value).toBe('p@ss\nword')
    expect(reparsed[2]?.value).toBe('abc$123')
  })

  it('merges disjoint edits, breaks folder cycles, and creates deterministic conflict copies', () => {
    const base: VaultDocument = createEmptyDocument('v1', 'dev-a')
    base.updated_at = '2026-01-01T00:00:00.000Z'
    base.folders = [
      { id: 'fa', parent_id: null, name: 'A', icon: 'folder', sort_order: 0, updated_at: '2026-01-01T00:00:00.000Z', deleted_at: null },
      { id: 'fb', parent_id: null, name: 'B', icon: 'folder', sort_order: 1, updated_at: '2026-01-01T00:00:00.000Z', deleted_at: null },
    ]
    base.items = [
      {
        id: 'item-1',
        type: 'note',
        title: 'Runbook',
        folder_id: 'fa',
        tags: ['ops'],
        favorite: false,
        created_at: '2026-01-01T00:00:00.000Z',
        updated_at: '2026-01-01T00:00:00.000Z',
        rev: 1,
        device_id: 'dev-a',
        deleted_at: null,
        summary: '',
        kv_fields: [],
        note_content: 'v1',
        note_format: 'markdown',
        note_language: 'markdown',
        history: [],
      },
    ]

    const local: VaultDocument = JSON.parse(JSON.stringify(base))
    const remote: VaultDocument = JSON.parse(JSON.stringify(base))

    local.revision = 2
    local.folders[0]!.parent_id = 'fb'
    local.folders[0]!.updated_at = '2026-01-02T10:00:00.000Z'
    local.items[0]!.note_content = 'local-edit'
    local.items[0]!.updated_at = '2026-01-02T10:00:00.000Z'
    local.items[0]!.device_id = 'win-1'
    local.items[0]!.rev = 2

    remote.revision = 2
    remote.folders[1]!.parent_id = 'fa'
    remote.folders[1]!.updated_at = '2026-01-02T11:00:00.000Z'
    remote.items[0]!.note_content = 'remote-edit'
    remote.items[0]!.updated_at = '2026-01-02T11:00:00.000Z'
    remote.items[0]!.device_id = 'web-1'
    remote.items[0]!.rev = 2

    const res = threeWayMerge(base, local, remote)
    expect(res.conflictItemIds).toEqual(['item-1-conflict-win-1-2'])
    expect(res.merged.items.length).toBe(2)

    const fa = res.merged.folders.find((f) => f.id === 'fa')!
    const fb = res.merged.folders.find((f) => f.id === 'fb')!
    expect(fa.parent_id === 'fb' && fb.parent_id === 'fa').toBe(false)

    // Write golden merge vector for C++ Catch2 parity check
    mkdirSync(resolve(__dirname, '../../../tests/vectors'), { recursive: true })
    const vectors = {
      cases: [
        {
          name: 'concurrent_edit_and_folder_cycle',
          base,
          local,
          remote,
          expected_conflict_ids: res.conflictItemIds,
          expected_item_count: res.merged.items.length,
          expected_folder_count: res.merged.folders.length,
        },
      ],
    }
    writeFileSync(MERGE_VECTORS_PATH, JSON.stringify(vectors, null, 2))
  })
})
