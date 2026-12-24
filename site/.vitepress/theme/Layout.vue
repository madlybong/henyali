<script setup lang="ts">
import DefaultTheme from 'vitepress/theme'
import { IconHeart, IconArrowUpRight } from '@tabler/icons-vue'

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
          <IconHeart :size="15" :stroke="1.75" />
        </span>
        <span class="hy-sidebar-sponsor__body">
          <span class="hy-sidebar-sponsor__title">
            Sponsor Henyali
            <IconArrowUpRight :size="13" :stroke="1.75" />
          </span>
          <span class="hy-sidebar-sponsor__desc">Support Windows code-signing and macOS builds.</span>
        </span>
      </a>
    </template>
  </Layout>
</template>
