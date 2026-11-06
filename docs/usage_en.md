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

## Image checksums

The **Checksum** button next to `SELECT` computes the selected image's checksums: **MD5**, **SHA-1** and **SHA-256** in a single pass (the file is read in blocks, memory stays flat; you can cancel). The button is enabled when an image is selected (unavailable in Non bootable mode).

- The **Expected** field accepts a vendor-published checksum — the algorithm is detected by length (32/40/64 hex characters) and the comparison result is shown immediately.
- The **Copy** button next to each field puts the checksum on the clipboard.
- Checksums are computed locally; the image is never uploaded.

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

> **Verify after write.** At the end of ISO mode (and Non bootable mode) lufus reads back what it wrote itself — partition tables and ready-made partition images (for example, the UEFI:NTFS bootloader) — and confirms that the partitions received a valid filesystem. This catches write failures and failed formatting. A full byte-for-byte comparison of the image contents is impossible in ISO mode: the contents are extracted onto a filesystem rather than copied as-is (byte-level verification is available in DD mode).

---

### DD Mode (Raw)
Byte-for-byte copy of image to media. Use for:
- Pre-made disk images (`.img`, `.dd`, `.raw`, `.vhd`, `.vmdk`)
- Images with non-standard partitioning
- Disk-to-disk cloning

> **Dangerous:** DD overwrites EVERYTHING on the media without structure validation.

---

### Non bootable Mode

The media is only partitioned and formatted — no image, no ESP and no bootloader (like
Rufus with `Non bootable` selected, "Boot selection: Non bootable"). Handy for quickly
preparing a flash drive for data.

- **Partition scheme:** MBR or GPT (the "Partition scheme" switch stays active)
- **Filesystem:** FAT32, NTFS or exFAT (ext4 is unavailable in this mode — Windows cannot read it)
- **Cluster and volume label:** available; the label length limit depends on the filesystem (FAT32 — 11, NTFS/exFAT — 32 characters). FAT32 supports clusters up to **64 KB** (needed for a Nintendo Switch microSD: MBR + FAT32 + 64 KB)
- **Target system** is not used (there is no bootloader) and is disabled
- The **START** button is active without an image — selecting a device is enough

> Persistence and Windows modifications are unavailable in this mode (there is no image).

---

## Linux Live (ISO Mode)

### Single-volume layout (UEFI)
For Linux Live (Mint, Ubuntu, Debian, openSUSE, etc.) in UEFI, a **single FAT32 partition** spanning the whole disk is created (`isEsp=true`, `wholeContent=true`). All content (EFI/, LiveOS/, squashfs, casper/) resides on one partition. GPT type — **Basic Data** (`EBD0A0A2-...`), FS forced to FAT32. This ensures the bootloader (GRUB/isolinux) finds LiveOS on the same partition.

### BIOS boot (Syslinux / GRUB)
For legacy BIOS, **Syslinux** is used (`syslinux --install --force --directory`). `.c32` modules come from `share/syslinux` (nixpkgs). After writing the partition, the boot sector is installed separately. The `CDLABEL` token in `syslinux.cfg` is patched to match the volume label (if mismatched). Without `syslinux` in PATH — warning, write continues.

> **GRUB-only Live (openSUSE, Fedora without isolinux):** BIOS boot via **GRUB** (`grub-install --target=i386-pc` to the whole disk, modules from the image `boot/grub2/i386-pc`, config copied to `$prefix/grub/grub.cfg`) is tested on hardware (openSUSE Tumbleweed, MBR + BIOS). For Fedora Live, DD mode is still the safer choice.

---

## Persistence (Ubuntu/Mint, casper)

When writing Linux Live in ISO mode, **Persistence** is available (`writable` file at FAT32 root):

- Format: **ext4** (fallback ext2)
- Size: **1…4032 MiB** (step 256 MiB), limit = 4 GB − 64 MiB (FAT32 limit)
- Configuration: UI panel (appears for Ubuntu/Mint casper images), disabled in DD mode
- Boot parameters (`grub.cfg` / `syslinux.cfg`) get `persistent` appended before trailing `---` (Ubuntu) or `--` (Mint) — idempotent
- File created/cleared on each write

> **Tested:** Ubuntu/Mint Live — changes (a created folder) survive reboots.

> **Limitation:** Debian Live (live-boot) uses its own persistence scheme (a labelled partition) and is not supported by this file-based approach — the panel is disabled for such images.

---

### Large squashfs (> 4 GB) — FAT32 limit

Some Linux Live images (notably Kubuntu, as well as Ubuntu/Mint with a large squashfs) contain a `casper/filesystem.squashfs` file larger than 4 GB.

**Problem:** FAT32 does not support files larger than 4 GB. In ISO mode, Linux Live for UEFI and BIOS **forces FAT32** (single-volume layout) so that the bootloader can find the squashfs on the same partition. Therefore, writing such an image in ISO mode **fails** with "File too large" (errno=27) when trying to extract the squashfs.

**What lufus does:**
- When an image is selected, it is automatically scanned and squashfs > 4 GB is detected
- In the "Image options" panel, a **warning** is shown (orange banner):
  - **BIOS:** "This image contains a squashfs file larger than 4 GB. FAT32 cannot store files > 4 GB. BIOS boot in ISO mode will fail. Recommended: use DD mode instead." + **"Switch to DD mode"** button
  - **UEFI:** "This image contains a squashfs file larger than 4 GB. FAT32 cannot store files > 4 GB. Consider using NTFS filesystem for UEFI boot." (warning is hidden if NTFS is already selected)
- On image selection in BIOS mode: a **modal dialog** offering to switch to DD mode

**Recommended solutions:**
1. **DD mode** (byte-for-byte write) — always works, boots in both BIOS and UEFI (if the image supports it)
2. **UEFI + NTFS** — manually select NTFS in the filesystem dropdown for UEFI target (requires UEFI bootloader in the image)
3. **BIOS + DD** — the only working option for BIOS

> **Note:** In Rufus, Windows `install.wim` > 4 GB is auto-split into `.swm` parts. For Linux squashfs, splitting is not applied (squashfs is a read-only filesystem image; it cannot be split without rebuilding).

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

## Windows To Go (Windows 10/11)

> **Tested on hardware:** Windows 10 and Windows 11 (GPT + UEFI).

**Windows To Go** mode creates a portable Windows installation on a USB drive:
the system boots from the stick on a UEFI machine and works like a normal install.

### Requirements

- A device of **at least 32 GiB** (all data on it will be destroyed).
- A Windows 10/11 x64 ISO with `sources/install.wim` or `sources/install.esd`.
- **GPT + UEFI** — selected automatically; scheme, target, filesystem and label
  are disabled in the panel.
- Secure Boot usually has to be **disabled** (same as Rufus).
- `hivex` (`hivexsh`), `wimlib-imagex` and `reged` must be installed; otherwise
  the write stops with a clear error.

### Steps

1. Select **Windows To Go** in the write mode list.
2. Select the ISO image: lufus extracts `install.wim|esd` to a temporary
   directory and reads the edition list (free space for the unpacked WIM is
   required).
3. Select a Windows edition — the index is verified again before writing.
4. START → confirmation (the device will be repartitioned) → the **first start**
   dialog: local account name and telemetry opt-out. Bypassing account creation
   is enabled by default; the password is never saved to settings.
5. Wait for completion: a 300 MiB ESP (FAT32) + NTFS on the rest of the device,
   WIM apply, boot files, BCD build, verification.

### What lufus does

- Applies the selected edition to an **unmounted** NTFS partition
  (`wimlib-imagex apply`) — ACLs and junctions are preserved.
- Builds its own BCD with `hivexsh` from a vendored template — no Wine or
  `bcdboot` required. After the build, device elements, loader/resume objects
  and the boot order are verified.
- Writes an answer file to `Windows\System32\Sysprep\unattend.xml`: it disables
  Windows RE (otherwise OOBE crashes with `0x8007001F`) and, if bypass is
  enabled, creates the local account on first start.
- Patches the applied image registry: `SanPolicy=4` and
  `PortableOperatingSystem=1` — otherwise Windows on external media crashes with
  `INACCESSIBLE_BOOT_DEVICE`.
- Clears the NTFS dirty flag (`ntfsfix -d`) after the raw write.
- NTFS cluster size is at least 4 KiB (on 4Kn media — the sector size).

### Limitations

- GPT + UEFI only; ARM images and corporate LTSC have not been tested.
- If an edition's `DISPLAYNAME` is not ASCII (e.g. Cyrillic), the BCD
  description falls back to "Windows" — it does not affect booting.
- The first start takes longer: Windows installs drivers for the specific
  hardware.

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

## Update Check

Lufus can check for new versions in the project's GitLab releases.

- On startup (if the option is enabled) a background check runs. It can be turned off in the **Settings** menu → **Check for updates on startup**.
- The **Updates** button next to "Settings" runs the check manually at any time.
- If a newer version is available, a banner appears at the bottom of the window with a link: **Open release** opens the release page in the browser, **Dismiss** hides the banner until the next launch. The message is also written to the log.
- If the network is unavailable or the project is unreachable, the check quietly logs a warning and does not interfere.
- No tokens are required: the project is public, and the request goes to the public GitLab Releases API.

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