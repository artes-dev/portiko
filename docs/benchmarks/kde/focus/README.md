# Desktop filtering and history

[Environment](environment.json) · [Desktop samples](samples.csv) · [Immediate typing](immediate.csv) · [Memory](memory.csv) · [Full desktop, GPU and media study](../names/README.md)

The standard KDE window at `12ed9c8` took **2.63 ms** to show matching filenames and the new count after the first letter, down from **4.85 ms** at `91651ee`. Including the Ctrl+F shortcut in a separate test brought the saving down from 45.7% to 24.3%.

Six of ten desktop actions reached the 30% goal on both timing measures. The remaining four were launching with either folder, going Back and showing hidden files. This follow-up covers the desktop changes only. The [earlier complete study](../names/results.md) measured every workload at `489b375`. Its GPU and media numbers are separate.

The tables show the reference median → candidate median. Positive percentages mean a reduction. **Bold** marks a reduction of at least 30%. In this follow-up, 12 of 20 desktop timing measurements and 3 of 18 memory measurements crossed that threshold.

## What changed

The desktop theme can load an icon on the first frame that needs it. Portiko now asks Qt to prepare the clear button icon when the empty filter gains focus. The request runs through the event loop and skips the work if text has already arrived or focus has moved. When Back or Forward enables the opposite history button, its icon can load while the Blood worker scans the destination. Qt still supplies the current theme, button states and scale.

![Median reductions in time to display filenames and counts](desktop.svg)

## Desktop latency in ms

The last two columns count matched rounds using the time to display both names and count. The percentage beside each time compares the two medians across all rounds.

| Workload | Names visible | Names and count | Quicker | At least 30% less time |
| --- | ---: | ---: | ---: | ---: |
| Launch, 100 files | 64.24 → 62.03 (+3.4%) | 64.27 → 62.06 (+3.4%) | 15/20 | 0/20 |
| Launch, 10,000 files | 74.99 → 65.16 (+13.1%) | 75.03 → 65.19 (+13.1%) | 20/20 | 0/20 |
| Enter large folder | 14.92 → 10.17 (**+31.8%**) | 14.95 → 10.20 (**+31.8%**) | 20/20 | 11/20 |
| Back | 5.36 → 3.93 (+26.7%) | 5.41 → 3.98 (+26.5%) | 16/20 | 6/20 |
| Forward | 14.65 → 9.75 (**+33.4%**) | 14.68 → 9.82 (**+33.1%**) | 20/20 | 13/20 |
| Filter | 4.81 → 2.60 (**+46.0%**) | 4.85 → 2.63 (**+45.7%**) | 20/20 | 19/20 |
| Clear filter | 3.65 → 2.40 (**+34.3%**) | 3.72 → 2.43 (**+34.6%**) | 20/20 | 14/20 |
| Show hidden | 3.63 → 2.74 (+24.5%) | 3.66 → 2.79 (+23.8%) | 18/20 | 5/20 |
| Hide hidden | 3.64 → 2.43 (**+33.3%**) | 3.69 → 2.48 (**+32.9%**) | 20/20 | 14/20 |
| Reverse name sort | 5.85 → 3.06 (**+47.8%**) | 5.88 → 3.16 (**+46.3%**) | 20/20 | 17/20 |

## Ctrl+F and first key in ms

| Workload | Names | Names and count |
| --- | ---: | ---: |
| Filter | 6.68 → 4.91 (+26.4%) | 6.71 → 5.08 (+24.3%) |

The standard filter test presses Ctrl+F and waits 250 ms before timing the first letter. In this additional control, the timer starts **before Ctrl+F** and the probe sends the letter immediately after the shortcut. It uses 20 new pairs of fresh processes and checks the same pixels. The control stays separate from the standard results.

## Desktop memory in MiB

| Workload | PSS | USS | RSS |
| --- | ---: | ---: | ---: |
| Startup | 18.24 → 18.33 (-0.5%) | 12.16 → 12.25 (-0.7%) | 50.57 → 50.79 (-0.4%) |
| 100,000 files | 28.34 → 19.41 (**+31.5%**) | 22.18 → 13.30 (**+40.0%**) | 60.75 → 51.97 (+14.5%) |
| After large folder | 18.35 → 18.43 (-0.4%) | 12.24 → 12.31 (-0.6%) | 50.77 → 50.96 (-0.4%) |
| Image grid | 27.31 → 19.64 (+28.1%) | 21.16 → 13.52 (**+36.1%**) | 60.02 → 52.39 (+12.7%) |
| Back to details | 23.26 → 19.25 (+17.2%) | 17.09 → 13.16 (+23.0%) | 56.01 → 52.03 (+7.1%) |
| After images | 23.31 → 19.31 (+17.1%) | 17.14 → 13.21 (+22.9%) | 56.05 → 52.08 (+7.1%) |

Memory uses five alternating pairs with separate copies of the binaries and libraries. Binary 1 is the reference and binary 2 is the candidate. PSS apportions shared pages, USS counts private pages and RSS counts resident pages in full. The probe waits for each action to settle and verifies that no worker is still running. The [fixture description](../names/README.md#desktop-memory) explains the 100,000-file and image tests.

## Reproduction

Both builds ran on the same CachyOS machine with a warm filesystem cache. The benchmark used private Xvfb sessions and a fresh KDE profile. The ten pairs of full 1280 × 800 reference images matched pixel for pixel. The timed runs check the filenames and item count in smaller regions every millisecond, so minor differences can reflect sampling or scheduling.

Use the [test dependencies](../../../guide.md#reproduce-the-comparison) and run the following from the checkout containing the new probe. The benchmark uses the current checkout as the candidate. For the published measurements the application sources match `12ed9c8`.

```bash
base=$(mktemp -d)
git worktree add --detach "$base/ref" 91651ee
make -C "$base/ref" all
make all
bash scripts/benchmark.sh --baseline "$base/ref" --runs 20
bash scripts/benchmark.sh --baseline "$base/ref" --runs 20 --immediate-filter
mkdir "$base/old" "$base/new"
cp -a "$base/ref"/build/{bloodfile,libbloodfile-qt.so,plugins} "$base/old/"
cp -a build/{bloodfile,libbloodfile-qt.so,plugins} "$base/new/"
python3 scripts/memory.py "$base/old/bloodfile" "$base/new/bloodfile" \
  --runs 5 --output build/benchmark/comparison/memory.csv
git worktree remove "$base/ref"
```

The desktop probe writes to `build/benchmark/comparison`. The extra control has its own `immediate` directory there. Run `python3 tests/benchmark_targets.py` to check the published tables and chart against the raw samples.
