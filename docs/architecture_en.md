# lufus Architecture

## Overview

lufus is a cross-platform Qt 6 application for writing ISO/IMG images to USB drives. Architecture separates privileged operations (block device writes) from the UI via `pkexec` + JSON IPC.

---

## Components

### 1. User Layer (UI) — `src/ui/`

| Class | Purpose |
|-------|---------|
| `MainWindow` | Main window, coordination, starts write via `RootAuthority` |
| `DeviceSelector` | Device list, selection, risk assessment (`SystemDiskFilter`) |
| `ImageOptionsPanel` | ISO params: scheme, target, FS, cluster, label |
| `ProgressPanel` | Progress bar, speed, ETA, stage messages |
| `LogDock` / `LogDialog` | Operation log (Info/Warning/Error/Success levels) |
| `AboutDialog` / `BlockCheckDialog` | About / bad block check dialogs |

---

### 2. System Core — `src/core/`

| Module | Purpose |
|--------|---------|
| `DeviceEnumerator` | `lsblk --json` + sysfs + mountinfo → device list with metadata |
| `SystemDiskFilter` | System disk protection (/, /boot, LVM/RAID/LUKS, swap) + internal disk warning |
| `MountInfo` | Parses `/proc/self/mountinfo` (mount points, ro/rw, btrfs, swap) |
| `RawWriter` | DD mode: byte copy, read-back verify, cancel, byte limit |
| `BlockChecker` | Parallel block read (up to 32 threads), bad sector map, destructive mode |
| `PartitionTable` | MBR (4 primary), GPT (primary + backup), CRC32, mixed-endian GUIDs, hybrid MBR |
| `IsoImage` | ISO9660 PVD parse, El Torito boot catalog, hybrid MBR, content size |
| `IsoLayout` / `IsoWriter` | UEFI (ESP + main) / BIOS planning, GPT/MBR/hybrid write, ESP extract, backup GPT |
| `FilesystemFormatter` | `mkfs.vfat/ntfs/ext4/exfat`, cluster validation, label, process exec |
| `MountGuard` | Safe unmount/mount, protected paths, temp dirs |
| `IsoExtractor` | libarchive (ISO9660) + bsdtar fallback, EFI prefix filter, path safety |
| `IsoImageBuilder` | Synthetic ISO9660 for tests (path tables, nested dirs, both-endian) |

---

### 2. Privileged Worker — `src/main.cpp` + `RootAuthority` / `WriteWorker`

```
┌─────────────────────────────────────────────────────────────┐
│                      MainWindow (UI)                        │
│  - assembles WriteJob                                       │
│  - RootAuthority.start(job)                                 │
└──────────────────────┬──────────────────────────────────────┘
                       │ pkexec + JSON stdin/stdout
                       ▼
┌─────────────────────────────────────────────────────────────┐
│                    runPrivilegedWorker()                    │
│  - Revalidation: image path, device, SystemDiskFilter      │
│  - ISO:  IsoWriter::run(job, progress_cb, cancel_cb)       │
│  - DD:   RawWriter::run(opts, progress_cb, cancel_cb)      │
│  - JSON events: progress (stage, done/total/speed/msg)     │
│    done / error                                             │
└─────────────────────────────────────────────────────────────┘
```

**JSON protocol (stdout):**
```json
{"event":"progress","stage":"analysing","done":0,"total":100,"speed":0,"message":"Reading image...","device":"/dev/sdb"}
{"event":"done","written":123456789,"total":123456789,"verified":true,"device":"/dev/sdb"}
{"event":"error","message":"...","device":"/dev/sdb"}
```

---

### 4. Tests — `tests/`

| File | Coverage |
|------|----------|
| `tst_core.cpp` | CRC32 known values, GPT mixed-endian GUIDs, CRC with zeroed field |
| `tst_devices.cpp` | DeviceEnumerator (lsblk JSON, mountinfo), SystemDiskFilter decisions |
| `tst_deviceselector.cpp` | UI: system disk visible but not selectable |
| `tst_rawwriter.cpp` | DD: limits, write/read-back, verify, cancel, block check |
| `tst_blockcheck.cpp` | BlockChecker: map, destructive, progress, cancel |
| `tst_isomode.cpp` | ISO: PVD/El Torito/hybrid parse, GPT round-trip, layout UEFI/BIOS, extractor + prefix, FS validation |

---

## Data Flow (ISO write)

```
User selects ISO + USB
        │
        ▼
MainWindow.currentJob() → WriteJob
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
        ├─ IsoLayoutPlanner::plan() → partitions (ESP + main / single)
        ├─ buildTables() → GPT/MBR + hybrid MBR + backup GPT
        ├─ writeAt(0, tables) → partition table
        ├─ For each partition:
        │    partitionPath() → /dev/sdXN
        │    waitForPartitionNode()
        │    mkfs.* (Fat32/NTFS/exFAT/ext4)
        │    mount → IsoExtractor::extract(prefix="EFI" for ESP)
        │    sync → umount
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
| **GPT Backup** | 33 sectors at disk end (entries + header), same Disk GUID |
| **Hybrid MBR** | Merge 440 bytes bootstrap + partition entries for BIOS boot |
| **ESP extraction** | Separate FAT32 partition (512 MiB), prefix="EFI" |
| **DD verify** | Chunked read-back compare, first mismatch offset |
| **Block check** | Parallel `pread` (32 threads), destructive overwrite mode |
| **Path safety** | libarchive `ARCHIVE_EXTRACT_SECURE_*`, prefix filter, `AE_IFREG` only |
| **Theme** | QSS + runtime dark/light/system switching (planned) |

---

## Build & Dependencies

```
CMake 3.21+, Qt 6.2+ (Core, Gui, Widgets, Concurrent)
libarchive, Threads
util-linux, gptfdisk, dosfstools, ntfs3g, exfatprogs, e2fsprogs, udisks, polkit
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

All 6 test suites, 27 tests — green.

---

## AppImage

Script `scripts/build-appimage.sh`:
- Builds via `cmake --install DESTDIR=AppDir`
- Excludelist: glibc, libstdc++, libgcc, libpthread, librt, libdl, libm, ld-linux
- `appimagetool deploy --exclude-file` (Docker fallback)
- Output: `lufus-<version>-x86_64.AppImage`

---

## Future Work (Phase 8)

- i18n (ru/en), runtime theme switching
- QSettings (window state, device list)
- Error log file + crash dump
- Real hardware testing (UEFI, BIOS, blank media)