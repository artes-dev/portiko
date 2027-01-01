# Desktop benchmark results

Portiko 0.1.0 and Dolphin 26.12.0 on CachyOS, 2026-12-31. Each task ran 12 times per app. Lower times are better.

The first number is the median time in milliseconds. The range in parentheses covers the middle 50% of runs (25th to 75th percentile). The last column counts paired rounds where Portiko took less time.

Time saved is the reduction in median latency relative to Dolphin, calculated before rounding. Dolphin can update its status bar after its filenames appear. Both milestones use the same trials.

## Filenames visible

| Task | Portiko (ms) | Dolphin (ms) | Reduction | Portiko wins |
| --- | ---: | ---: | ---: | ---: |
| Launch with 100 files | 75.4 (72.8–79.1) | 180.6 (173.5–183.2) | 58.2% | 12/12 |
| Launch with 10,000 files | 83.3 (79.9–90.2) | 316.2 (298.1–328.1) | 73.6% | 12/12 |
| Enter folder · 10,000 files | 15.8 (14.8–17.4) | 136.6 (132.7–140.0) | 88.4% | 12/12 |
| Back to 100 files | 5.0 (4.7–5.3) | 13.5 (13.0–14.0) | 63.2% | 12/12 |
| Forward to 10,000 files | 14.7 (14.1–15.6) | 110.0 (109.0–112.2) | 86.6% | 12/12 |
| Filter to 100 matches | 5.8 (5.0–6.4) | 17.1 (16.5–19.0) | 66.0% | 12/12 |
| Clear the filter | 3.5 (3.4–3.6) | 104.1 (99.7–105.8) | 96.7% | 12/12 |
| Show 200 hidden files | 3.7 (3.7–3.9) | 26.2 (23.2–31.3) | 85.8% | 12/12 |
| Hide them again | 3.5 (3.5–4.0) | 105.5 (101.8–108.2) | 96.6% | 12/12 |
| Reverse name sort | 6.2 (5.9–7.2) | 13.9 (12.6–14.3) | 55.0% | 12/12 |

## Filenames and item count visible

| Task | Portiko (ms) | Dolphin (ms) | Reduction | Portiko wins |
| --- | ---: | ---: | ---: | ---: |
| Launch with 100 files | 75.5 (72.8–79.2) | 233.1 (227.5–237.1) | 67.6% | 12/12 |
| Launch with 10,000 files | 83.4 (79.9–90.3) | 368.3 (350.4–382.5) | 77.4% | 12/12 |
| Enter folder · 10,000 files | 15.9 (14.8–17.4) | 189.6 (187.5–194.4) | 91.6% | 12/12 |
| Back to 100 files | 5.0 (4.8–5.4) | 67.1 (64.1–67.6) | 92.5% | 12/12 |
| Forward to 10,000 files | 14.8 (14.1–15.7) | 163.7 (162.4–167.1) | 91.0% | 12/12 |
| Filter to 100 matches | 5.8 (5.0–6.5) | 354.6 (348.9–365.5) | 98.4% | 12/12 |
| Clear the filter | 3.5 (3.5–3.7) | 448.2 (442.8–451.3) | 99.2% | 12/12 |
| Show 200 hidden files | 3.8 (3.7–3.9) | 385.5 (384.0–389.1) | 99.0% | 12/12 |
| Hide them again | 3.6 (3.6–4.0) | 459.4 (453.2–463.2) | 99.2% | 12/12 |
| Reverse name sort | 6.3 (5.9–7.3) | 13.9 (12.6–14.4) | 54.8% | 12/12 |

[Raw samples](samples.csv) · [Test environment](environment.json)
