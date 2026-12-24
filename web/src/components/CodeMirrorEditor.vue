<script setup lang="ts">
import { onBeforeUnmount, onMounted, ref, watch } from 'vue'
import { EditorState } from '@codemirror/state'
import { EditorView, lineNumbers, highlightActiveLine } from '@codemirror/view'
import { markdown } from '@codemirror/lang-markdown'
import { json } from '@codemirror/lang-json'
import { yaml } from '@codemirror/lang-yaml'
import { oneDark } from '@codemirror/theme-one-dark'

const props = defineProps<{
  modelValue: string
  language: string
  isDark: boolean
}>()

const emit = defineEmits<{
  (e: 'update:modelValue', value: string): void
}>()

const host = ref<HTMLElement | null>(null)
let view: EditorView | null = null
let suppressing = false

function langExtension(lang: string) {
  if (lang === 'json') return json()
  if (lang === 'yaml' || lang === 'yml') return yaml()
  return markdown()
}

function buildEditor(): void {
  if (!host.value) return
  if (view) {
    view.destroy()
    view = null
  }
  const extensions = [
    lineNumbers(),
    highlightActiveLine(),
    langExtension(props.language),
    EditorView.lineWrapping,
    EditorView.updateListener.of((update) => {
      if (update.docChanged && !suppressing) {
        emit('update:modelValue', update.state.doc.toString())
      }
    }),
    EditorView.theme({
      '&': { height: '100%', fontSize: '13px', fontFamily: 'var(--font-mono)' },
      '.cm-scroller': { overflow: 'auto' },
      '.cm-content': { padding: '12px 0' },
    }),
  ]
  if (props.isDark) extensions.push(oneDark)

  view = new EditorView({
    state: EditorState.create({ doc: props.modelValue, extensions }),
    parent: host.value,
  })
}

watch(
  () => props.modelValue,
  (next) => {
    if (!view) return
    const cur = view.state.doc.toString()
    if (cur === next) return
    suppressing = true
    view.dispatch({ changes: { from: 0, to: cur.length, insert: next } })
    suppressing = false
  },
)

watch(() => [props.language, props.isDark], () => buildEditor())

onMounted(() => buildEditor())
onBeforeUnmount(() => {
  view?.destroy()
  view = null
})
</script>

<template>
  <div ref="host" class="h-full w-full overflow-hidden rounded-lg border border-border-subtle bg-bg-elevated" />
</template>
