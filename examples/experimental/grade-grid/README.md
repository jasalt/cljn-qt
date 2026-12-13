# Sparse grade book (cljn-qt-cpl.5)

Inside `devenv shell`, use `examples/experimental/grade-grid/run reactive.grid` to page through student averages and compare the first 16 assignment means. Rescore toggles the first visible student's score on one assignment. `run checks` exercises the three computation policies and reads both projections through Qt after an edit and page change.

The workload has 2,000 students × 1,000 assignments but only 8,000 scores. It maintains membership indices on both axes. Derived nodes share rounded, clamped grades; pass/fail averages stop reading assignment weights. The cost knob increases arithmetic per average without changing results. The engine check compares every output to a fresh memoized traversal after score, weight and mode edits, deletions, and insertion (including assignment-id reuse). A rounding-only edit reevaluates one grade and verifies three downstream nodes without running their formulas.

## Measurement

In the devenv shell, run each policy in a fresh JIT process:

```sh
for p in full eager pull; do GRADE_POLICY=$p examples/experimental/grade-grid/run bench.grades; done
```

Nine sparse edits to student 0, each followed by demands for 16 students and 16 columns; warmed viewport, cost 32. Counts exclude startup. Peak RSS includes runtime, compiler and startup, not just live data. Cache cardinalities complement it.

| policy | edit + demands ms, Q1 / median / Q3 | evaluations / verifications | retained values / dependency edges | process peak KiB |
|---|---:|---:|---:|---:|
| full | 115.62 / 116.74 / 123.48 | 135009 / 0 | 15001 / 0 | 451808 |
| eager | 4.14 / 4.22 / 4.46 | 25 / 29 | 15001 / 53001 | 464756 |
| pull | 0.11 / 0.18 / 0.18 | 25 / 20 | 198 / 620 | 419348 |

Qt reads were measured separately: the offscreen check observed five display-role requests across two row/column pairs and the first student on the next page. This isn't a paint-throughput benchmark. At this scale full recomputation is outside the incremental policies' timing ranges. For this viewport, pull retains fewer values and avoids verifying the unobserved histogram. These runs do not establish that historical caching, parallelism or native lowering would help.
