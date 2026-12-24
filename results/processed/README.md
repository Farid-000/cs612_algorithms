# Processed benchmark summaries

`scripts/summarize_results.py` writes one directory per run:

```
results/processed/<run_id>/benchmark_summary.csv
results/processed/<run_id>/benchmark_summary.md
results/processed/<run_id>/summary_manifest.json
```

Statistics are computed from successful measured runs only. Timeouts and errors are counted separately and are never treated as zero runtime or zero cost.
