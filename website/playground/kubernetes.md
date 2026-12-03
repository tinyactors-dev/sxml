---
title: What failed in Kubernetes CI?
aside: false
sidebar: false
description: Compare real JUnit reports from Kubernetes and query test failures, skips, and timing changes in your browser.
---

<script setup>
import KubernetesPlayground from '../.vitepress/theme/KubernetesPlayground.vue'
</script>

<div class="ci-page">

[← Playground](/playground/)

# What failed in Kubernetes CI?

A Kubernetes end-to-end job failed a ResourceQuota test. Did the failure persist? Start with **New failures**, then choose **Did it recur?** to see how that test behaved in the other reports. Each run links to its original JUnit XML and the full CI record.

Choose **Run–test graph** to see which runs connect to the two tests that failed at least once. Red connections mark the failures. **Pass counts by run** plots the number of passing tests in each report.

</div>

<KubernetesPlayground />

## Ask a different question

Start with **Discover the data** to see which elements and attributes are available across the sample. Copy a path into the editor and select **Run query**. For example, `/ci/run/case[@status = "failed"]` selects the failed cases across all twelve reports. The `@` selects an attribute, and the brackets filter the cases by its value.

Pick a baseline and a run from the history, then edit the query. The two selected IDs are available as `$baseline` and `$run`. In the input XML, `/ci/run` contains the sampled runs, and each `case` points to a test in `/ci/tests/test`.

Try changing `25` in **Largest slowdowns** to include more tests, or edit the timing query to sort by duration before the change. To see the report data the query works with, start from **Inspect the XML**. **Summarize for an agent** produces a copyable Markdown handoff.

The sample uses twelve selected reports from the same public Kubernetes job. It retains the outcomes and durations of named tests, including their skip status. It groups test names in a shared catalog and leaves out suite setup and teardown entries. The excerpts are shortened and cluster addresses are masked. The raw report links let you inspect the original records. An absent case and a run without a report are separate from a test that recorded a failure.

[Dataset and reproduction steps](/playground/kubernetes-data) · [Kubernetes CI job history](https://prow.k8s.io/view/gs/kubernetes-ci-logs/logs/ci-kubernetes-e2e-gci-gce) · [Query guide](/reference/xquery) · [Draw this data with SVG](/playground/visualize)

<style>
.VPDoc:has(.ci-page) > .container { max-width: 1220px !important; }
.VPDoc:has(.ci-page) > .container > .content { width: 100%; max-width: 1170px !important; }
.ci-page { max-width: 49rem; }
.ci-page h1 { font-family: Newsreader, Georgia, serif; font-size: clamp(2.4rem, 5vw, 4rem); font-weight: 450; line-height: .96; letter-spacing: -.042em; }
.ci-page p { color: var(--fg-2); line-height: 1.55; }
</style>
