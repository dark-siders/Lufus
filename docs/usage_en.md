# lufus User Guide

## Quick Start

1. **Download image** (`.iso`, `.img`, `.dd`, `.raw`, `.vhd`, `.vmdk`)
2. **Insert USB drive** (min 2 GB for most images)
3. **Launch lufus**
4. **Click `SELECT`** → choose image file
5. **Select USB drive** in device list (system disks protected)
6. **Configure options** (ISO mode):
   - **Partition scheme:** MBR (legacy) / GPT (modern)
   - **Target system:** BIOS (legacy) / UEFI (modern)
   - **Filesystem:** FAT32 (universal) / NTFS (Windows) / exFAT (>4 GB) / ext4 (Linux)
   - **Cluster size:** auto / manual
   - **Volume label:** up to 11 chars
6. **Click `READY`** → enter password (pkexec)
7. **Wait for completion** (progress, speed, log)
7. **Done!** Drive is bootable

---

## Write Modes

### ISO Mode (default)
Parses ISO9660/El Torito, creates partition table, formats filesystem, extracts files.

| Target | Recommendation |
|--------|----------------|
| **Windows 10/11** | GPT + UEFI + NTFS / FAT32 |
| **Linux (UEFI)** | GPT + UEFI + FAT32 (ESP) + ext4 |
| **Linux (BIOS)** | MBR + BIOS + ext4 / FAT32 |
| **Old PC (BIOS only)** | MBR + BIOS + FAT32 / NTFS |
| **Multi-boot (Ventoy-style)** | GPT + UEFI + FAT32 (ESP) + exFAT |

> **Important:** NTFS and ext4 don't boot in legacy BIOS. Use FAT32 for old PCs.

---

### DD Mode (Raw)
Bit-for-bit image copy. Use for:
- Pre-partitioned disk images (`.img`, `.dd`, `.raw`, `.vhd`, `.vmdk`)
- Non-standard partition layouts
- Disk-to-disk cloning

> **Dangerous:** DD overwrites EVERYTHING on target without structure validation.

---

## Safety Features

| Protection | Action |
|------------|--------|
| **System disks** | Root `/`, `/boot`, EFI — permanently blocked |
| **LVM / RAID / LUKS** | Auto-detected and blocked |
| **Active swap** | Disk with swap not selectable |
| **Internal disks** | Visible (option «Show internal»), but require confirmation |
| **Confirmation** | Internal disks → modal «Are you sure?» dialog |

---

## Media Check

**Menu → Additional → Check for bad blocks**

| Mode | Description |
|------|-------------|
| **Read-only** | Safe, verifies all blocks readable |
| **Destructive** | Read → write pattern → read back (destroys data!) |

Result: bad sector map with offsets. If bad blocks > 0 → drive unstable.

---

## Themes

*(in development — Phase 8)*
- **System** — follows GTK/Qt theme
- **Dark** — forced dark
- **Light** — forced light

Switch: Menu → Settings → Theme (saved in QSettings).

---

## Hotkeys

| Key | Action |
|-----|--------|
| `Ctrl+O` | Select image |
| `F5` | Refresh device list |
| `Enter` | Start write (when READY) |
| `Esc` | Cancel write / close dialog |
| `Ctrl+Q` | Quit |

---

## Troubleshooting

| Issue | Fix |
|-------|-----|
| «Image not found» | Check path, file must be local (not network) |
| «Media too small» | Drive smaller than image + 10% FS overhead |
| «Write forbidden» | System disk or active swap selected |
| «pkexec not found» | Install `polkit` + `polkit-kde-agent` / `polkit-gnome` |
| «appimagetool not found» | Use `--docker` or install `appimagetool` |
| DD verify failed | Drive may have bad blocks → run «Check bad blocks» |

---

## CLI (automation)

```bash
# List devices
lufus --list-devices

# With internal disks
lufus --list-devices --all-devices

# DD write
echo '{"mode":"dd","imagePath":"/path/image.img","devicePath":"/dev/sdX","verifyAfterWrite":true}' | pkexec lufus --privileged-worker

# Block check
lufus --block-check /dev/sdX          # read-only
lufus --block-check /dev/sdX --block-check-write  # destructive

# Demo mode (no real devices)
lufus --demo-devices
```

---

## AppImage Build

```bash
# AppDir only
./scripts/build-appimage.sh --appdir-only

# Via Docker (appimagetool in container)
./scripts/build-appimage.sh --docker

# No clean
./scripts/build-appimage.sh --no-clean
```

Output: `build-appimage/lufus-<version>-x86_64.AppImage`

---

## Logs & Debug

- **Built-in log:** bottom panel (Info/Warning/Error/Success)
- **Full log:** Menu → Show full log
- **CLI:** pkexec worker JSON output (progress/done/error events)

---

## License

GPL-3.0-or-later. See [LICENSE](../LICENSE).

---

<p align="center">
  <a href="usage.md">🇷🇺 Русская версия</a>
</p>