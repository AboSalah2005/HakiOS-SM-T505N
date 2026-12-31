[Home](../README.md) / 06

# Evidence index

The project keeps captures and logs locally. The repository publishes selected measurements, hashes and images. Relative paths below identify files in the local archive. A hash can confirm a matching file when available, but cannot recreate the original.

| ID | Source | What it covers |
|---|---|---|
| H1 | `Power-Glyph-UI-20261215.md`, `ui-analysis/boot.log`, `before-fcsel.log` | Boot timing, database restoration and FCSEL faults |
| S1 | `Persistent-v1/STORAGE-REVIEW.md` and `performance-review-20261219.md` | APFS mount, write error, temporary volume exhaustion and CPU measurements |
| G1 | `gpu-integration-handoff-20261222.md` and `preswitch.raw` | Software rendering, the private GPU path and Settings responsiveness |
| G2 | `ui-variant/20261226-ui3-findings.md` | UI3 and UI4 failure order, SMMU readings and GMEM correction |
| M | `run_gmem/run-20261226-220851/before-n.raw` and `gmem.json` | [Counters and hashes](../evidence/R31M.json) |
| N | `run_icons/run-20261226-221852/live-12.raw`, `icons-r31n.json` and `watch-icons.log` | [Last capture before USB loss](../evidence/R31N.json) |
| M + N | `live-00.raw` through `live-11.raw` in both run directories | [Matched sample indices](../evidence/paired.csv) |

## Reference capture SHA-256 hashes

```text
H1 boot         b4408e55d094e379a282e4765dc1de93ca5e8f75c3389ad5e6d9c7ad6e9252dd
H1 before-fcsel c4f160d2d9484509e4870af4ee09f9425236df7d8acc1016493d5e35d4b60afb
S1 current      7ef3cdf1ad24267c5a4f198f32bb84ebb0c2e05fc97333ce96f459c7830a051d
G2 UI3          348735efe5bb589b36bb3b64b37d4d68d8379322b824005c62c3b5748a416b17
G2 UI4          0e0c24965e90b474fd4a01beaf7365862f0b6d56180aebaa841dfa2b7b69a739
G2 FaultAddr    0d8193d4b25ce961e361e3048ba0f439d6b6d39c38094d188993871e21825ea5
```

## Images

| File | Capture source |
|---|---|
| [Lock Screen](../assets/lock.png) | `r15memcpu/lock-013214.png` |
| [Home Screen](../assets/home.png) | `r15memcpu/home-013907.png` |
| [Settings](../assets/settings.png) | `r20ui/R19MC-settings.png` |
| [Physical display](../assets/icons.png) | User photograph during M, before switching to N |

The device user confirmed the visible UI, scrolling difficulties, gray panel and return of the charging symbol. Reported delays in seconds are manual estimates. The published images contain no partition dumps or account files.
