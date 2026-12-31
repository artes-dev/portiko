# Desktop benchmark results

Portiko 0.1.0 and Dolphin 26.12.0 on CachyOS, 2026-12-31. Each task ran 12 times per app. Lower times are better.

The first number is the median time in milliseconds. The range in parentheses covers the middle 50% of runs (25th to 75th percentile). The last column counts paired rounds where Portiko took less time.

## Filenames visible

| Task | Portiko (ms) | Dolphin (ms) | Portiko wins |
| --- | ---: | ---: | ---: |
| Launch with 100 files | 87.9 (85.8–91.4) | 173.4 (170.2–178.8) | 12/12 |
| Launch with 10,000 files | 103.0 (99.3–105.6) | 302.1 (298.2–309.0) | 12/12 |
| Enter folder · 10,000 files | 22.1 (21.2–23.3) | 133.7 (130.9–135.7) | 12/12 |
| Back to 100 files | 5.9 (5.8–6.0) | 12.4 (12.1–13.3) | 12/12 |
| Forward to 10,000 files | 20.8 (20.0–21.2) | 108.2 (106.3–110.5) | 12/12 |
| Filter to 100 matches | 7.9 (7.3–8.3) | 15.8 (15.5–16.4) | 12/12 |
| Clear the filter | 8.0 (7.9–8.4) | 101.1 (99.5–105.8) | 12/12 |
| Show 200 hidden files | 38.1 (33.7–38.6) | 28.6 (25.5–29.0) | 2/12 |
| Hide them again | 31.3 (29.8–33.8) | 104.5 (102.6–110.4) | 12/12 |
| Reverse name sort | 17.2 (13.3–20.9) | 12.3 (11.7–12.9) | 3/12 |

## Filenames and item count visible

| Task | Portiko (ms) | Dolphin (ms) | Portiko wins |
| --- | ---: | ---: | ---: |
| Launch with 100 files | 88.0 (85.8–91.4) | 228.2 (222.9–233.9) | 12/12 |
| Launch with 10,000 files | 103.0 (99.3–105.7) | 356.0 (352.6–363.9) | 12/12 |
| Enter folder · 10,000 files | 22.1 (21.2–23.4) | 186.4 (184.8–190.9) | 12/12 |
| Back to 100 files | 5.9 (5.8–6.1) | 63.0 (62.2–65.4) | 12/12 |
| Forward to 10,000 files | 20.8 (20.1–21.2) | 160.9 (158.6–163.3) | 12/12 |
| Filter to 100 matches | 7.9 (7.4–8.4) | 379.0 (349.0–381.9) | 12/12 |
| Clear the filter | 8.0 (7.9–8.4) | 457.9 (446.8–467.6) | 12/12 |
| Show 200 hidden files | 38.2 (33.8–38.7) | 385.3 (384.0–387.4) | 12/12 |
| Hide them again | 31.4 (29.8–33.9) | 464.7 (461.6–467.3) | 12/12 |
| Reverse name sort | 17.3 (13.4–20.9) | 12.4 (11.7–12.9) | 3/12 |

[Raw samples](samples.csv) · [Test environment](environment.json)
