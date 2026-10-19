# lufus Architecture

## Overview

lufus is a cross-platform Qt 6 application for writing ISO/IMG images to USB drives. The architecture separates privileged operations (block device writes) from the user interface via `pkexec` + JSON IPC.

---

## Components

### 1. UI Layer — `src/ui/`

| Class | Purpose |
|-------|---------|
| `MainWindow` | Main window, coordination, starts write via `RootAuthority` |
| `DeviceSelector` | Device list, selection, risk assessment (`SystemDiskFilter`) |
| `ImageOptionsPanel` | ISO parameters: scheme, target, FS, cluster, label |
| `ProgressPanel` | Progress bar, speed, ETA, stage messages |
| `LogDock` / `LogDialog` | Operation log (Info/Warning/Error/Success levels) |
| `AboutDialog` / `BlockCheckDialog` | About / bad block check |
| `ChecksumDialog` | Image checksums (MD5/SHA-1/SHA-256), copy and compare with an expected value |
| `PersistencePanel` | Persistence option (`writable` file) for Ubuntu/Mint Live |
| `WindowsOptionsPanel` | "Customize Windows installation?" dialog — WUE options |
| `DownloadDialog` | Image download wizard (Windows/UEFI Shell): version→release→edition→language→architecture, progress, cancel |

---

### 2. System Core — `src/core/`

| Module | Purpose |
|--------|---------|
| `DeviceEnumerator` | `lsblk --json` + sysfs + mountinfo → device list with metadata; logical/physical sector size (`queue/{logical,physical}_block_size`, advanced format) |
| `SystemDiskFilter` | System disk protection (/, /boot, LVM/RAID/LUKS, swap) + internal disk warning |
| `MountInfo` | Parse `/proc/self/mountinfo` (mount points, ro/rw, btrfs, swap) |
| `RawWriter` | DD mode: byte-for-byte write, read-back verification, cancel, byte limit |
| `SecureErase` | Erase mode: overwrites the whole device with zeros or random data (`/dev/urandom`), unmounts first, progress and cancel |
| `AutorunFiles` | Extended volume label: `autorun.inf` (`[autorun]`, CRLF) + icon in the root of the content partition (ISO/Non bootable) |
| `BlockChecker` | Parallel block read (up to 32 threads), bad sector map, destructive mode |
| `PartitionTable` | MBR (4 primary), GPT (primary + backup), CRC32, mixed-endian GUID, hybrid MBR |
| `IsoImage` | ISO9660 PVD, El Torito boot catalog, hybrid MBR, content size estimation |
| `IsoLayout` / `IsoWriter` | Planning: Windows UEFI (ESP + main) / BIOS, **Linux Live single-volume** (single FAT32 partition, isEsp+wholeContent), **Non bootable** (one partition over the whole disk), GPT/MBR/hybrid write, ESP extraction, backup GPT, **NTFS + UEFI:NTFS** for Windows >4 GB, **full format** (`wipeRange` — wipes the partition area with zeros), read-back of what was written (`WriteVerifier`) |
| `FilesystemFormatter` | `mkfs.vfat/ntfs/ext4/exfat`, cluster validation, label, sector size (`sectorSize`, FAT32 `-s`), process execution |
| `MountGuard` | Safe unmount/mount, protected mount points, temp directories |
| `IsoExtractor` | libarchive (ISO9660) + bsdtar fallback, EFI prefix filter, path safety, UDF via 7z, extraction with transforms and WIM split |
| `IsoImageBuilder` | Synthetic ISO9660 for tests (path tables, nested dirs, both-endian) |
| `SyslinuxTool` / `BootloaderInstaller` / `GrubTool` | Linux Live BIOS bootloaders: Syslinux install (+`.c32` modules), staging to root and boot sector install, GRUB BIOS |
| `BootConfigPatcher` | Idempotent boot parameter patching (`persistent`, `CDLABEL` label) |
| `Persistence` | Create/clear the `writable` file (ext4, fallback ext2), size limits |
| `ImageChecksum` | Image checksums (MD5/SHA-1/SHA-256) in a single pass, with progress and cancel |
| `WriteVerifier` | Read-back after write: region comparison (partition tables, ready-made images) and partition filesystem signatures |

---

### 3. Windows Modifications (Phase 9) — `src/core/windows/`

| Module | Purpose |
|--------|---------|
| `WindowsImage` | Windows ISO detection: `sources/install.wim|esd`, `sources/boot.wim`, `ei.cfg`, build number, Win11 22H2+ flag |
| `WindowsUnattend` | Generate `autounattend.xml`: `LocalAccounts`, `ProtectYourPC=3`, locale, `RunSynchronousCommand` for SkuSiPolicy (LabConfig is **not** written here), `HideOnlineAccountScreens` |
| `RegistryHive` | Offline `SYSTEM` hive patch from `boot.wim` via `reged` (chntpw): extract → `.reg` import → verify |
| `WimTool` | `wimlib-imagex` wrapper: `info --xml`, `dir`, `extract`, `update` (in-place), path safety, timeouts, cancel |
| `WindowsCustomizer` | Orchestrator: input options → `TransformAction` plan (LabConfig, appraiserres rename, unattend in boot.wim or Panther), size increase estimation, target media size check |
| `WindowsApplier` | Execute WIM modifications on mounted partition: group by WIM, extract hive/unattend to temp dir, `RegistryHive::applyDwords`, `WimTool::update` once per image, cancel, verify |
| `UnattendOptions` | Persist/load Windows options (without password) in `QSettings` |

---

### 3a. Image download — `src/core/download/`

| Module | Purpose |
|--------|---------|
| `WindowsIsoCatalog` | Catalog of versions/releases/editions (productEditionId) and building of the Microsoft request chain URLs; constants (org_id, profile, instanceId); parsers for SKU/links/ov-df/UEFI Shell archs |
| `WindowsIsoService` | Async chain of Microsoft API requests (locale-check → ov-df → getsku → links), language merging, signals `languagesReady`/`linksReady`/`failed`; UEFI Shell branch without sessions |
| `HttpClient` (abstract) | GET interface with referer/no-redirect/callback — lets tests substitute the network |
| `QNetworkHttpClient` | Implementation on `QNetworkAccessManager` (UA, Referer, redirect policy) |
| `FileDownloader` | File download with progress/cancel, writes a temporary `.part` + rename |

**Transformation Plan (`TransformAction`)** is serialized into `WriteJob`, passed to the privileged worker via JSON stdin, and executed there:

- **InjectFile / ReplaceFile / DeleteFile / RenameFile** → via `IsoExtractor` during extraction (appraiserres, unattend on media)
- **InjectUnattend** (`injectIntoBootWim=true`) → `wimlib-imagex update` into `sources/boot.wim` at `/Autounattend.xml`
- **PatchRegistry** → extract `Windows/System32/config/SYSTEM` from `boot.wim` (index read from the WIM header via `WimTool::bootIndex()`, 0 → image 1), import `.reg` via `reged`, `wimlib-imagex update` back

**Unattend injection** (matching Rufus 4.15):
- if `boot.wim` exists and unattend has `<WindowsPE>` section → file placed in `boot.wim` as `/Autounattend.xml`
- otherwise → on media at `sources/$OEM$/$$/Panther/unattend.xml`
- `install.wim` is **never modified** (read-only)

**appraiserres.dll** — always: renamed to `appraiserres.bak`, empty file created in its place (disables appraiser entirely).

**LabConfig** (bypass TPM/Secure Boot/RAM/CPU/Storage): five DWORDs in `HKLM\SYSTEM\Setup\LabConfig` — `BypassTPMCheck`, `BypassSecureBootCheck`, `BypassRAMCheck`, `BypassCPUCheck`, `BypassStorageCheck` = 1.

**Offline account bypass**: `LocalAccounts` in unattend + `HideOnlineAccountScreens=1` (documented Microsoft) + legacy `BypassNRO=1`.

---

### 4. Privileged Worker — `src/main.cpp` + `RootAuthority`

```
┌─────────────────────────────────────────────────────────────┐
│                      MainWindow (UI)                        │
│  - builds WriteJob (including transforms + reserve)         │
│  - prepareWindowsCustomization() → dialog, plan             │
│  - RootAuthority.start(job)                                 │
└──────────────────────┬──────────────────────────────────────┘
                       │ pkexec + JSON stdin/stdout
                       ▼
┌─────────────────────────────────────────────────────────────┐
│                    runPrivilegedWorker()                    │
│  - Revalidation: canonical path, S_ISBLK, mandatory match   │
│    against enumeration (lsblk) + SystemDiskFilter           │
│  - ISO:  IsoWriter::run(job, progress_cb, cancel_cb)        │
│  - Non bootable: IsoWriter::runFormat(job, ...)             │
│  - DD:   RawWriter::run(opts, progress_cb, cancel_cb)       │
│  - Erase: SecureErase::run(opts, progress_cb, cancel_cb)    │
│  - JSON events: progress (stage, percent|done/total,        │
│    speed, msg), done / error / cancelled                    │
└─────────────────────────────────────────────────────────────┘
```

**JSON Protocol (stdout):**
```json
{"event":"progress","stage":"analysing","percent":0,"speed":0,"message":"Reading image...","device":"/dev/sdb"}
{"event":"progress","stage":"writing","done":524288000,"total":4294967296,"speed":31457280,"device":"/dev/sdb"}
{"event":"progress","stage":"erasing","done":1048576000,"total":16000000000,"speed":42000000,"device":"/dev/sdb"}
{"event":"done","written":123456789,"total":123456789,"verified":true,"device":"/dev/sdb"}
{"event":"error","message":"...","device":"/dev/sdb"}
{"event":"cancelled","written":123456789,"device":"/dev/sdb"}
```

The stage (`stage`) comes from the real write phase (`Stage.kind`), not derived
from the percentage. On a cancelled write the worker unmounts the device and
wipes the first and last 1 MiB so the partial image cannot boot (the same
applies in DD mode — after the first written page). In Erase mode no rollback is
needed: cancelling leaves the already overwritten range erased (which is the
goal), the worker only reports a `cancelled` event with the written byte count.

---

### 5. Tests — `tests/`

| File | Coverage |
|------|----------|
| `tst_core.cpp` | CRC32 known values, GPT mixed-endian GUIDs, CRC with zeroed field |
| `tst_devices.cpp` | DeviceEnumerator (lsblk JSON, mountinfo), SystemDiskFilter decisions |
| `tst_deviceselector.cpp` | UI: system disk visible but not selectable |
| `tst_rawwriter.cpp` | DD: limits, write/read-back, verify, cancel, block check |
| `tst_blockcheck.cpp` | BlockChecker: map, destructive, progress, cancel |
| `tst_isomode.cpp` | ISO: PVD/El Torito/hybrid parse, GPT round-trip, layout UEFI/BIOS, extractor + prefix, FS validation, extractor transforms, NTFS+UEFI:NTFS layout, WIM split |
| `tst_windowsinfo.cpp` | Windows ISO detection (WIM/ESD, ei.cfg formats, build number, 25H2/26H2 idwbinfo) |
| `tst_wimtool.cpp` | wimlib: info/dir/extract/update round-trip on synthetic WIM |
| `tst_registry.cpp` | reged import/export round-trip on synthetic REGF hive (+ real SYSTEM hive via env) |
| `tst_windowsunattend.cpp` | XML structure, escaping, well-formedness, PE section detection, locale component |
| `tst_windowscustomizer.cpp` | Action plan, reserve, warnings, needsWimTools |
| `tst_windowsoptionspanel.cpp` | UI validation, save/load, password only in memory |
| `tst_i18n.cpp` | Translation catalogs, contexts, resources |
| `tst_syslinux.cpp` | Syslinux: install, modules, CDLABEL patch, BIOS bootloader |
| `tst_persistence.cpp` | Persistence: creation of `writable`, size limits, boot config patch |
| `tst_checksum.cpp` | Checksums: MD5/SHA-1/SHA-256 reference vectors, cancel, progress, algorithm detection |

---

## Data Flow (ISO Write)

```
User selects ISO + USB
        │
        ▼
MainWindow.currentJob() → WriteJob
        │
        ▼
prepareWindowsCustomization()  ── Windows ISO? ── dialog → plan (transforms, reserve)
        │
        ▼
RootAuthority.start(job) → pkexec lufus --privileged-worker
        │
        ▼ stdin: JSON WriteJob
runPrivilegedWorker()
        │
        ├─ Revalidation (path, device, SystemDiskFilter)
        ▼
IsoWriter::run(job, progress, cancel)
        │
        ├─ IsoImage::inspect() → PVD, El Torito, hybrid, content size
        ├─ IsoLayoutPlanner::plan() → partitions (ESP + main / single) + reserve
        ├─ buildTables() → GPT/MBR + hybrid MBR + backup GPT
        ├─ writeAt(0, tables) → partition table
        ├─ For each partition:
        │    partitionPath() → /dev/sdXN
        │    waitForPartitionNode()
        │    mkfs.* (Fat32/NTFS/exFAT/ext4)
        │    mount → IsoExtractor::extract/extractWithTransforms(prefix="EFI" for ESP)
        │    sync → umount
        │    **WIM patch** (if needsWimTools): WindowsApplier::applyWimActions()
        ▼
Result {ok, bytesWritten, log, warnings}
        │
        ▼ stdout JSON events
RootAuthority parses → MainWindow signals (progress, log, finished)
```

---

## Key Design Decisions

| Area | Decision |
|------|----------|
| **Privileges** | `pkexec` + JSON IPC; privileged process holds no UI |
| **GPT GUID** | Mixed-endian (Data1/2/3 LE, Data4 BE), always 16 bytes |
| **Both-endian ISO9660** | LE-first (offset), BE-second (offset+4/2) — fixed for libarchive |
| **GPT Backup** | 33 sectors at end of disk (entries + header), same Disk GUID |
| **Hybrid MBR** | Merge 440 bytes bootstrap + partition entries for BIOS boot |
| **ESP Extraction** | Separate FAT32 partition (512 MiB), prefix="EFI" |
| **DD Verify** | Read-back chunked compare, first mismatch offset |
| **Block Check** | Parallel `pread` (32 threads), destructive overwrite mode |
| **Path Safety** | libarchive `ARCHIVE_EXTRACT_SECURE_*`, prefix filter, `AE_IFREG` only |
| **WIM Update** | In-place (`wimlib-imagex update`), metadata preserved, no full rewrite |
| **SYSTEM Hive** | Extracted from boot.wim, patched via reged, put back — no host temp WIM file |
| **unattend** | Single XML with all options; path (boot.wim vs Panther) by PE-section presence |
| **appraiserres** | Rename + zero-file — like Rufus |
| **Windows >4 GB** | **Auto: NTFS + UEFI:NTFS** (GPT: content=Basic Data, bootloader=ESP; MBR: content=0x07, ESP=0xEF). If **FAT32 explicitly chosen** — on-the-fly WIM split (`install.swm` < 4 GB) in `/tmp` → `sources/` |
| **Linux Live** | UEFI: **single-volume FAT32** (ESP+LiveOS on one partition, Basic Data type). BIOS: Syslinux (.c32 modules); for GRUB-only (openSUSE) — GRUB BIOS (`grub-install --target=i386-pc` to the whole disk), tested on hardware. Persistence: `writable` file (ext4/ext2) at FAT32 root |
| **Theme** | QSS + runtime dark/light/system switching, QSettings persistence |
| **Image download** | Microsoft catalog hard-coded (like Fido), async request chain; `HttpClient` is an abstraction for tests; UEFI Shell pulled from GitHub |
| **i18n** | lupdate + lrelease, English = source, Russian in `.ts`, runtime switch |

---

## Build & Dependencies

```
CMake 3.21+, Qt 6.2+ (Core, Gui, Widgets, Concurrent, Test)
libarchive, Threads
util-linux (lsblk, mount, umount, sync, udevadm), polkit (pkexec)
dosfstools (mkfs.vfat), ntfs3g (mkfs.ntfs), exfatprogs (mkfs.exfat), e2fsprogs (mkfs.ext4/ext2)
wimlib (wimlib-imagex), chntpw (reged) — for Windows modifications
syslinux (syslinux/extlinux), grub2 (grub-install/grub-mkimage) — Linux Live BIOS bootloaders
p7zip (7z) — Windows UDF images, libarchive/bsdtar — ISO9660
```

**Nix:** `flake.nix` + `default.nix` (stable nixos-26.05, no unstable)

---

## Testing

```bash
nix develop
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
```

All 15 test suites green.

---

## Packaging (.deb)

Script `scripts/build-deb.sh`:
- Built in an Ubuntu 22.04 container (glibc 2.35) via `dpkg-buildpackage` + `debhelper` — compatible with Ubuntu 22.04+ and Debian 12+
- `debian/rules` relies on the CMake `install()` rules (binary, `.desktop`, metainfo, polkit policy, man page, icon)
- External helpers (wimlib, 7z, reged, `mkfs.*`, syslinux, GRUB) are declared in `Depends` and pulled in automatically
- Result: `build-deb/lufus_<version>-1_amd64.deb`

---

## Future Work

- Legacy BIOS boot (hybrid MBR / Syslinux / GRUB BIOS) on old hardware
- Flash drive with bad sectors → BlockChecker
- Various filesystems (FAT32/NTFS/exFAT/ext4): write/read, manual cluster size
- Real persistence session (Ubuntu/Mint) on hardware
- Auto-update (version check on GitLab)