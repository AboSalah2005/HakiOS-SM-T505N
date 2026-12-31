[Home](../README.md) / Source and build guide

# Source export, build inputs and installation

This repository publishes the HakiOS changes and custom board code that can be separated from the large upstream trees. It contains source patches, selected HakiOS loader and kernel additions, the SM-T505N board description, A610/UI/touch/storage code, tests, measurements and local build helpers. It does **not** contain Apple's complete XNU/Darwin source tree, an iOS image, an IPSW, a Cryptex, a dyld cache, Qualcomm or touch firmware, prebuilt UEFI payloads, or an Odin archive.

The source export is not a one-command firmware builder. A complete HakiOS boot image also depends on matching upstream trees, the supported toolchains and locally supplied device inputs. The published build scripts produce reviewable components and do not flash the tablet.

## Source layout

| Directory | Contents |
|---|---|
| `src/patches/hakios.patch` | Changes against the pinned HakiOS XNU/loader fork |
| `src/patches/series/` and `src/xnu/` | Small guarded source edits for the R18 XNU tree; base and result hashes prevent application to a different source revision |
| `src/patches/metal-tree.patch`, `src/patches/mu.patch` | Metal and Mu-Silicium changes, separated from their upstream projects |
| `src/loader/`, `src/board/` | XNULOADER additions and the gta4l board source. Device GPT values are build-local, not published |
| `src/gpu/`, `src/port/A610/` | Adreno 610 path, power/clock helpers, allocator and command validation code, and host-side test sources |
| `src/ui/`, `src/metal/` | BackBoard/framebuffer integration, LaunchServices RAM helper, FP16 support and Metal plugin source |
| `src/touch/`, `src/storage/`, `src/performance/` | Touch event/transport changes, read-only UFS interface and CPU accounting; touch firmware bytes are deliberately absent |
| `src/additions/` | Build configuration and small HakiOS source additions |
| `src/notices/` | License and attribution material for exported source |
| `evidence/`, `docs/`, `assets/` | Selected measurements, project history, diagrams and user-provided photographs |

Large upstream source files are not copied into the repository. They are fetched from their respective open-source projects and changed by the patch files. `src/inputs.json` records only lengths and SHA-256 hashes for local binary inputs; it cannot reconstruct those inputs.

## Prerequisites

- Windows 11 with WSL 2 and Ubuntu 24.04, or a comparable Linux build host.
- Git, Python 3.10+, Clang/LLVM 20, LLD, `make`, `cc`, `strip`, and `sha256sum`.
- The exact upstream repositories and their build dependencies listed below. Do not substitute newer revisions without revalidating the patches.
- A local iOS 24B119 build tree and target-specific inputs only for the steps that consume them. Keep all such files outside Git.

```sh
git clone https://github.com/AboSalah2005/HakiOS-SM-T505N.git
cd HakiOS-SM-T505N
```

The base for `src/patches/hakios.patch` is HakiOS XNU fork commit `e72c3edd61e1fde30a1588fabdfb6c00b97b861e`. `src/patches/metal-tree.patch` was produced from the same fork at `62e09f850f1f713192228cb9031da256033ede93`; it has no overlapping paths with the main patch and was separately checked against the e72 tree. The UEFI patch applies to [`gta4lunix/Mu-Silicium`](https://github.com/gta4lunix/Mu-Silicium) commit `4a6084d995c1f60f371ba621d592d864eb737b8a`. Check out these revisions before applying their patch. The XNU line-edit series is guarded against the local R18 source hashes recorded in each JSON file; a mismatch is a hard stop, not a warning.

## Prepare private inputs

Keep all locally generated files under `.local/`; `.gitignore` excludes that directory. Never place a full device tree dump, serial, account data, firmware blob or image in a commit.

1. For the loader identity, generate `.local/include/identity.h` from a device tree that you are authorized to use. Follow the `mkidentity.py` workflow in the pinned HakiOS loader tree. Do not copy an Apple product identity into the public tree.
2. Provide the exact local A610 reference inputs and touch firmware as `.local/ref_meta.bin`, `.local/ref_zap.bin`, `.local/ref_sqe.bin` and `.local/ntfw.bin`. Each is checked against the published length and SHA-256 before use:

   ```sh
   python3 tools/inputs.py gpu
   python3 tools/inputs.py touch
   ```

   These checks only confirm a matching private input; they do not grant redistribution rights.
3. For the LaunchServices probe, point to the local arm64e cache. The tool reads only the 32-byte probe at offset 26,684 and verifies its digest:

   ```sh
   python3 tools/inputs.py cache --cache /path/to/dyld_shared_cache_arm64e.01
   ```

4. Supply the locally built system-image UUID and locally verified GPT type/unique GUIDs and LBA layout to generate private headers. Do not reuse a layout from another tablet:

   ```sh
   python3 tools/inputs.py image --image-id YOUR_LOCAL_IMAGE_UUID
   python3 tools/inputs.py partition \
     --type-guid YOUR_GPT_TYPE_GUID --unique-guid YOUR_DEVICE_PARTITION_GUID \
     --first-lba FIRST --last-lba LAST --write-first WRITE_FIRST \
     --write-end WRITE_END --block-size 512
   ```

`partition.h` is an opt-in, local build input. The public loader build command below defines `HAKIOS_DISABLE_PARTITION_WRITES`; a generated header does not enable writes. The `src/board/board.dts` storage values are zeroed placeholders and must be filled from the same verified local layout before using that description in a separate UEFI build.

## Build and validate components

Run host-side tests first. They do not need an attached tablet and do not write partitions:

```sh
python3 -m py_compile tools/*.py src/host/*.py
python3 tools/check_publishable.py
bash tools/test.sh
```

To compile the kernel overlay objects, first build the pinned R18 XNU tree using its own documented toolchain/dependency setup. The compile database must contain the `DEVELOPMENT_ARM64_BCM2837` object commands expected by this port. Then set paths to that prepared tree and the matching XNU dependency tools:

```sh
export XNU_TREE="$HOME/xnu-12377-r18"
export XNU_DEPS="$HOME/xnu-deps"
python3 tools/kernel.py
```

`tools/kernel.py` verifies each edited file's base hash, applies the stored insertions to a private output copy under `.local/kernel`, compiles the port objects and verifies that every link input exists. It does not overwrite the upstream source. Link the output with:

```sh
bash tools/link.sh
```

For the standalone loader component, use LLVM/LLD and first generate the local identity and partition headers described above:

```sh
bash tools/loader.sh
```

This emits two EFI images in `.local/`; it does not install either image. The Metal plugin build additionally requires the pinned HakiOS Metal source tree, a matching iOS SDK and `ldid`:

```sh
export METAL_TREE="$HOME/hakios-metal"
export IOS_SDK="$HOME/iPhoneOS.sdk"
export LDID=ldid
bash src/metal/build.sh
```

Each source patch is built against a pinned base. Apply `src/patches/hakios.patch` to the e72 HakiOS fork checkout, then apply `src/patches/metal-tree.patch` there; their paths do not overlap. Apply `src/patches/mu.patch` to the separate pinned Mu-Silicium checkout. Do not combine them by copying files over an arbitrary current checkout. The Mu patch preserves the source tree's CRLF context; do not run it through a newline-normalizing formatter. Review `git diff --check`, each patch's file list and each upstream license before building.

## Install and test safely

There is no flashable image in this repository and no automatic installer. To test the current R31N baseline, reproduce the external build inputs and run the host tests above, then use the loader's RAM-only XNUP transfer path with a payload whose hash and loader ABI match the evidence entry. `src/host/run_ram.py` is intentionally pinned to that known R31N payload and to its matching resident-cache input; it refuses mismatched files and expects a loader that advertises the matching USB health, ABI and power preflight values.

```powershell
python .\src\host\run_ram.py --check
python .\src\host\run_ram.py --ram
```

`--check` performs preflight checks only. `--ram` transfers and starts the payload in memory. A RAM run is temporary, may reboot the tablet, and is not an install. The script never issues an Odin command or asks the loader to write a persistent partition. Do not use it with an unverified or modified loader. The device must be on the matching XNULOADER screen and connected through a stable direct data cable.

The historical Odin files mentioned in the engineering journal are **not** included. BOOT, USERDATA, PIT, repartitioning and recovery are outside this repository's installation procedure. A successful Odin `PASS` only means Odin accepted a transfer; it does not prove that the kernel, graphics, storage or touchscreen works.

## Current validation status

Host-side tests cover address translation, page tables, command submission, queue/ring handling, touch parsing and selected UI/cache logic. They cannot prove that the Adreno GPU runs the complete SpringBoard workload. The last published physical comparison reached Home Screen and Settings, but still had interaction delays and damaged icon artwork. R31N did not have enough final USB capture to establish sustained responsiveness. See [the results](results.md) and [the validation protocol](validation.md) for exact evidence and open failures.

[License and source notes](../src/notices/NOTICE.md) · [Project status](english.md) · [Evidence index](sources.md)
