# AppImage: Build and Portability

AppImage is the main portable distribution channel for lufus (see `README`).
This document collects all the details that determine **which distributions a
built AppImage will actually run on**, and why it is not always "just run it".

---

## 1. What an AppImage bundles — and what it does not

An AppImage is a single executable file: a compressed image (`squashfs`) plus a
small runtime prefix. On launch, the contents are extracted to `tmpfs` and
`AppRun` starts.

Bundled inside are libraries that are **not system libraries**:

- Qt 6 and its plugins (wayland/xcb, imageformats, etc.);
- additional shared libraries of the application;
- external tools for Windows modifications: `wimlib-imagex` and `reged` with
  their non-system libraries (`scripts/build-appimage.sh`, `bundle_tool`).

Deliberately **not** packed inside are the system libraries:

- the glibc family: `libc.so.6`, `libm.so.*`, `libpthread.so.*`, `libdl.so.*`,
  `librt.so.*`, `ld-linux-*`;
- `libgcc_s.so.*` and `libstdc++.so.*`.

These names are listed in the excludelist passed to `appimagetool deploy` (see
`scripts/build-appimage.sh`). They cannot be bundled — they are taken from the
user's system.

> Conclusion: the AppImage does **not** define the minimum required glibc
> itself — it uses the glibc of the machine it runs on. The requirement on its
> version is the glibc **against which the AppImage was built**.

---

## 2. Why glibc cannot be bundled

glibc is only forward-compatible:

- a program linked against glibc version **X** runs on glibc **>= X**;
- on glibc **< X** it fails, because the ABI version is hard-coded into its
  symbols.

Typical errors:

```
lufus: /lib/x86_64-linux-gnu/libc.so.6: version `GLIBC_2.38' not found
lufus: /usr/lib/.../libstdc++.so.6: version `GLIBCXX_3.4.32' not found
```

It is theoretically possible to substitute your own glibc copy inside the
AppImage (the "glibc-wrapper"/custom-loader technique), but it is fragile and
easily breaks the system: glibc is tightly coupled to the loader (`ld-linux`)
and the kernel. Therefore a different, honest path was chosen: **build the
binary on as old a base as possible**.

---

## 3. Reference: glibc in popular distributions

Values are approximate, for compatibility estimation:

| Distribution | glibc (approx.) |
|---|---|
| Ubuntu 20.04 LTS | 2.31 |
| Ubuntu 22.04 LTS | 2.35 |
| Debian 12 (bookworm) | 2.36 |
| Ubuntu 24.04 LTS | 2.39 |
| Fedora 40 | 2.39 |
| Fedora 41+ | 2.40 |
| Debian 13 (trixie) | 2.41 |
| NixOS 26.05 (nixpkgs) | ~2.42 |

The rule is simple: **the older the base you build on, the wider the coverage.**

- Built on Ubuntu **22.04** (2.35) → runs on 22.04, Debian 12, 24.04 and newer —
  that is, almost everything current.
- Built via **Nix** (2.42) → runs only on the newest systems; on Ubuntu 24.04
  (2.39) it already fails to start.

---

## 4. A separate pitfall: FUSE

On a normal launch, an AppImage mounts itself via **libfuse2**. Starting with
Ubuntu 22.04 and on recent Fedora, `libfuse2` is not installed by default.

Options:

- install `libfuse2` (`sudo apt install libfuse2`, `sudo dnf install fuse`);
- or run without mounting: `./lufus-*.AppImage --appimage-extract-and-run`.

This is not about glibc, but it is the most common reason "why my AppImage won't
launch", even when the library versions are fine.

---

## 5. What `scripts/build-appimage.sh` does

Steps:

1. `cmake` + build the project **on the current toolchain**;
2. `cmake --install` into `build-appimage/lufus.AppDir`;
3. `bundle_tool wimlib-imagex` and `bundle_tool reged` — the tools and their
   non-system libraries into the AppDir;
4. packaging with `appimagetool deploy` and the excludelist.

An important nuance about the `--docker` flag: the container (image
`appimagecrafters/appimagetool:latest`) is used **only for the packaging step**
(`appimagetool`). The binary itself is built on the host. Therefore:

- `--docker` does **not** lower the required glibc — it stays whatever the
  toolchain that built the project had;
- real portability requires a separate **build** container with an old glibc
  (e.g., `ubuntu:22.04` with `qt6-base-dev`), not just a packaging container.
  It has been added — see §7 (`scripts/build-appimage-portable.sh`).

Separately: the project has no system `cmake`/Qt 6 — the standard build runs
from `nix develop`. So a "plain" invocation of the script on such a machine will
also pull in the fresh (Nix) glibc.

---

## 6. The second path: `nix build`

`nix build .#lufus` builds the package in an isolated nixpkgs environment. This
is convenient for NixOS and recent distributions, but:

- glibc comes from nixpkgs (currently ~2.42);
- the resulting binary/AppImage is not intended for distributions older than
  the Ubuntu 22.04 / 24.04 level.

Therefore an AppImage from Nix is a channel "for our own use and fresh systems",
not a universal one.

---

## 7. Portable build (implemented)

The target reference is Ubuntu 22.04 (glibc 2.35): it covers Ubuntu 22.04+,
Debian 12+, Mint 21+, Fedora 36+, and the like.

A separate **build** container and an orchestrator script have been added:

- `packaging/docker/Dockerfile.appimage` — an `ubuntu:22.04` image with
  `build-essential`, `cmake`, `ninja-build`, `pkg-config`, `qt6-base-dev`
  (Qt 6.2.4), `qt6-l10n-tools`, `libarchive-dev`, `wimtools`, `chntpw`;
- `scripts/build-appimage-portable.sh` — the orchestrator:
  1. builds the builder image;
  2. runs `scripts/build-appimage.sh --appdir-only` **inside** it (the binary is
     linked against glibc 2.35);
  3. packages via `appimagecrafters/appimagetool`;
  4. the result is `build-appimage/lufus-<version>-x86_64.AppImage`.

Docker access is required (membership in the docker group or `sudo`); the
project does not install Docker itself. When run via `sudo`, the script uses the
invoking user's `uid/gid` (`SUDO_UID`/`SUDO_GID`), so files in the repository do
not become root-owned. The build logic, `bundle_tool` and the excludelist are
not duplicated — `build-appimage.sh` is reused (via `--appdir-only`).

Additionally: `linuxdeployqt` from probonopd is archived and Qt5-oriented, so
`appimagetool` with the `deploy` verb is used (+ a custom `ldd` fallback for
non-system libraries).

---

## 8. Practical checklist

- [ ] Build the binary on an old base (Ubuntu 22.04), not in Nix/host.
- [ ] Make sure the excludelist did not drop the needed `wimlib`/`reged` libs.
- [ ] Test launch on a clean Ubuntu 22.04 (the main target) and on 20.04.
- [ ] Test launch without `libfuse2` (`--appimage-extract-and-run`).
- [ ] Verify the Windows panel is available (tools bundled).

---

## 9. Current state

- The portable build is implemented: `packaging/docker/Dockerfile.appimage` +
  `scripts/build-appimage-portable.sh` (Ubuntu 22.04, glibc 2.35 → packaging in
  Docker). **It has not been run yet** — Docker access is required (docker group
  or `sudo`).
- `build-appimage.sh --docker` still dockerizes only packaging (see §5).
- Launching the resulting AppImage on a clean Ubuntu 22.04 has not been tested
  yet (see §8).
