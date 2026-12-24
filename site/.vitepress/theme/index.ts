import type { Theme } from 'vitepress'
import DefaultTheme from 'vitepress/theme'
import '@fontsource-variable/geist'
import '@fontsource-variable/jetbrains-mono'
import './custom.css'
import Layout from './Layout.vue'
import LandingPage from './components/LandingPage.vue'
import HeroWorkspaceDemo from './components/HeroWorkspaceDemo.vue'
import CryptoEnvelopeExplorer from './components/CryptoEnvelopeExplorer.vue'
import SyncStateDemo from './components/SyncStateDemo.vue'

export default {
  extends: DefaultTheme,
  Layout,
  enhanceApp({ app }) {
    app.component('LandingPage', LandingPage)
    app.component('HeroWorkspaceDemo', HeroWorkspaceDemo)
    app.component('CryptoEnvelopeExplorer', CryptoEnvelopeExplorer)
    app.component('SyncStateDemo', SyncStateDemo)
  },
} satisfies Theme
