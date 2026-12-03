import DefaultTheme from 'vitepress/theme'
import type { Theme } from 'vitepress'
import Layout from './Layout.vue'
import Landing from './Landing.vue'
import Worksheet from './Worksheet.vue'
import SpreadsheetDiagram from './SpreadsheetDiagram.vue'
import SourceListings from './SourceListings.vue'
import BookExercise from './BookExercise.vue'
import GlossaryTerm from './GlossaryTerm.vue'
import './fonts.css'
import './style.css'

export default {
  extends: DefaultTheme,
  Layout,
  enhanceApp({ app }) {
    app.component('Landing', Landing)
    app.component('Worksheet', Worksheet)
    app.component('SpreadsheetDiagram', SpreadsheetDiagram)
    app.component('SourceListings', SourceListings)
    app.component('BookExercise', BookExercise)
    app.component('GlossaryTerm', GlossaryTerm)
  },
} satisfies Theme
