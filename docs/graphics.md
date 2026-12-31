[Home](../README.md) / 02

# How UI rendering reached Adreno 610

On December 22, the panel displayed 3,454 frames while the log reported `OSMesa` and `GPU submission 0` for the swapped surface. A private path could already submit fixed workloads to hardware. We still needed to establish whether SpringBoard could run its own shaders through Metal. [Sources G1 and G2](sources.md)

```mermaid
flowchart LR
 A["SpringBoard / IconServices"] --> B["QuartzCore / BackBoard"]
 B --> C["HakiosMetal"]
 C --> D["Mesa AIR → Freedreno FD610"]
 D --> E["BoardGPU • GEM / import"]
 E --> F["A610 ring • SMMU / GMEM"]
 F --> G["Completion fence"]
 G --> H["IOSurface"]
 H --> I["IOMobileFramebuffer"]
 I --> J["Physical panel"]
 C -. "Fallback copy" .-> H
```

This diagram follows work and data through the stack. An IOSurface may serve as an input or a render target before the work finishes. A fence lets the consumer check whether a command has completed before using its result.

## Isolating the first stall

| Trial | Change or observation | Outcome |
|---|---|---|
| UI3 | Clients opened HakiosGPU and loaded FD610 | First BackBoard batch stalled for 10,940 ms at fence 2 |
| UI4 | PID 1 mounted five read-only metallibs before launchd | All 42 checks passed. The same command stalled |
| Execution trace | Replaced an incomplete register readout | The GPU translation context reported a fault |
| FaultAddr | Captured fault address and status | `FSR=0x402` and `FAR=0x200` |
| R31L | Traced resource bindings | The fault persisted. No missing resource was established |
| R31M | Changed only the kernel to align the GMEM base | The first workload passed the previous stall and the user saw the UI |
| R31N | Changed only the RAM disk to test the Metal plugin | 172 frames before USB capture ended. Icon correctness remains unknown |

### Why the failure looked like RAM exhaustion

The command ring started at 61. Seven indirect buffers used four words each, placing the wait at `61 + 7 × 4 = 89`. The read pointer stopped at 89 and the write pointer reached 95. The GPU never wrote the completion fence. Reaching the wait did not guarantee completion of all work inside those buffers.

The trace showed `ib1=0x20488000` and `rem=6960`. The context bank reported `0x402`. Masking control bits with `~0x600` left `0x2`. The fault address `0x200` lies outside the UI GPU address range, which begins near `0x20000000`.

Once the service enters the `poisoned` state, `gta4l_ui_address()` returns zero. IOSurface import through method 126 and GEM allocation through method 66 subsequently failed. Applications received `0xe00002bd` even for tiny buffers. This sequence explains how an address translation fault surfaced as an allocation failure. There is [separate evidence of memory pressure](performance.md).

### Why we changed GMEM

| Code location | Role |
|---|---|
| `overlay/backend.h` | Programs the UCHE GMEM base at `0x100000` |
| `ui_backend.h` | Previously returned zero for `MSM_PARAM_GMEM_BASE`, query `0x06` |
| `msm_pipe.c:275` and `freedreno_screen.c:962` | Query and store the base in Mesa |
| `fd6_gmem.cc:410` and `fd6_blitter.cc:1257` | Use the base for framebuffer reads and GMEM blits |

The isolated change from L to M aligned the reported base at `0x100000`. Page zero remained unmapped. The first workload passed the previous stall during capture. We have yet to isolate the individual instruction that formed the low address or verify every shader.

## Missing icon artwork

![Physical display showing the missing Settings gear and broken Clock dial](../assets/icons.png)

The labels and rounded outlines survived while the inner artwork changed. In M, IconServices requested an 86×42 image on a 128×64 surface. The driver copied the content when direct import failed. Alignment padding could explain the size difference. The dimensions alone cannot establish stretching.

The N experiment changed the following parts of `icons-r31n/metal_driver.m`.

| Function or property | Change | Remaining limitation |
|---|---|---|
| `copyFromBuffer:offset:bytesPerRow:` | Refresh the mirror through `mesaBuffer` and hash the entire available range including trailing bytes | Full hashing may cost CPU time. The final pixel row still needs an independent bounds test |
| `copyFromSurface:` | Refresh on an IOSurface seed change even when sampled bytes match | The surface hash still samples when the seed stays constant |
| `writeBackToSurface` at batch completion | Skip consecutive duplicate readbacks of the same single target after rendering | Distinct targets sharing storage remain separate |
| `maxTotalThreadsPerThreadgroup` | Advertise a conservative ceiling of 768 subject to the compiled limit | A hard-coded request for 1,024 threads remains unchanged |
| `threadExecutionWidth` | Select the smallest supported width from the width mask | Shaders depending on a specific width need testing |

N grouped these changes, so its results cannot isolate their individual effects. M logged twelve BackBoard dispatch failures requesting 1,024 threads where the compiled shader allowed 768. We have no evidence tying those dispatches to the gear or clock dial. The next comparison should capture the same icon at the IconServices output and after composition to locate the first damaged stage.

[Next → Resource usage](performance.md)
