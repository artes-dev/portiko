# Portiko before and after optimization

Portiko `1cca520` compared with `62c25c2` on CachyOS, 2026-12-31. Each task ran 12 times per app. Lower times are better.

The first number is the median time in milliseconds. The range in parentheses covers the middle 50% of runs (25th to 75th percentile). The last column counts paired rounds where Portiko took less time.

Each percentage is the reduction in median latency relative to the previous build, calculated before rounding. The builds took turns going first on the same files. The two milestones are measured within each run.

## Filenames visible

| Task | Portiko (ms) | Previous (ms) | Reduction | Portiko wins |
| --- | ---: | ---: | ---: | ---: |
| Launch with 100 files | 73.7 (70.5–75.5) | 91.8 (88.9–95.5) | 19.7% | 12/12 |
| Launch with 10,000 files | 80.9 (79.7–85.0) | 106.7 (101.5–111.5) | 24.2% | 12/12 |
| Enter folder · 10,000 files | 14.9 (14.0–16.7) | 23.5 (22.9–24.1) | 36.7% | 12/12 |
| Back to 100 files | 4.7 (4.6–5.6) | 5.8 (5.6–6.0) | 18.2% | 10/12 |
| Forward to 10,000 files | 15.6 (14.0–16.3) | 22.2 (21.2–22.4) | 29.7% | 12/12 |
| Filter to 100 matches | 4.9 (4.7–5.8) | 8.0 (7.4–8.7) | 38.0% | 12/12 |
| Clear the filter | 3.5 (3.5–3.7) | 8.3 (7.9–8.9) | 57.3% | 12/12 |
| Show 200 hidden files | 3.7 (3.1–3.9) | 35.4 (30.2–37.4) | 89.6% | 12/12 |
| Hide them again | 3.6 (3.5–3.8) | 34.9 (30.1–35.7) | 89.6% | 12/12 |
| Reverse name sort | 6.2 (5.9–6.8) | 20.9 (13.4–21.6) | 70.4% | 12/12 |

## Filenames and item count visible

| Task | Portiko (ms) | Previous (ms) | Reduction | Portiko wins |
| --- | ---: | ---: | ---: | ---: |
| Launch with 100 files | 73.7 (70.5–75.6) | 91.8 (88.9–95.6) | 19.7% | 12/12 |
| Launch with 10,000 files | 80.9 (79.7–85.1) | 106.8 (101.5–111.6) | 24.2% | 12/12 |
| Enter folder · 10,000 files | 14.9 (14.0–16.8) | 23.6 (23.0–24.2) | 36.6% | 12/12 |
| Back to 100 files | 4.8 (4.6–5.7) | 5.8 (5.7–6.1) | 17.5% | 10/12 |
| Forward to 10,000 files | 15.6 (14.0–16.5) | 22.2 (21.2–22.4) | 29.6% | 12/12 |
| Filter to 100 matches | 5.0 (4.8–5.9) | 8.0 (7.5–8.7) | 37.7% | 12/12 |
| Clear the filter | 3.6 (3.5–3.8) | 8.3 (7.9–9.0) | 56.9% | 12/12 |
| Show 200 hidden files | 3.7 (3.2–4.0) | 35.5 (30.3–37.4) | 89.6% | 12/12 |
| Hide them again | 3.7 (3.5–3.8) | 34.9 (30.1–35.8) | 89.5% | 12/12 |
| Reverse name sort | 6.2 (5.9–6.8) | 21.0 (13.5–21.7) | 70.2% | 12/12 |

[Raw samples](samples.csv) · [Test environment](environment.json)
