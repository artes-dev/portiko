# Standard renderer results

Each build ran 6 times with a fresh profile and 6 times with the same desktop cache as the preceding launch. The first grid page contained 16 images.

Median times in milliseconds compare `84950dd` and `4bd6bc5`. Negative changes mean less time. Wins count paired trials in which the second build finished sooner.

| Workload | Before | After | Change | Wins |
| --- | ---: | ---: | ---: | ---: |
| Launch to populated Details paint | 58.68 | 55.44 | -5.5% | 5/6 |
| Reopen 25,000 files | 14.68 | 0.50 | -96.6% | 6/6 |
| First recursive search | 5.75 | 12.15 | +111.5% | 0/6 |
| Subsequent recursive searches | 5.88 | 2.40 | -59.1% | 6/6 |
| WebDAV first rows | 47.98 | 43.74 | -8.8% | 5/6 |
| WebDAV complete listing | 70.18 | 70.36 | +0.3% | 4/6 |
| WebDAV return, first rows | 8.38 | 0.73 | -91.3% | 6/6 |
| WebDAV return, complete listing | 8.39 | 7.44 | -11.3% | 5/6 |
| First page of images, empty cache | 27.51 | 32.11 | +16.7% | 2/6 |
| Grid scroll CPU, empty cache | 552.52 | 742.71 | +34.4% | 0/6 |
| Grid scroll p95 paint latency, empty cache | 1.19 | 1.19 | -0.3% | 4/6 |
| First page of images, repeat launch | 27.83 | 5.72 | -79.4% | 6/6 |
| Grid scroll CPU, repeat launch | 556.60 | 166.55 | -70.1% | 6/6 |
| Grid scroll p95 paint latency, repeat launch | 1.19 | 1.19 | +0.6% | 2/6 |

Of 2,160 scheduled scroll inputs per build, 0 before and 0 after missed the 16.67 ms deadline. The fixed input duration is excluded from speed comparisons.
