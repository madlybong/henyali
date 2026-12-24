import { defineConfig } from 'vitepress'

export default defineConfig({
  base: '/henyali/',
  title: 'Henyali',
  description:
    'Henyali (হেঁয়ালি): Open-source zero-knowledge encrypted workspace. Native 945 KB Windows C++20 app encrypted with AES-256-GCM and Argon2id, backed up directly to your Google Drive.',
  lang: 'en-US',
  cleanUrls: true,
  lastUpdated: true,
  appearance: 'dark',

  head: [
    ['link', { rel: 'icon', type: 'image/svg+xml', href: '/henyali/logo.svg' }],
    ['meta', { name: 'theme-color', content: '#0a0a0c' }],
    ['meta', { property: 'og:type', content: 'website' }],
    ['meta', { property: 'og:title', content: 'Henyali (হেঁয়ালি): Private by architecture.' }],
    [
      'meta',
      {
        property: 'og:description',
        content:
          'Native 945 KB Windows C++20 vault for API keys, credentials, and private notes. Encrypted locally with AES-256-GCM and Argon2id, backed up directly to your Google Drive appDataFolder.',
      },
    ],
  ],

  themeConfig: {
    logo: '/logo.svg',
    siteTitle: 'Henyali',

    nav: [
      { text: 'Guide', link: '/guide/getting-started', activeMatch: '^/guide/' },
      { text: 'Download', link: '/download' },
      { text: 'Self-Host', link: '/guide/self-hosting' },
      { text: 'Security', link: '/architecture' },
      { text: 'FAQ', link: '/faq' },
      { text: 'Sponsor', link: 'https://github.com/sponsors/madlybong' },
    ],

    sidebar: [
      {
        text: 'Start Here',
        items: [
          { text: 'Download (Beta)', link: '/download' },
          { text: 'Getting Started', link: '/guide/getting-started' },
          { text: 'FAQ', link: '/faq' },
        ],
      },
      {
        text: 'Using Henyali',
        items: [
          { text: 'Everyday Workspace', link: '/guide/everyday-workspace' },
          { text: 'Sync & Google Drive', link: '/guide/sync-and-backup' },
          { text: 'Tray, Hotkeys & Alerts', link: '/guide/desktop-power-features' },
          { text: 'Recovery & Security', link: '/guide/recovery-and-security' },
        ],
      },
      {
        text: 'Engineering & Self-Hosting',
        items: [
          { text: 'Architecture & Crypto', link: '/architecture' },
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
        'Open source under <a href="https://github.com/madlybong/henyali/blob/main/LICENSE">Apache-2.0</a> | Public Beta v0.2.0-beta.1 | <a href="https://github.com/sponsors/madlybong">Sponsor on GitHub</a>',
      copyright: 'Henyali (হেঁয়ালি). Zero trackers, zero telemetry.',
    },
  },
})
