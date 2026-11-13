<p align="center">
  <img src="assets/Lufus.jpg"  alt="lufus logo">
</p>

<h1 align="center">lufus — Native ISO/IMG to USB Writer for Linux</h1>

<p align="center">
  <img src="https://img.shields.io/badge/Version-1.3.1-blue?style=flat-square" alt="Version">
  <img src="https://img.shields.io/badge/License-GPL--3.0--or--later-green?style=flat-square" alt="License">
  <img src="https://img.shields.io/badge/OS-Linux-orange?style=flat-square&logo=linux&logoColor=white" alt="OS">
  <img src="https://img.shields.io/badge/Language-C%2B%2B_17/Qt_6-blue?style=flat-square&logo=c%2B%2B&logoColor=white" alt="Language">
  <a href="https://altlinux.space/dark-siders/lufus"><img src="https://img.shields.io/badge/Forgejo-altlinux.space-609926?style=flat-square&logo=forgejo&logoColor=white" alt="Forgejo"></a>
  <a href="https://altlinux.space/dark-siders/lufus/src/branch/main/README.md"><img src="https://img.shields.io/badge/🇷🇺_Русский-blue?style=flat-square" alt="Russian"></a>
</p>

---

**lufus** — native cross-platform Rufus-like utility for Linux. Writes ISO and IMG images to USB drives with partition scheme (MBR/GPT), target system (BIOS/UEFI), filesystem (FAT32/NTFS/exFAT/ext4), raw DD mode, and bad block verification.

> **Important:** lufus is an independent project. Not affiliated with Rufus/Akeo and does not use their trademarks. Icon, name and branding are original.

---

## Features

| Category | Details |
|----------|---------|
| **Write Modes** | ISO (partition + extract), DD-RAW (bit-for-bit copy), Non bootable (partition and format only), Windows To Go (portable Windows 10/11), Secure erase (overwrite with zeros or random data) |
| **Partition Schemes** | MBR (4 primary), GPT (with backup GPT) |
| **Target Systems** | BIOS (legacy), UEFI (with ESP), hybrid images |
| **Windows Support** | Windows 10 / 11 (tested: 24H2, 25H2, 26H2) |
| **Image Download** | Built-in downloader: official Windows ISOs (10/11) and UEFI Shell (from GitHub) |
| **Filesystems** | FAT32, NTFS, exFAT, ext4 (with cluster size validation) |
| **Persistence** | `writable` file (ext4/ext2) for Ubuntu/Mint Live, 1–4032 MiB |
| **Windows >4 GB** | Auto: NTFS + UEFI:NTFS; if FAT32 chosen — on-the-fly WIM split (`install.swm`) |
| **Linux Live** | UEFI: single-volume FAT32; BIOS: Syslinux/GRUB |
| **Protection** | System disk blocking, LVM/RAID/LUKS, active swap; confirmation for internal disks |
| **Media Check** | Read/write block test, destructive mode, bad sector map |
| **UI** | Qt 6 Widgets, Rufus-like layout, dark/light/system theme |
| **Privileges** | `pkexec` + polkit, privileged worker via JSON stdin/stdout |

> [!WARNING] DD Mode is dangerous!
> Bit-for-bit copy overwrites EVERYTHING on target without structure validation. Use only for pre-partitioned disk images (`.img`, `.dd`, `.raw`, `.vhd`, `.vmdk`) or disk cloning.

---

## Feature Status

Legend: ✅ — implemented and verified on real hardware; 🟡 — implemented but not yet verified on hardware; ❌ — not planned; — not implemented.

| Feature | Status | Note |
|---------|--------|------|
| ISO write (partition + extract) | ✅ | |
| DD-RAW + verification | ✅ | |
| Non bootable (format only) | ✅ | |
| Quick and full format | ✅ | Full wipes the partition area with zeros before mkfs (ISO and Non bootable) |
| Advanced format (512e/4Kn) | ✅ | Logical sector auto-detected, cluster aligned to the sector; 4Kn warns (display verified via null_blk) |
| Secure erase (zeros/random data) | ✅ | Confirmation is mandatory; no data is left on the device |
| MBR and GPT | ✅ | |
| BIOS and UEFI targets | ✅ | |
| FAT32 / NTFS / exFAT | ✅ | |
| ext4 | ✅ | Fedora Everything, GPT + UEFI, 4 KB cluster |
| FAT32 64 KB cluster (Nintendo Switch) | ✅ | |
| Volume label and icon (`autorun.inf` + `.ico`) | ✅ | ISO and Non bootable: Windows Explorer shows the label and the icon |
| Image checksums (MD5/SHA-1/SHA-256) | ✅ | |
| Verify after ISO write | ✅ | |
| Windows 10/11: unattend, bypasses, local account | ✅ | |
| Windows >4 GiB: NTFS + UEFI:NTFS | ✅ | |
| Windows >4 GiB: FAT32 + split WIM | ✅ | |
| Linux Live: UEFI single-volume | ✅ | |
| Linux Live: BIOS (Syslinux) | ✅ | |
| Linux Live: BIOS (GRUB) | ✅ | GRUB-only Live (openSUSE tested on hardware) |
| Persistence (`writable`, casper) | ✅ | Ubuntu/Mint Live: session survives reboots |
| Persistence (live-boot, Debian Live) | ✅ | Separate ext4 `persistence` partition + `persistence.conf`; BIOS and UEFI |
| Bad block check | ✅ | Verified on healthy media; not yet on a failing USB drive |
| System disk protection | ✅ | |
| Built-in Windows ISO download | ✅ | |
| Built-in UEFI Shell download | ✅ | |
| Themes (dark/light/system) | ✅ | |
| Localization ru/en | ✅ | |
| Full CLI write mode (no GUI) | ✅ | ISO/DD/Non bootable/Erase/WTG, Windows options, `--list-editions`, `--dry-run`, JSON; verified on hardware |
| `.deb` package | ✅ | |
| `.rpm` package (Fedora) | ✅ | `scripts/build-rpm.sh` + rpmbuild in a Fedora 42 container (Docker); the package builds and installs |
| NixOS package | ✅ | |
| GitLab CI: flake check, build, tests | ✅ | |
| Save log from the main window | ✅ | |
| Cleanup on cancelled write | ✅ | Unmounts the device and wipes the first/last 1 MiB |
| FreeDOS / MS-DOS | ❌ | Not planned (deliberate out-of-scope: vendoring binary files, no package in nixpkgs) |
| Windows To Go | ✅ | Portable Windows 10 and 11 (GPT + UEFI): WIM applied to an NTFS partition, own BCD via `hivexsh`; tested on hardware |
| Auto-update | ✅ | Checks altlinux.space (Forgejo) releases on startup (can be disabled) and via the "Updates" button; banner with a link to the release |

---

## Installation

### NixOS / nix (recommended)

```bash
# Build and run
nix run git+https://altlinux.space/dark-siders/lufus

# Or locally
git clone https://altlinux.space/dark-siders/lufus.git
cd lufus
nix build .#lufus
./result/bin/lufus
```

### Build from source (CMake)

```bash
git clone https://altlinux.space/dark-siders/lufus.git
cd lufus
cmake -S . -B build -G Ninja
cmake --build build
./build/lufus
```

**Dependencies:** Qt 6 (Core, Gui, Widgets, Concurrent, Network), libarchive, util-linux, dosfstools, ntfs3g, exfatprogs, e2fsprogs, polkit; for Windows — wimlib, chntpw; for Linux Live — syslinux, grub2; for UDF — p7zip (7z).

---

## Usage

1. **Select image** — `SELECT` button (`.iso`, `.img`, `.dd`, `.raw`, `.vhd`, `.vmdk`) or the built-in downloader (`Download` button next to `SELECT`)
2. **Select USB drive** — from device list (system disks protected)
3. **Configure options** (ISO mode):
   - Partition scheme: MBR / GPT
   - Target system: BIOS / UEFI
   - Filesystem: FAT32 / NTFS / exFAT / ext4
   - Cluster size / volume label
4. **Click READY → CANCEL** to cancel
5. **Enter password** (pkexec) — write starts with progress and log

### Modes

| Mode | Description |
|------|-------------|
| **ISO** | Parses ISO9660/El Torito, creates partitions, formats FS, extracts content (ESP for UEFI) |
| **DD-RAW** | Bit-for-bit image copy to media (read-back verification) |
| **Non bootable** | Partitioning and formatting without an image |
| **Secure erase** | Overwrite with zeros or random data |
| **Windows To Go** | Portable Windows 10/11 (GPT + UEFI) |

---

## CLI (Headless Writing)

The same binary can write images entirely without a window: if the arguments
contain at least one write option (`--image`/`--iso`, `--device`, `--mode`,
`--list-editions`), no GUI is created. As root (`sudo`) the worker runs
directly, otherwise through `pkexec`. The examples below use an installed
`lufus`; from the repository use `./result/bin/lufus` (Nix) or `./build/lufus`.

### Find the device

```bash
lsblk -o NAME,SIZE,MODEL,TRAN,MOUNTPOINTS
lufus --list-devices               # system disks are hidden
lufus --list-devices --all-devices # include internal disks
```

Replace `/dev/sdX` below with the device that has `TRAN=usb`.

### Writing

```bash
# ISO: Windows 11, GPT + UEFI + NTFS, bypasses and a local account
sudo lufus --device /dev/sdX --image /path/win11.iso --mode iso \
    --scheme gpt --target uefi --fs ntfs --label WIN11 \
    --win-bypass --win-user User --yes

# ISO: Linux (MBR + BIOS + FAT32)
sudo lufus --device /dev/sdX --image /path/linux.iso --mode iso \
    --scheme mbr --target bios --fs fat32 --label LINUX --yes

# DD: byte-for-byte write of a ready-made image
sudo lufus --device /dev/sdX --image /path/image.img --mode dd --yes

# Non bootable: partitioning and filesystem without an image
sudo lufus --device /dev/sdX --mode format --fs ntfs --label DATA --yes

# Secure erase with random data
sudo lufus --device /dev/sdX --mode erase --erase-random --yes

# Windows To Go: list editions first, then write
lufus --image /path/win11.iso --list-editions
sudo lufus --device /dev/sdX --image /path/win11.iso --mode wtg \
    --wim-index 2 --wtg-user User --yes
```

### Checks and Automation

```bash
# Full help and the man page
lufus --help
man lufus

# Dry run: print the prepared job, write nothing
lufus --device /dev/sdX --image /path/image.iso --mode iso --dry-run

# JSON events on stdout without progress (for scripts)
sudo lufus --device /dev/sdX --image /path/image.iso --mode iso \
    --json --quiet --yes

# List Windows editions in the image without writing
lufus --image /path/win11.iso --list-editions
```

Main options: `--fs fat32|ntfs|ext4|exfat`, `--scheme mbr|gpt`,
`--target bios|uefi`, `--cluster <bytes|auto>`, `--label <text>`,
`--full-format`, `--persistence <MiB>`, `--extended-label`,
`--verify`/`--no-verify`, `--allow-internal`, `--yes`. Windows:
`--win-bypass`, `--win-user`, `--win-password`, `--win-telemetry`,
`--win-sku-si-policy`. Windows To Go: `--wim-index`, `--wtg-user`,
`--wtg-password`, `--wtg-no-bypass`, `--wtg-disable-telemetry`.

Without `--yes` the terminal asks you to type `yes`; in a non-interactive
session the write is refused. Exit codes: `0` success, `1` arguments,
`2` image or job, `3` device limits, `4` write failure, `5` device refused,
`130` cancelled. See [docs/usage_en.md](docs/usage_en.md) for details.

---

## Screenshots

| Windows 11 write example | Windows 11 options | DD mode example | Linux Mint |
|:---:|:---:|:---:|:---:|
| ![General](assets/screens/General.png) | ![Win11](assets/screens/Win11.png) | ![Win11_function](assets/screens/Win11_function.png) | ![Mint](assets/screens/Mint.png) |
| *Main window: writing Windows 11* | *Bypass options* | *Raw DD mode* | *Writing Linux Mint* |

---

## Package Builds

### .deb

```bash
# Build the package (Ubuntu 22.04 container, dpkg-buildpackage + debhelper)
./scripts/build-deb.sh

# Do not clean build-deb before building
./scripts/build-deb.sh --no-clean
```

The package is built in an Ubuntu 22.04 container (glibc 2.35), so the `.deb` is
compatible with Ubuntu 22.04+ and Debian 12+. Result —
`build-deb/lufus_<version>-1_amd64.deb`. External helpers (wimlib, 7z, reged,
mkfs.\*, syslinux, GRUB) are declared in the package `Depends` and pulled in
automatically. Docker access is required to build.

Install: `sudo apt install ./build-deb/lufus_<version>-1_amd64.deb`.

### .rpm (Fedora)

```bash
# Build the package (Fedora container, rpmbuild)
./scripts/build-rpm.sh

# Do not clean build-rpm and skip tests
./scripts/build-rpm.sh --no-clean --nocheck
```

The package is built in a Fedora container, so the `.rpm` matches the current
Fedora branch. The version comes from `CMakeLists.txt`, and sources are packed
from git files. Result —
`build-rpm/rpmbuild/RPMS/<arch>/lufus-<version>-1.fc<NN>.<arch>.rpm`; external
helpers are declared in `Requires`. Docker access is required to build.

Install: `sudo dnf install ./build-rpm/rpmbuild/RPMS/*/lufus-*.rpm`.

---

## Development

```bash
# Development environment (all tools)
nix develop

# Build
cmake -S . -B build -G Ninja
cmake --build build

# Tests
ctest --test-dir build --output-on-failure

# Nix package
nix build .#lufus
```

### Repository Structure

```
src/
  core/          # System logic: devices, partitioning, FS, ISO extraction, DD, block check, Windows modifications, Linux Live
  ui/            # Qt Widgets: main window, device selector, progress panel, persistence, log
  cli/           # Headless writing: option parsing and execution without GUI
  resources/     # Icons, styles (QSS), translations (ru/en), uefi-ntfs image
tests/           # Qt Test: CRC32, GPT/MBR, ISO9660, FS, filters, DD, blocks, Windows, Syslinux, persistence, CLI
packaging/       # .desktop, metainfo, polkit policy, icon, deb/rpm Dockerfiles, rpm spec
scripts/         # build-deb.sh, build-rpm.sh
docs/            # Documentation (ru/en)
```

---

## License

**GPL-3.0-or-later** — see [LICENSE](LICENSE).

---

## Links

- **Repository:** https://altlinux.space/dark-siders/lufus
- **Issue tracker:** https://altlinux.space/dark-siders/lufus/issues

---

<p align="center">
  <a href="https://altlinux.space/dark-siders/lufus/src/branch/main/README.md">🇷🇺 Русская версия</a>
</p>
