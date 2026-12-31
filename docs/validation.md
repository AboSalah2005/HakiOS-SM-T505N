[Home](../README.md) / 05

# Validation and rollback

**The usability test** is to open Settings, scroll a list that follows the finger, return home and reopen the app with intact icons. A logo or a high frame count alone cannot establish responsiveness.

## 1 · Control the comparison

- Keep the original M and N artifacts and their hashes outside Git. Verify the loader, ABI, command line and kernel before each comparison. Keep CPU policy and brightness constant across trials.
- Record charge state, temperature, cluster frequencies and free space on `/private/var`. Match LaunchServices database state where possible. Separate cold starts from runs that reuse cached files.
- Start with RAM tests only. Measure transfer time separately from kernel startup. Record loader acknowledgment, the first launchd message, the first completed LaunchServices query, SpringBoard startup, first frame, Lock Screen and icons.
- Record the physical display independently. The loader rejected screenshots during GPU testing, making an external camera useful.

## 2 · Locate the first damaged image

| Test | What to inspect | How to interpret it |
|---|---|---|
| Small reference image | Grid with corner marks and a distinct final row | Identify orientation errors or truncated rows |
| Image smaller than allocation | 86×42 inside 128×64 with known padding | Check byte stride and the last pixel boundary |
| Partial update | Change one byte between sample locations and increment the surface seed | Verify that the mirror receives the update |
| Before and after composition | The same Settings icon at IconServices output, SpringBoard and the physical panel | Fix the first stage that changes the content |
| BackBoard compute | Shader name, requested group size and compiled limit | Verify synchronization semantics before changing thread counts |

Compare each change against the same reference. Keep address calculation changes separate from global scaling, which could hide corruption.

## 3 · Measure usability

1. Wait for the icons to appear and the display to settle. Record the first Settings launch separately from subsequent warm launches.
2. Perform ten upward swipes and ten downward swipes on the same list. Timestamp input, delivery, commit, GPU submission, fence completion and presentation. Use an external camera at a known frame rate if internal correlation is unavailable.
3. Calculate the median, 95th percentile and longest freeze. Count dropped input separately. Compare the builds at the same interaction stage.
4. Separate shader translation and surface copy time from GPU waits. Use counter differences over known intervals to estimate CAS and compression rates.
5. Observe the system long enough to cover the period in which M previously showed errors. Track PID stability, dispatch failures, storage use and power state.

**Proposed targets** for the next test are a 95th percentile below 100 ms for touch-to-list movement, no pause over half a second during the sequence, no lost events, no visible corruption and no UI service restarts. Published measurements have yet to establish these targets.

## Rollback boundaries

Preserve any session with unsaved work. If USB drops, record the last available timestamp and mark the remaining interval unknown. After saving the results, return to the device loader and select the local M payload from RAM after checking its hash. M is a comparison baseline with known defects.

Restarting a RAM session discards temporary state. It cannot reverse an earlier BOOT or USERDATA write. This document provides no partition flashing or restore procedure. Keep the only copy of user data out of persistence experiments.

[Next → Evidence index](sources.md)
