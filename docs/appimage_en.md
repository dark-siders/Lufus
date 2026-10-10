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

The packager (`linuxdeploy`) keeps such an exclusion list itself; in addition,
`scripts/build-appimage.sh` writes its own excludelist, used only by the host
branch with a system `appimagetool`. System libraries cannot be bundled — they
are taken from the user's system.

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
4. packaging: a host `appimagetool` (if installed) or `--docker`.

The `--docker` flag **delegates** to the portable script
(`scripts/build-appimage-portable.sh`): it builds the binary **inside**
Ubuntu 22.04 (glibc 2.35) and packages via `linuxdeploy`. So `--docker` yields a
genuinely portable AppImage, not just "packaged by a container".

> Note: `linuxdeploy` is not `linuxdeployqt`. The latter (from probonopd) is
> archived and Qt5-oriented; this project uses `linuxdeploy` +
> `linuxdeploy-plugin-qt`.

Separately: the project has no system `cmake`/Qt 6 — the standard build runs
from `nix develop`. A "plain" invocation of the script on such a machine pulls in
the fresh (Nix) glibc, so `--docker` is needed for portability.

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
  (Qt 6.2.4), `qt6-l10n-tools`, `libarchive-dev`, `wimtools`, `chntpw`, plus
  `linuxdeploy` and `linuxdeploy-plugin-qt` (wrappers via
  `--appimage-extract-and-run` — the container has no FUSE);
- `scripts/build-appimage-portable.sh` — the orchestrator:
  1. builds the builder image;
  2. runs `scripts/build-appimage.sh --appdir-only` **inside** it (the binary is
     linked against glibc 2.35);
  3. packages via `linuxdeploy` + Qt plugin in the same image;
  4. the result is `build-appimage/lufus-<version>-x86_64.AppImage`.

Docker access is required (membership in the docker group or `sudo`); the
project does not install Docker itself. When run via `sudo`, the script uses the
invoking user's `uid/gid` (`SUDO_UID`/`SUDO_GID`), so files in the repository do
not become root-owned. The build logic, `bundle_tool` and the excludelist are
not duplicated — `build-appimage.sh` is reused (via `--appdir-only`).

The packager is `linuxdeploy` with the `linuxdeploy-plugin-qt` plugin (Qt6): it
collects dependencies straight from the Ubuntu 22.04 environment and produces the
AppImage. The obsolete `linuxdeployqt` (probonopd) and the
`appimagecrafters/appimagetool` image are not used.

---

## 8. Practical checklist

- [x] Build the binary on an old base (Ubuntu 22.04), not in Nix/host.
- [x] Ensure `bundle_tool` placed the `wimlib`/`reged` utilities and their
      non-system libraries (visible in the build log).
- [x] Verify launch on Ubuntu 22.04 (the main target): `--help` works.
      Ubuntu 20.04 has not been tested yet.
- [x] Verify launch without `libfuse2` (`--appimage-extract-and-run`).
- [ ] Verify the Windows panel is available (tools bundled) — requires an
      interactive run with a real Windows image.

---

## 9. Current state

- The portable build is implemented and **verified**:
  `packaging/docker/Dockerfile.appimage` + `scripts/build-appimage-portable.sh`
  (Ubuntu 22.04, glibc 2.35). Result —
  `build-appimage/lufus-1.0.0-x86_64.AppImage` (~27 MB), which launches inside an
  Ubuntu 22.04 environment (`--appimage-extract-and-run --help` prints the help).
- The version used in the file name is extracted from the `project(...)` block in
  `CMakeLists.txt` (robust to `VERSION` moving to its own line); linuxdeploy gets
  it via `LINUXDEPLOY_OUTPUT_VERSION` (appimagetool no longer uses `VERSION`).
- `build-appimage.sh --docker` now delegates to the portable script (see §5).
- AppStream naming is reconciled: next to the `.desktop` the AppDir gets a link
  `usr/share/metainfo/lufus.appdata.xml` → `org.lufus.Lufus.metainfo.xml`
  (appimagetool derives the name from the `.desktop` basename); the native install
  keeps using `<id>.metainfo.xml`. The `.desktop` categories are reduced to a
  single main one (`Categories=System;Filesystem;`), so appimagetool no longer
  prints hints.
