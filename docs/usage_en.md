# lufus User Guide

## Quick Start

1. **Download an image** (`.iso`, `.img`, `.dd`, `.raw`, `.vhd`, `.vmdk`) — manually or with the built-in downloader (button next to `SELECT`, see "Downloading images from the internet")
2. **Insert a USB stick** (at least 2 GB for most images)
3. **Launch lufus**
4. **Click `SELECT`** → choose the image file
5. **Select the USB stick** in the device list (system disks are protected)
6. **Configure parameters** (if ISO mode):
   - **Partition scheme:** MBR (legacy hardware) / GPT (modern)
   - **Target system:** BIOS (legacy) / UEFI (modern)
   - **File system:** FAT32 (all) / NTFS (Windows) / exFAT (>4 GB) / ext4 (Linux)
   - **Cluster size:** auto / manual
   - **Volume label:** up to 11 characters
7. **Click `READY`** → enter password (pkexec)
8. **Wait for completion** (progress, speed, log)
9. **Done!** USB is ready to boot

---

## Downloading images from the internet

The **Download** button next to `SELECT` opens the built-in image downloader (similar to Rufus). Available:

- **Windows 11 / Windows 10** — official Microsoft ISOs. Pick version, release, edition, language and architecture; the edition and language lists are fetched from the Microsoft server.
- **UEFI Shell 2.2 / 2.0** — images from GitHub `pbatard/UEFI-Shell` (x64/ia32).

Order: **Version → Release → Edition → Language → Architecture → Download**. The app obtains direct links, downloads the image with progress and cancel support, and on completion **automatically loads** it into the window (like `SELECT`). The button is available only in ISO mode.

> **Network required.** Windows downloads go through the Microsoft API (like Fido/Rufus). The edition catalog is hard-coded and updated with new releases. Microsoft may temporarily rate-limit by IP (error `715-123130`) — try again later.

---

## Write Modes

### ISO Mode (default)
Parses ISO9660/El Torito, creates partition table, formats filesystem, extracts files.

| Parameter | Recommendation |
|-----------|----------------|
| **Windows 10/11** | GPT + UEFI + NTFS / FAT32 (for images >4 GB — auto NTFS + UEFI:NTFS) |
| **Linux Live (UEFI)** | GPT + UEFI + FAT32 (single-volume, ESP+LiveOS on one partition) |
| **Linux (installer, BIOS)** | MBR + BIOS + FAT32 / ext4 (Syslinux for Live) |
| **Old PC (BIOS only)** | MBR + BIOS + FAT32 / NTFS |
| **Multi-boot (Ventoy-style)** | GPT + UEFI + FAT32 (ESP) + exFAT |

> **Important:** NTFS and ext4 don't boot in legacy BIOS. Use FAT32 for old PCs.

> **Windows images >4 GB (25H2/26H2):** if `install.wim` > 4 GB, lufus **automatically** selects **NTFS + UEFI:NTFS** scheme (large NTFS partition + small FAT partition with UEFI:NTFS bootloader). Works for both UEFI and BIOS (NTFS only, with warning). If you **explicitly** choose FAT32 — WIM is split on-the-fly (`install.swm`, `install2.swm` < 4 GB) **during extraction** (like Rufus).

---

### DD Mode (Raw)
Byte-for-byte copy of image to media. Use for:
- Pre-made disk images (`.img`, `.dd`, `.raw`, `.vhd`, `.vmdk`)
- Images with non-standard partitioning
- Disk-to-disk cloning

> **Dangerous:** DD overwrites EVERYTHING on the media without structure validation.

---

## Linux Live (ISO Mode)

### Single-volume layout (UEFI)
For Linux Live (Mint, Ubuntu, Debian, openSUSE, etc.) in UEFI, a **single FAT32 partition** spanning the whole disk is created (`isEsp=true`, `wholeContent=true`). All content (EFI/, LiveOS/, squashfs, casper/) resides on one partition. GPT type — **Basic Data** (`EBD0A0A2-...`), FS forced to FAT32. This ensures the bootloader (GRUB/isolinux) finds LiveOS on the same partition.

### BIOS boot (Syslinux / GRUB)
For legacy BIOS, **Syslinux** is used (`syslinux --install --force --directory`). `.c32` modules come from `share/syslinux` (nixpkgs). After writing the partition, the boot sector is installed separately. The `CDLABEL` token in `syslinux.cfg` is patched to match the volume label (if mismatched). Without `syslinux` in PATH — warning, write continues.

> **Fedora Live (GRUB-only, no isolinux):** BIOS boot via **GRUB is implemented** (`grub-install --target=i386-pc`, `boot/grub2/i386-pc` modules, `GrubTool::installBios`), but **has not been tested on real hardware**. For such images, DD mode is the safer choice.

---

## Persistence (Ubuntu/Debian/Mint)

When writing Linux Live in ISO mode, **Persistence** is available (`casper-rw` file at FAT32 root):

- Format: **ext4** (fallback ext2)
- Size: **1…4032 MiB** (step 256 MiB), limit = 4 GB − 64 MiB (FAT32 limit)
- Configuration: UI panel (appears for casper images), disabled in DD mode
- Boot parameters (`grub.cfg` / `syslinux.cfg`) get `persistent` appended before trailing `---` (idempotent)
- File created/cleared on each write

> **Verify:** boot from stick, create a file in `/home`, reboot — file persists.

---

## Windows Modifications (Windows 10/11)

> **Tested:** Windows 11 24H2, 25H2, 26H2 (installation completes fully, bypasses work).

When a Windows 10/11 ISO is selected (ISO with `sources/install.wim|esd` and `sources/boot.wim`), a **Customize Windows installation?** dialog appears before writing (like Rufus WUE). All modifications are applied **offline** to the image on the media — the source ISO is untouched.

| Option | Effect | Mechanism |
|--------|--------|-----------|
| **Remove TPM / Secure Boot / RAM requirements** | Bypasses Windows 11 checks (TPM 2.0, Secure Boot, 4 GB+ RAM) | Offline patch `HKLM\SYSTEM\Setup\LabConfig` in `boot.wim` + `appraiserres.dll` → `appraiserres.bak` + empty file |
| **Skip online account requirement (OOBE)** | Allows creating a local account without internet | `LocalAccounts` in `autounattend.xml` + `HideOnlineAccountScreens=1` |
| **Create a local account** | Username + optional password; password **only in memory**, never saved | `LocalAccounts` in unattend |
| **Disable data collection (ProtectYourPC=3)** | Maximum privacy level during setup | `ProtectYourPC=3` in unattend |
| **Apply SkuSiPolicy.p7b at first logon** | KB5042562: copies Secure Boot policy from installed system to ESP | `RunSynchronousCommand` in unattend (file taken from installed system, not host) |

> **Important:**
> - Modifications require **wimlib-imagex** (`wimlib` package) and **reged** (`chntpw` package). If missing, a warning is shown and the image is written unchanged.
> - In **DD mode** modifications are unavailable (byte-for-byte copy).
> - **Windows edition selection** and **ESD→WIM conversion** are not implemented — Setup offers the choice. Media size is checked against full `install.wim`; a warning appears if the stick is too small.
> - **OneDrive and Outlook are not removed** (same as Rufus).
> - `BypassNRO` (legacy) is kept but Microsoft removed `bypassnro.cmd` in builds 26200+; the primary path is `LocalAccounts` + `HideOnlineAccountScreens`.
> - WIM digital signature is **not broken**: `wimlib-imagex update` is used (like Rufus), edition metadata is preserved.

---

## Error Protection

| Protection | What it does |
|------------|--------------|
| **System disks** | Root `/`, `/boot`, EFI — permanently blocked |
| **LVM / RAID / LUKS** | Auto-detected and blocked |
| **Active swap** | Disk with swap cannot be selected |
| **Internal disks** | Visible in list (option "Show internal"), but require confirmation |
| **Confirmation** | For internal disks — modal "Are you sure?" dialog |

---

## Media Check

**Shield button to the right of the device selector** (tooltip "Check device for bad blocks")

| Mode | Description |
|------|-------------|
| **Read-only** | Safe, verifies readability of all blocks |
| **Destructive** | Read → write pattern → read back (destroys data!) |

Result: bad sector map with offsets. If bad blocks > 0 — the stick is unreliable.

---

## Themes

- **System** — follows GTK/Qt theme
- **Dark** — forced dark
- **Light** — forced light

Switch: **Settings** button (gear icon) → **Theme** → System / Light / Dark (saved in QSettings).

---

## Common Issues

| Problem | Solution |
|---------|----------|
| "Image not found" | Check path, file must not be on network drive |
| "Media too small" | Stick smaller than image size + 10% FS overhead + modification reserve |
| "Write forbidden" | System disk or disk with active swap selected |
| "pkexec not found" | Install `polkit` + `polkit-kde-agent` / `polkit-gnome` |
| "Docker access denied" | The `.deb` build runs in a container (`scripts/build-deb.sh`) — Docker is required |
| DD verification error | Stick may have bad blocks → run "Check for bad blocks" |
| "Windows options unavailable" | Missing `wimlib-imagex` or `reged` — install the `.deb` (dependencies pulled in) or use Nix |

---

## CLI (for Automation)

```bash
# Full option reference with examples
lufus --help

# Man page (after installation)
man lufus

# List devices
lufus --list-devices

# With internal disks
lufus --list-devices --all-devices

# DD write
echo '{"mode":"dd","imagePath":"/path/image.img","devicePath":"/dev/sdX","verifyAfterWrite":true}' | pkexec lufus --privileged-worker

# Block check
lufus --block-check /dev/sdX        # read-only
lufus --block-check /dev/sdX --block-check-write  # destructive

# Demo mode (no real devices)
lufus --demo-devices
```

---

## .deb Build

```bash
# Build the package in an Ubuntu 22.04 container (dpkg-buildpackage + debhelper)
./scripts/build-deb.sh

# Without cleaning build-deb
./scripts/build-deb.sh --no-clean
```

Result: `build-deb/lufus_<version>-1_amd64.deb`.
Install: `sudo apt install ./build-deb/lufus_<version>-1_amd64.deb`.

---

## Logs & Debugging

- **Built-in log:** bottom panel (levels: Info/Warning/Error/Success)
- **Full log:** **Settings** button → Show full log...
- **CLI:** pkexec worker JSON output (progress/done/error events)

---

## License

GPL-3.0-or-later. See [LICENSE](../LICENSE).

---

<p align="center">
  <a href="usage.md">🇷🇺 Русская версия</a>
</p>