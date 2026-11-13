#--- Спецификация rpm-пакета lufus (Fedora) ---
#
# Версия передаётся из scripts/build-rpm.sh:
#   rpmbuild -bb --define 'lufus_version 1.3.1' --define '_topdir ...' lufus.spec
# Так номер версии не дублируется: единственный источник — CMakeLists.txt.

Name:           lufus
Version:        %{lufus_version}
Release:        1%{?dist}
Summary:        Native Rufus-like ISO/IMG writer for USB drives

License:        GPL-3.0-or-later
URL:            https://altlinux.space/dark-siders/lufus
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  gcc-c++
BuildRequires:  cmake >= 3.21
BuildRequires:  cmake-rpm-macros
BuildRequires:  ninja-build
BuildRequires:  pkgconf-pkg-config
BuildRequires:  qt6-qtbase-devel
BuildRequires:  qt6-linguist
BuildRequires:  libarchive-devel
#--- Утилиты нужны тестам (%check), а также попадают в Requires ---
BuildRequires:  p7zip
BuildRequires:  wimlib-utils
BuildRequires:  chntpw
BuildRequires:  hivex
BuildRequires:  ntfs-3g
BuildRequires:  dosfstools
BuildRequires:  e2fsprogs
BuildRequires:  exfatprogs
BuildRequires:  syslinux
BuildRequires:  mtools
BuildRequires:  grub2-tools

Requires:       qt6-qtbase
Requires:       qt6-qtsvg
Requires:       polkit
Requires:       util-linux
Requires:       p7zip
Requires:       wimlib-utils
Requires:       chntpw
Requires:       hivex
Requires:       ntfs-3g
Requires:       dosfstools
Requires:       e2fsprogs
Requires:       exfatprogs
Requires:       syslinux
Requires:       mtools
Requires:       grub2-tools

%description
Lufus writes ISO and IMG images to USB drives: device selection with
protection against writing to system disks, MBR/GPT partition scheme,
BIOS/UEFI target system, FAT32/NTFS/ext4/exFAT filesystems, byte-for-byte
DD mode and bad-block checking of the media. It also supports Windows
image customisation (unattend.xml and offline registry edits), Windows To
Go and a full command-line write mode without the GUI.

%prep
%setup -q

%build
%cmake -G Ninja \
  -DLUFUS_WITH_LIBARCHIVE=ON \
  -DLUFUS_BUILD_TESTS=ON
%cmake_build

%check
%ctest --output-on-failure

%install
%cmake_install

%files
%{_bindir}/%{name}
%{_datadir}/applications/%{name}.desktop
%{_datadir}/metainfo/org.lufus.Lufus.metainfo.xml
%{_datadir}/icons/hicolor/512x512/apps/org.lufus.Lufus.png
%{_datadir}/polkit-1/actions/org.lufus.Lufus.policy
%{_mandir}/man1/%{name}.1*

%changelog
* Fri Nov 13 2026 darkside <dark-siders@noreply.altlinux.space> - 1.3.1-1
- Command line: reject positional arguments (silently dropped options after
  a broken shell line continuation)
- Command line: warn about a Windows image written without --win-bypass
- Update check moved to Forgejo on altlinux.space

* Mon Nov 09 2026 darkside <dark_siders@users.noreply.gitlab.com> - 1.3.0-1
- Full command-line write mode (ISO, DD, Format, Erase, Windows To Go)
- Windows unattend/registry CLI options and --list-editions
- Windows To Go support for Windows 10 and 11
