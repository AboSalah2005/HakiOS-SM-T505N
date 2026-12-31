[Home](../README.md) / 01

# From a gray panel to the Home Screen

Four milestones occurred at different times. A process started, an image appeared in memory, the physical panel displayed it, and an application responded to input. Each required its own evidence.

```mermaid
flowchart TD
 A["Samsung boot • BOOT"] --> B["XNULOADER • XNUP"]
 B --> C["XNU • memory / timer / SMP"]
 C --> D["init • APFS / Cryptex / private var"]
 D --> E["launchd"]
 E --> F["lsd • LaunchServices"]
 E --> G["runningboardd"]
 E --> H["backboardd"]
 F --> I["SpringBoard"]
 G --> I
 I --> J["Core Animation"]
 H --> J
 J --> K["IOSurface → framebuffer → panel"]
 L["Touch → HID"] --> H
```

The arrows show functional dependencies. Several services can start concurrently, so the diagram gives only a partial ordering.

## 1 · Before XNU starts

Windows could enumerate `xnuloader` even when `getvar board` timed out with error 121. A healthy session returned `board: gta4l` followed by `result: idle`. We therefore checked USB enumeration, loader responsiveness and payload execution separately. Odin's PASS confirms that Odin completed its write operation. Kernel startup requires a separate check.

The loader installed in BOOT is distinct from the experimental XNUP payload. Earlier trials used Odin for loader updates. The recent M and N tests changed only the in-memory payload. The project has made persistent writes in earlier phases.

## 2 · Display and multiprocessing

The Samsung logo appeared normally before the panel turned gray. In another session, display memory contained an Apple logo while the panel remained gray, even with panel status `0x9C`. Once the frame transfer path was active, the user confirmed visible text and then the logo. That discrepancy is why the test procedure includes an independent observation of the panel.

SMP7 reached the UI with seven cores online. The online count tells us neither how busy each core was nor the clock speed of each cluster. The [performance analysis](performance.md) documents high load at a low clock speed.

## 3 · Filesystems and application startup

Boot depends on system paths, Cryptex content and writable data. Recreating `/private/var` during RAM boots can force services to rebuild their databases. Early reports described a scan of roughly 255 application directories. We have no evidence that reducing the set to 31 would preserve every dependency. Repeated initialization messages alone cannot establish that PID 1 prepared the volume twice.

### December 15 Power-Glyph run

[Source H1](sources.md). Times are approximate to ten seconds and apply to this run only.

| Time from kernel start | Event | Evidence |
|---|---|---|
| Log line 514 | Restored 10,046,159 bytes across five LaunchServices files | Files present |
| ≈ 221 s | Early boot completed | System advanced to the next stage |
| ≈ 271 s | SpringBoard started | Process created |
| ≈ 461 s | chronod exited on signal 6 | A separate service failed |
| ≈ 601 and 691 s | One lsd thread sampled in synchronous XPC | That thread was waiting at both observations |
| ≈ 781 s | Another thread remapped the database | The service was still active |
| ≈ 791 s | SpringBoard opened IOSurface | A graphics resource was opened |
| ≈ 871 s | An lsd thread encoded a reply | Delivery to SpringBoard remains unconfirmed |

Restoring a database does not reveal when the first client query succeeded. This run cannot predict current boot time. Later sessions reached the Lock Screen and opened Settings.

## 4 · How the failure changed

- **Power-Glyph and FP16.** Power service errors and rendering crashes appeared separately. Four IconServices processes faulted at the same half-precision selection instruction. See [instruction emulation](performance.md).
- **R4 through R20.** Work shifted to touch, storage and CPU policy. The R15 capture shows the Home Screen. R19MC shows Settings. Charging tests did not establish sustained charging under load.
- **R23 through R30.** Work focused on handing Adreno power, clocks and memory from the loader to the kernel, then testing commands with completion fences. Build names alone cannot establish that every stage worked.
- **R31 and Metal.** We distinguished fixed strip jobs from application rendering through a general GPU service. The first complex workload failed. The translation fault disappeared in the M capture, while icon corruption and input lag remained.

[Next → The first stalled GPU command](graphics.md)
