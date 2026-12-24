<script setup lang="ts">
import DefaultTheme from 'vitepress/theme'
import { IconBeer, IconArrowUpRight } from '@tabler/icons-vue'

const { Layout } = DefaultTheme
</script>

<template>
  <Layout>
    <template #aside-outline-after>
      <a
        href="https://github.com/sponsors/madlybong"
        target="_blank"
        rel="noopener noreferrer"
        class="hy-sidebar-sponsor"
      >
        <span class="hy-sidebar-sponsor__icon" aria-hidden="true">
          <IconBeer :size="16" :stroke="1.75" />
        </span>
        <span class="hy-sidebar-sponsor__body">
          <span class="hy-sidebar-sponsor__title">
            Buy me a beer
            <IconArrowUpRight :size="13" :stroke="1.75" />
          </span>
          <span class="hy-sidebar-sponsor__desc">Help fund code-signing &amp; macOS builds.</span>
        </span>
      </a>
    </template>
  </Layout>
</template>
