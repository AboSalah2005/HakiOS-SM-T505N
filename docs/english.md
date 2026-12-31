[Home](../README.md) / English

# HakiOS on the Samsung Galaxy Tab A7

A device engineering journal for **SM-T505N (gta4l)**, XNU, build 24B119 and Adreno 610. The tablet reached a visible Home Screen and opened Settings in earlier sessions. Scrolling still stalls. The latest visually confirmed Metal session, R31M, showed a missing Settings glyph and damaged Clock details.

![Physical display during R31M](../assets/icons.png)

## What changed

1. The loader, kernel and display were validated separately. An image in memory sometimes coexisted with a gray physical panel.
2. A December 15 run restored five LaunchServices files totaling 10,046,159 bytes. SpringBoard started near 271 seconds. Later thread samples still showed LaunchServices activity. Restoring the files did not establish client readiness.
3. One earlier data volume filled completely. Another run had free space and higher CPU clocks yet still showed multi-second interaction delays.
4. The private display path could execute fixed GPU work. General Metal rendering required a separate service, memory mappings and successful command completion.
5. The first complex workload stalled at fence 2. A context fault at address `0x200` preceded allocator errors. The driver reported GMEM base zero while hardware used `0x100000`. Aligning these values in R31M removed the observed first failure. Twelve compute dispatch errors remained.
6. R31N retained the kernel and changed the RAM disk. Its Metal plugin refreshed buffer copies, adjusted surface invalidation, reduced repeated writebacks and changed advertised compute limits. USB capture ended after about 200 seconds. Visual correctness and sustained responsiveness remain unverified.

![Cumulative frame counts over the shared window](../assets/frames.svg)

The first 12 samples ended at 184 frames for M and 172 for N. These are cumulative presentation counters. They cannot measure touch-to-motion latency. The longest reported IconServices command buffer in N took 71,456 ms including host work and synchronization.

[Measurements](results.md) · [M](../evidence/R31M.json) · [N](../evidence/R31N.json) · [Validation protocol](validation.md) · [Evidence index](sources.md)

The repository also contains the source export and component build guide. No firmware, operating system images, private device backups or raw logs are distributed. See [source and build guide](source-build.md).
