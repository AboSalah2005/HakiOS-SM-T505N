![HakiOS on the Samsung Galaxy Tab A7](assets/header.svg)

# HakiOS on the Samsung Galaxy Tab A7

**The SM-T505N boots to the Home Screen and can open Settings.** Scrolling still stalls, and some icons render incorrectly. R31M is the latest Metal build with a visually confirmed Home Screen. R31N ran from RAM, but USB capture ended before we could verify its icons or responsiveness.

[Project overview](docs/english.md) · [Boot history](docs/history.md) · [Graphics](docs/graphics.md) · [Performance](docs/performance.md) · [Results](docs/results.md) · [Next tests](docs/validation.md)

> Engineering notes and source export from one physical device, through December 26, 2026, according to the test host clock. This repository includes HakiOS changes, board and driver sources, test tools, documentation and selected measurements. It does not distribute Apple OS images, full Apple source trees, device firmware, flashing packages or device backups.

## What the tablet displayed

| Lock Screen · R15 | Home Screen · R15 | Settings · R19MC |
|:---:|:---:|:---:|
| <img src="assets/lock.png" width="205" alt="Lock Screen showing the time"> | <img src="assets/home.png" width="205" alt="Early Home Screen with Clock and Settings"> | <img src="assets/settings.png" width="205" alt="Settings list"> |

The three captures above came from display memory in earlier runs. The photograph below shows the physical panel during R31M. The Clock hands are visible, but parts of the dial are missing. A light square replaces the Settings gear. The labels and rounded outlines remain intact.

<p align="center"><img src="assets/icons.png" width="570" alt="R31M on the tablet with a fragmented Clock dial and missing Settings gear"></p>

The R15 capture also shows missing Settings artwork. Comparing the same assets at each rendering stage will help establish where the damage first appears.

## Current status

| Subsystem | Evidence | Open question |
|---|---|---|
| Boot | XNU brought seven cores online and SpringBoard reached the physical display | Can we reproduce the same startup time and state? |
| Display | The user saw the logo, Lock Screen and icons | Do all layers remain correct during motion? |
| Touch | The last R31N sample recorded 105 events in, 105 out and none lost | How long until the first visible response? |
| Adreno 610 | Clients opened the GPU service, loaded FD610 and passed the first stalled workload after the GMEM correction | Which render and compute operations remain slow or incorrect? |
| Storage | Both recent captures showed free space after an earlier full volume | Does user data survive a reboot? |
| Power | Voltage and current samples are available. The tablet previously shut down during testing | Can the battery sustain a charge under UI load? |
| Daily use | Settings opened and scrolled in several builds | Can it respond consistently without freezes or missing artwork? |

## Early presentation counts

![Cumulative frames shown during the first 12 samples](assets/frames.svg)

Each sample is roughly 15 seconds apart. The counter can plateau while the screen is static or the system is busy. Measuring input lag requires tracking a gesture through to visible movement. [Chart data](evidence/paired.csv) · [Why the observation windows differ](docs/results.md)

**Current decision** — Keep the GMEM address correction. Verify icon rendering and interaction latency before adopting another persistent build. The available evidence does not justify flashing R31N.

## Reading guide

1. [From a gray panel to the Home Screen](docs/history.md) follows the loader, XNU, system services and display.
2. [The Adreno 610 rendering path](docs/graphics.md) traces the first stalled command and the effect of correcting the GMEM base.
3. [Why scrolling stalls](docs/performance.md) examines CPU frequency, instruction emulation, storage and charging.
4. [Experiment log](docs/results.md) connects each measurement to its observation window and build hashes.
5. [Validation and rollback](docs/validation.md) defines the next controlled test and acceptance criteria.
6. [Evidence index](docs/sources.md) identifies the source captures and explains how to verify them locally.
7. [Source and build guide](docs/source-build.md) describes the exported code, private inputs, component builds and RAM-only test path.

Independent experimental project. Apple, Samsung and Qualcomm trademarks belong to their respective owners.
