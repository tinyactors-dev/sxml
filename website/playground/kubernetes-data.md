---
title: Kubernetes CI dataset
---

# Kubernetes CI dataset

The playground uses twelve selected runs of Kubernetes’ `ci-kubernetes-e2e-gci-gce` job. The list picks two windows around actual failures and has a gap between them. The playground shows the runs in the sample, so its counts describe those reports.

- [Sampled run IDs](https://github.com/tinyactors-dev/sxml/blob/main/website/playground/kubernetes-runs.txt)
- [Kubernetes job history](https://prow.k8s.io/view/gs/kubernetes-ci-logs/logs/ci-kubernetes-e2e-gci-gce)
- [Download the playground XML](/playground/kubernetes-ci.xml)

Each upstream run has a `finished.json` metadata file. The report used here is `artifacts/junit_01.xml`. For example, the first failure in the sample came from [run 2115311265822806016](https://prow.k8s.io/view/gs/kubernetes-ci-logs/logs/ci-kubernetes-e2e-gci-gce/2115311265822806016).

## Rebuild the sample

Run these commands from the repository root with `sxml` on your PATH. The source job stores its reports as public Google Cloud Storage objects, subject to the upstream project's retention period.

```sh
ci_input=$(mktemp -d)
ci_origin=https://storage.googleapis.com/kubernetes-ci-logs/logs/ci-kubernetes-e2e-gci-gce
while read -r run; do
  mkdir -p "$ci_input/$run"
  curl -fsS "$ci_origin/$run/finished.json" -o "$ci_input/$run/finished.json" || exit
  curl -fsS "$ci_origin/$run/artifacts/junit_01.xml" -o "$ci_input/$run/junit_01.xml" || exit
done < website/playground/kubernetes-runs.txt

sxml xquery --param=input="file://$ci_input" \
  --param=runs="file://$PWD/website/playground/kubernetes-runs.txt" \
  website/playground/kubernetes-reports.xq > "$ci_input/kubernetes-ci.xml"
sxml xquery --context-item="$ci_input/kubernetes-ci.xml" \
  website/playground/kubernetes-summary.xq > "$ci_input/kubernetes-ci-runs.json"
```

The report projection keeps named Ginkgo tests, which start with `[It]`, along with status, duration, and a bounded failure excerpt. It joins them by the original class and test name. Setup and teardown entries can repeat in the same report. They are outside the named-test comparison. The script masks cluster addresses in the excerpts and stops if a named test has a duplicate key within one run.

[Open the playground](/playground/kubernetes)
