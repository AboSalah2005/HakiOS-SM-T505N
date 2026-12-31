[Home](../README.md) / 04

# December 26 experiment log

Both tests ran on `gta4l`. [R31M.json](../evidence/R31M.json) and [R31N.json](../evidence/R31N.json) contain the full payload, component and capture hashes. Times use the host clock at UTC+02:00.

| Property | R31M | R31N |
|---|---|---|
| Run acknowledged | 22:09:06.950 | 22:19:08.492 |
| Last file analyzed | `before-n.raw` at 22:18:02 | `live-12.raw` at 22:22:28 |
| Approximate coverage | 535 seconds | 200 seconds |
| XNUP size | 44,206,232 bytes | 44,206,232 bytes |
| Change from previous build | Kernel only compared with L | RAM disk only compared with M |
| Payload SHA-256 prefix | `9c2f5b56707c` | `1b2b9f814c61` |
| Kernel SHA-256 prefix | `ae54f02efed0` | `ae54f02efed0` |
| End of observation | Saved the log and deliberately stopped the session | Lost USB while requesting sample 13 |
| Visual confirmation | Home Screen visible with damaged icons | No visual confirmation of the change |

## Comparing the same early window

![Cumulative presentation count by capture index](../assets/frames.svg)

The first 12 captures run from `live-00` through `live-11` at roughly 15-second intervals. The horizontal axis shows sample indices. M first reported a nonzero count at index 4 and N at index 3. The counts reached 184 for M and 172 for N by the end of this window. [All paired samples](../evidence/paired.csv)

**Neither run logged a dispatch failure during the shared window.** All twelve errors in M appeared later. Comparing its final count with zero in the shorter N recording would give a misleading impression of a fix.

## Last available snapshot of each build

| Metric | M | N |
|---|---:|---:|
| `submit / queued / show` | 1674 / 1674 / 1674 | 172 / 172 / 172 |
| `ok` | 1673 | 172 |
| `timeout / ioerr / senderr / waiterr` | 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 |
| Occurrences of `poisoned=1` | 0 | 0 |
| SpringBoard / backboardd crash markers | 0 / 0 | 0 / 0 |
| cameracaptured crash markers | 13 | 0 |
| Dispatch failure messages | 12 | 0 |
| Last `touchq` in / out / lost | 2 / 2 / 0 | 105 / 105 / 0 |

M has a one-frame difference between `show` and `ok`. We cannot distinguish a delayed counter update from a lost frame. Each `touchq` sample covers a separate interval. The last N sample recorded a queue peak of 2,805 microseconds, excluding the time spent waiting for the application and renderer.

## Slow command buffers reported in the log

| Process | Longest reported in M | Longest reported in N |
|---|---:|---:|
| backboardd | 108,493 ms | 7,385 ms |
| iconservicesagent | 61,157 ms | 71,456 ms |
| SpringBoard | 12,361 ms | No slow buffer reported |

In both runs IconServices logged a two-draw command buffer with zero reported context wait. N also logged 17 draws in 17,330 ms. The duration in `metal_driver.m` includes host work, completion waits and writeback. It cannot isolate GPU execution time. Slow-buffer reports alone cannot establish an average frame time.

## Reproduce the measurements

Use Python 3 from the repository root with a local copy of each capture. The tools work offline and do not access the tablet.

```sh
python tools/snapshot.py before-n.raw
python tools/snapshot.py live-12.raw
python tools/chart.py
```

Match the output `sha256` against the corresponding record before comparing counters. The `build` section comes from a separate manifest. The extractor excludes the duplicate `--- kept lines` appendix, reads the last line for each counter and counts message occurrences in the available text. Several messages may refer to one process. Missing fields stay empty. The chart tool rebuilds the figure from the published CSV.

[Next → Validation criteria](validation.md)
