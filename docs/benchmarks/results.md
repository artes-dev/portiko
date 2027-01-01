# Desktop benchmark results

Portiko 0.3.0 and Dolphin 26.12.0 on CachyOS, 2027-01-01. Each task ran 20 times per app. Lower times are better.

The first number is the median time in milliseconds. The range in parentheses covers the middle 50% of runs (25th to 75th percentile). The last column counts paired rounds where Portiko took less time.

Time saved is the reduction in median latency relative to Dolphin, calculated before rounding. Dolphin can update its status bar after its filenames appear. Both milestones use the same trials.

## Filenames visible

| Task | Portiko (ms) | Dolphin (ms) | Reduction | Portiko wins |
| --- | ---: | ---: | ---: | ---: |
| Launch with 100 files | 78.5 (76.5–80.6) | 221.7 (215.5–225.1) | 64.6% | 20/20 |
| Launch with 10,000 files | 80.7 (77.9–84.1) | 397.0 (387.0–401.3) | 79.7% | 20/20 |
| Enter folder · 10,000 files | 10.6 (9.5–10.8) | 185.6 (174.4–189.5) | 94.3% | 20/20 |
| Back to 100 files | 3.7 (3.6–4.1) | 16.3 (15.0–16.4) | 77.7% | 20/20 |
| Forward to 10,000 files | 3.7 (3.6–3.9) | 147.0 (124.0–150.7) | 97.5% | 20/20 |
| Filter to 100 matches | 2.7 (2.6–3.7) | 19.0 (18.8–20.1) | 85.7% | 20/20 |
| Clear the filter | 2.4 (2.4–2.5) | 142.1 (135.0–145.1) | 98.3% | 20/20 |
| Show 200 hidden files | 2.7 (2.7–2.8) | 32.3 (25.4–33.4) | 91.6% | 20/20 |
| Hide them again | 2.5 (2.4–2.5) | 145.2 (140.8–147.2) | 98.3% | 20/20 |
| Reverse name sort | 3.8 (3.7–3.8) | 14.4 (14.1–14.7) | 73.8% | 20/20 |

## Filenames and item count visible

| Task | Portiko (ms) | Dolphin (ms) | Reduction | Portiko wins |
| --- | ---: | ---: | ---: | ---: |
| Launch with 100 files | 78.6 (76.6–80.7) | 275.6 (270.0–279.6) | 71.5% | 20/20 |
| Launch with 10,000 files | 80.7 (78.0–84.1) | 452.1 (440.8–454.5) | 82.1% | 20/20 |
| Enter folder · 10,000 files | 10.7 (9.5–10.8) | 238.1 (228.3–243.2) | 95.5% | 20/20 |
| Back to 100 files | 3.7 (3.6–4.3) | 68.0 (66.9–69.7) | 94.6% | 20/20 |
| Forward to 10,000 files | 3.8 (3.7–4.0) | 199.3 (177.4–204.5) | 98.1% | 20/20 |
| Filter to 100 matches | 2.8 (2.7–3.8) | 380.8 (358.6–384.2) | 99.3% | 20/20 |
| Clear the filter | 2.5 (2.5–2.5) | 478.1 (468.6–481.9) | 99.5% | 20/20 |
| Show 200 hidden files | 2.8 (2.7–2.8) | 377.8 (370.2–388.0) | 99.3% | 20/20 |
| Hide them again | 2.6 (2.5–2.6) | 478.9 (475.7–483.1) | 99.5% | 20/20 |
| Reverse name sort | 3.8 (3.8–3.8) | 14.5 (14.1–14.7) | 73.6% | 20/20 |

[Raw samples](samples.csv) · [Test environment](environment.json)

## Memory after opening a folder

Median MiB across 6 separate paired launches per folder size. Proportional memory (PSS) divides shared pages among processes. Private memory (USS) counts pages exclusive to the process. Resident memory (RSS) counts shared pages in full. Each measurement covers the main window process one second after filenames and the item count appeared.

| Visible files | Metric | Portiko (MiB) | Dolphin (MiB) | Reduction | Portiko wins |
| ---: | --- | ---: | ---: | ---: | ---: |
| 100 | Proportional | 24.97 | 53.68 | 53.5% | 6/6 |
| 100 | Private | 13.84 | 37.43 | 63.0% | 6/6 |
| 100 | Resident | 74.47 | 115.98 | 35.8% | 6/6 |
| 10,000 | Proportional | 25.39 | 71.75 | 64.6% | 6/6 |
| 10,000 | Private | 14.22 | 55.47 | 74.4% | 6/6 |
| 10,000 | Resident | 74.91 | 134.04 | 44.1% | 6/6 |
| 100,000 | Proportional | 25.95 | 181.17 | 85.7% | 6/6 |
| 100,000 | Private | 14.75 | 164.94 | 91.1% | 6/6 |
| 100,000 | Resident | 75.64 | 243.40 | 68.9% | 6/6 |

[Raw memory samples](memory.json)
