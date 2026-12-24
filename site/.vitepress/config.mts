import { defineConfig } from 'vitepress'

export default defineConfig({
  base: '/henyali/',
  title: 'Henyali',
  description:
    'Henyali (হেঁয়ালি) — Zero-knowledge native C++20 encrypted workspace & secrets vault backed up directly to your own Google Drive.',
  lang: 'en-US',
  cleanUrls: true,
  lastUpdated: true,

  head: [
    ['link', { rel: 'icon', type: 'image/svg+xml', href: '/henyali/logo.svg' }],
    ['meta', { name: 'theme-color', content: '#111317' }],
    ['meta', { property: 'og:title', content: 'Henyali (হেঁয়ালি) — Zero-Knowledge Encrypted Vault' }],
    [
      'meta',
      {
        property: 'og:description',
        content:
          'Native C++20 (~820 KB) Notion-calm encrypted workspace for API keys, credentials & private notes — zero Electron, zero subscription, synced to your own Google Drive.',
      },
    ],
  ],

  themeConfig: {
    logo: '/logo.svg',
    siteTitle: 'Henyali · হেঁয়ালি',

    nav: [
      { text: 'Guide', link: '/guide/getting-started' },
      { text: 'Self-Hosting', link: '/guide/self-hosting' },
      { text: 'Security', link: '/guide/recovery-and-security' },
      { text: 'Privacy', link: '/privacy' },
      { text: 'Beta v0.2.0', link: 'https://github.com/madlybong/henyali/releases' },
      { text: 'Buy a Beer', link: 'https://github.com/sponsors/madlybong' },
    ],

    sidebar: [
      {
        text: 'User Guide',
        items: [
          { text: 'Getting Started (Beta)', link: '/guide/getting-started' },
          { text: 'Everyday Workspace', link: '/guide/everyday-workspace' },
          { text: 'Sync & Google Drive Backup', link: '/guide/sync-and-backup' },
          { text: 'Tray, Hotkeys & Notifications', link: '/guide/desktop-power-features' },
          { text: 'Recovery & Security', link: '/guide/recovery-and-security' },
        ],
      },
      {
        text: 'Self-Hosting & Teams',
        items: [
          { text: 'Self-Host for Free', link: '/guide/self-hosting' },
        ],
      },
      {
        text: 'Policies',
        items: [
          { text: 'Privacy Policy', link: '/privacy' },
          { text: 'Terms of Service', link: '/terms' },
        ],
      },
    ],

    search: {
      provider: 'local',
    },

    socialLinks: [
      { icon: 'github', link: 'https://github.com/madlybong/henyali' },
    ],

    editLink: {
      pattern: 'https://github.com/madlybong/henyali/edit/main/site/:path',
      text: 'Edit this page on GitHub',
    },

    footer: {
      message:
        'Released under the <a href="https://github.com/madlybong/henyali/blob/main/LICENSE">Apache-2.0 License</a> &middot; Strictly Open-Source Beta &middot; <a href="https://github.com/sponsors/madlybong">Buy me a beer</a>',
      copyright: 'Henyali (হেঁয়ালি) — Zero-knowledge encrypted workspace',
    },
  },
})
