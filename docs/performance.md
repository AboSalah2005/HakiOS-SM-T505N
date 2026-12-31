[Home](../README.md) / 03

# Why scrolling can freeze while frames keep arriving

A gesture passes through several queues. The touch sample covers only the first part of that journey. While an application thread is busy or waiting for a surface copy, the clock or wallpaper can move independently of the Settings list.

```mermaid
sequenceDiagram
 participant T as Touch / HID
 participant B as BackBoard
 participant U as UIKit / Settings
 participant C as Core Animation
 participant G as Metal / GPU
 participant P as Panel
 T->>B: Event and timestamp
 B->>U: Deliver
 U->>C: Commit scroll offset
 C->>G: Encode and submit
 G-->>C: Fence and surface ready
 C->>P: Present
```

The measurement should start with the first input event and end with the first frame where the list itself moves. We do not yet have a common identifier connecting every stage in one capture.

## CPU frequency and scheduling

| Capture | Clock speed and load | Interpretation |
|---|---|---|
| R31F `160802.raw` | Small cores at 300 MHz under 75–91% load, big cores at 1,305.6 MHz, battery at 3,635 mV | A real limit in this session |
| `161427.raw` | Small cores remained at 300 MHz at 3,638 mV | The behavior repeated |
| December 22 `preswitch.raw` | Small cores around 1.06–1.54 GHz at about 3.82 V | Scrolling still lagged by over two seconds or froze |

In the build under review, `cpufreq.c::gta_update()` requested a fallback for a positive voltage below 3,650 mV. Then `policy.h::next_row()` returned the original frequency row before considering load. This finding applies to that build and sample. Peak clock speed alone cannot guarantee a latency target. Battery and thermal safeguards remain part of the test protocol.

Seven is the number of cores available. Establishing saturation requires per-thread CPU time over a known interval, deduplicated samples and time spent waiting to run. Summing repeated `cpu-ms` lines would overcount usage.

## ARM64 and FP16 emulation

In the December 22 session the cumulative compare-and-swap (CAS) counter rose from 90,063,359 to 406,509,989. Converting that change into a rate requires the elapsed time. Estimating CPU cost also requires measuring exception entry, decoding, execution, return and contention on the same memory address.

In an earlier run, four `iconservicesagent` processes faulted at `PC=0x1b7c826cc`. Subtracting the slide `0x41a0000` located the bytes `20 4c e0 1e`, which decode to `FCSEL H0,H1,H0,MI`. The implementation selected raw half-precision bits using NZCV while accounting for source and destination register overlap. Host tests covered 524,288 encodings. This establishes an earlier execution fault. The current icon corruption still needs a separate diagnosis. [Source H1](sources.md)

## Storage and memory pressure

| Observation | /private/var capacity in bytes | Available bytes | Allocation failures |
|---|---:|---:|---:|
| R31F · December 19 | 788,004,864 | 0 | 551,520 |
| Later in the same session | 788,004,864 | 0 | 558,735 |
| R31M · last capture | 855,113,728 | 426,098,688 | 0 |
| R31N · last available capture | 855,113,728 | 482,557,952 | 0 |

The earlier `Zero KB` display in Settings cannot establish physical flash capacity. These measurements describe the mounted data path in each session. Rising failures confirmed active exhaustion in R31F. Later runs still exhibited delays with free space available.

M recorded 594,549 compressions, 483,749 decompressions and 1,092,149 page-ins. Cumulative counts alone cannot tell us how much CPU time these operations consumed or which service filled the volume.

**Persistence.** An R4D run mounted a bounded 8 GiB APFS volume read-write. Its first recorded 4,096-byte write failed with EIO. A verified backup exists for an earlier state. An installed BOOT loader, a successful mount and data surviving a reboot each require separate verification. [Source S1](sources.md)

## Power and connectivity

The tablet sometimes returned to the charging symbol while connected to a PC. Earlier sessions reported USB timeout 121. In the latest capture, the reader lost the device path with Windows error 2. A capture interruption alone cannot establish a crash.

To verify charging under a constant UI workload, track the current sign convention, charger state and charge trend together. The last N sample reported `SOC unknown`. We cannot infer a reliable battery percentage from its voltage alone.

[Next → Experiment log](results.md)
