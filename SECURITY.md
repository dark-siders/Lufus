# Security Policy

## Reporting a Vulnerability

If you find a security issue in Lufus (privilege escalation, writing to the
wrong device, unsafe handling of images or downloaded files), please report it
**privately** before opening a public issue:

- Contact the maintainer directly through the project page
  <https://altlinux.space/dark-siders/lufus> or the maintainer profile
  <https://altlinux.space/dark-siders>.
- If a private channel is not available, open a public issue **without any
  technical details** (subject only, e.g. "Security report") and ask for a
  private contact. The forge (Forgejo) has no confidential issues, so never
  paste exploit details, reproduction steps or logs into a public issue.

Please include steps to reproduce, the affected version and, if possible, logs
from the application journal (`Log` dock).

## Threat Model

Lufus writes bootable images to USB drives, which requires root privileges.
The attack surface is intentionally narrow:

- The GUI runs unprivileged; all privileged work happens in a separate worker
  process started via `pkexec` (`lufus --privileged-worker`) with a polkit
  action that requires administrator authentication for every run.
- The job (image path, device path, options) is passed to the worker as JSON
  over stdin; the worker **revalidates everything** before touching hardware:
  canonical image path, block-device check (`S_ISBLK`, no symlinks), the
  device must still be present in the `lsblk` enumeration, and
  `SystemDiskFilter` rejects system disks, LVM/RAID/LUKS members and active
  swap.
- The worker never executes content from the image (no autorun); Windows
  modifications edit the WIM/hives on the written media with external tools
  (`wimlib-imagex`, `reged`), never on the source ISO.
- Downloaded images are written to a user-chosen path only; transfer
  completeness is checked against `Content-Length` when the server provides
  it, and the SHA-256 of the download is displayed for manual verification.

## Out of Scope

- Compromise of the operating system or of the administrator account itself.
- Malicious ISO content (Lufus writes what you give it, by design).
- Microsoft download API availability or abuse (the downloader is a
  convenience feature).
