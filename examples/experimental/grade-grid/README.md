# Sparse grade book

Beads `cljn-qt-cpl.5`.

## Question

The grade book has 2,000 students × 1,000 assignments but only 8,000 scores, shown through a small viewport. Which computation policy keeps derived averages cheap: full recomputation, eager incremental, or demand-driven pull?

## Run

```sh
devenv shell
examples/experimental/grade-grid/run reactive.grid     # page through averages; Rescore edits one score
examples/experimental/grade-grid/run checks            # offscreen
for p in full eager pull; do GRADE_POLICY=$p examples/experimental/grade-grid/run bench.grades; done
```

## Result

The engine keeps membership indices on both axes. Derived nodes share rounded, clamped grades, and pass/fail averages stop reading weights. The check compares every output to a fresh memoized traversal after score, weight and mode edits, deletions and inserts (including id reuse). A rounding-only edit re-evaluates one grade and verifies three downstream nodes without running them.

Nine sparse edits to one student, each followed by demands for 16 students and 16 columns (warmed, cost knob 32). Each policy ran in a fresh process:

| Policy | Median ms (Q1–Q3) | Evaluations / verifications | Retained values / edges | Peak RSS KiB |
|---|---:|---:|---:|---:|
| full | 116.7 (115.6–123.5) | 135009 / 0 | 15001 / 0 | 451808 |
| eager | 4.22 (4.14–4.46) | 25 / 29 | 15001 / 53001 | 464756 |
| pull | 0.18 (0.11–0.18) | 25 / 20 | 198 / 620 | 419348 |

Over an edit and a page change, Qt asked for five display-role values.

## Decision

At this scale, full recomputation is far outside both incremental policies. Pull also retains far fewer values and skips the unobserved histogram.

## Limits

This is not a paint-throughput benchmark. Peak RSS includes runtime and compiler. Nothing here shows that historical caching, parallelism or native lowering would help.
