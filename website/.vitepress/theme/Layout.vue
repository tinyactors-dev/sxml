<script setup lang="ts">
import { useData } from 'vitepress'
import DefaultTheme from 'vitepress/theme'

const { frontmatter } = useData()
</script>

<template>
  <DefaultTheme.Layout>
    <template #aside-outline-before>
      <div v-if="frontmatter.sourceListings" id="book-source-tree"></div>
    </template>
  </DefaultTheme.Layout>
</template>
