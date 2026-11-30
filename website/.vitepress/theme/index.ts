import DefaultTheme from 'vitepress/theme'
import type { Theme } from 'vitepress'
import Layout from './Layout.vue'
import Landing from './Landing.vue'
import Worksheet from './Worksheet.vue'
import SourceListings from './SourceListings.vue'
import './fonts.css'
import './style.css'

export default {
  extends: DefaultTheme,
  Layout,
  enhanceApp({ app }) {
    app.component('Landing', Landing)
    app.component('Worksheet', Worksheet)
    app.component('SourceListings', SourceListings)
  },
} satisfies Theme
