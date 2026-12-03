---
title: Review a TypeScript migration
aside: false
sidebar: false
description: See which TypeScript calls a migration would change, inspect the evidence, and review the diff.
---

<script setup>
import MigrationPlayground from '../.vitepress/theme/MigrationPlayground.vue'
</script>

<div class="migration-page">

[← Playground](/playground/)

# Review a TypeScript migration

The telemetry library renamed `track()` to `record()`. Find the calls that use that library, then review the proposed edits before applying them anywhere.

The sample includes a renamed import, a function parameter with the same name as that import, and a string that looks like a call. Run the migration, then select a call site to see why it changes or stays.

</div>

<MigrationPlayground />

## From source to diff

Tree-sitter gives SXML an XML syntax tree. The TypeScript checker supplies evidence about which declaration each receiver refers to. XQuery combines those two inputs to make an XML change plan. Each proposed edit records the source position, the reason it matched, and the replacement. The diff applies those edits to a copy of the input.

This example handles direct calls of the form `name.track()` where `name` is a namespace import from the sample telemetry package. Edit the sample files to try a different import alias or introduce a shadowing declaration. The three example checks use the original project.

[Tree-sitter reference](/reference/tree-sitter/parse) · [XQuery guide](/reference/xquery)

<style>
.VPDoc:has(.migration-page) > .container { max-width: 1220px !important; }
.VPDoc:has(.migration-page) > .container > .content { width: 100%; max-width: 1170px !important; }
.migration-page { max-width: 46rem; }
.migration-page h1 { font-family: Newsreader, Georgia, serif; font-size: clamp(2.5rem, 6vw, 4.65rem); font-weight: 450; line-height: .96; letter-spacing: -.042em; }
.migration-page p { color: var(--fg-2); line-height: 1.55; }
</style>
