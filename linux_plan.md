# План реализации Linux Live в ISO-режиме (паритет с Rufus)

> Основан на рекомендациях Grok + текущем состоянии кода lufus (commit 8632409).

---

## ✅ УЖЕ СДЕЛАНО (commit b55ed46, 160c74d)

| Пункт | Реализация |
|---|---|
| **Single FAT32 том для Linux Live (UEFI)** | `IsoLayoutPlanner::plan()` — параметр `linuxIso`, флаг `linuxOneVolume = needEsp && linuxIso`. Один раздел: `isEsp=true`, `wholeContent=true`, GPT type = Basic Data (не ESP), ФС принудительно FAT32. Весь контент (EFI/ + LiveOS/ + squashfs + casper/) на одном томе. |
| **Детект Linux Live** | `IsoImage::detectLinuxLive(imagePath)` — сканирует через libarchive: ищет `LiveOS/` (Fedora/RHEL), `casper/` (Ubuntu/Debian/Mint), `root=live:` в `.cfg/.conf` (grub/isolinux/syslinux). Результат в `IsoImageInfo::isLive`. |
| **Патч CDLABEL** | `BootConfigPatcher::patch()` — заменяет оригинальный PVD-лейбл на реальный FAT32-лейбл (усечённый до 11 символов) в строках с токенами `options`, `append`, `linux`, `linuxefi`, `$linux`, `search`, `for`. Использует `isoInfo.volumeLabel` (не `job.volumeLabel`). |
| **Тесты** | Все 13 тестов проходят (`ctest --test-dir build`). Сборка `nix build .` успешна. |

---

## ❌ ЧТО ОСТАЛОСЬ (по плану Grok)

### 2. BIOS-загрузка — установка Syslinux
| Задача | Детали |
|---|---|
| Определение версии Syslinux/isolinux из образа | Парсить `isolinux.bin` / `ldlinux.sys` / `syslinux.cfg` из ISO, вытягивать версию. |
| Установка Syslinux на FAT32 | Вызов `syslinux --install /dev/sdX1` или `extlinux --install /mnt` (нужен бинарь в системе или бандл). |
| Генерация/патч `syslinux.cfg` / `isolinux.cfg` | Аналогично `BootConfigPatcher` — править пути к ядру/initrd, добавлять `APPEND root=live:CDLABEL=...`. |
| Fallback для старых образов | Если в ISO нет isolinux — качать matching версию с kernel.org (как Rufus). |

### 3. Детект дистрибутивов + special cases
| Дистрибутив | Особенности |
|---|---|
| **Fedora / RHEL / CentOS** | `LiveOS/squashfs.img`, маркер `/boot/0xf20784ad`, GRUB2. Уже покрыто общим `isLive`. |
| **Ubuntu / Debian / Mint** | `casper/filesystem.squashfs`, `casper/vmlinuz`, `casper/initrd`. Поддержка **persistence** (см. п.4). |
| **openSUSE** | Особенности с FAT (могут требовать DD). Проверить. |
| **Arch / Manjaro** | `arch/boot/x86_64/vmlinuz`, `arch/boot/x86_64/archiso.img`, `airootfs.sfs`. |
| **Другие (Gentoo, NixOS, Alpine...)** | По мере необходимости. |

Добавить в `IsoImageInfo` поле `distroHint` (enum) или `QString distroId` для UI/логики.

### 4. Persistence (очень важная фича Rufus)
| Компонент | Что нужно |
|---|---|
| **Файл persistence** | `casper-rw` (ext4 в файле) или `persistence.conf` + раздел `casper-rw`. |
| **UI** | Слайдер размера persistence (как в Rufus: 0–до размера флешки). Только для Ubuntu-like (casper). |
| **Интеграция в layout** | При включённом persistence — добавлять второй раздел (ext4) или резервировать место в файле на FAT32. |
| **Патч загрузчика** | В `grub.cfg`/`syslinux.cfg` добавлять `persistent` в kernel cmdline. |

### 5. Остальной паритет
| Фича | Статус |
|---|---|
| **UEFI:NTFS** | Нет. Нужен драйвер UEFI:NTFS (из rufus/efi-ntfs) для загрузки NTFS-разделов на UEFI без нативной поддержки. |
| **Bad blocks + fake flash** | Есть `BlockChecker` (read-only + destructive write). Нет UI для запуска/показа результата. |
| **Windows To Go / OOBE** | Частично есть (`WindowsCustomizer`, `WindowsApplier`). Не допилено: выбор редакции, ESD→WIM, удаление OneDrive/Outlook. |
| **Скачивание Windows ISO** | Не нужно (или скрипт отдельно). |

### 6. Архитектура
| Модуль | Состояние |
|---|---|
| `IsoLayoutPlanner` | ✅ Решает разметку (single-volume для Windows + Linux Live). |
| `IsoWriter` | ✅ Выполняет план, вызывает `BootConfigPatcher`, `WindowsApplier`. |
| `BootloaderInstaller` | ❌ **Отсутствует**. Нужен отдельный класс для Syslinux/GRUB установки на готовый том. |

---

## 🎯 ПРИОРИТЕТЫ (рекомендуемый порядок)

1. **Syslinux install (BIOS)** — без этого многие образы не грузятся в legacy.
2. **Persistence (Ubuntu/Debian/Mint)** — киллер-фича Rufus, сильно повышает ценность.
3. **Distro-specific детект** — для специальных путей (openSUSE → DD, Arch → свои пути).
4. **UEFI:NTFS** — для Windows на старом железе без NTFS в firmware.
5. **Bad blocks UI** — довести `BlockChecker` до пользовательского интерфейса.

---

## 📁 ФАЙЛЫ, КОТОРЫЕ ПОТРЕБУЮТСЯ

### Новые
- `src/core/BootloaderInstaller.{h,cpp}` — установка Syslinux/GRUB на раздел.
- `src/core/SyslinuxTool.{h,cpp}` — обёртка над `syslinux`/`extlinux` (версия, установка, конфиг).
- `src/ui/PersistencePanel.{h,cpp}` — UI слайдер persistence.
- Расширение `IsoImageInfo` — `distroId`, `syslinuxVersion`.

### Существующие (правки)
- `src/core/IsoImage.{h,cpp}` — добавить `distroId`, версию syslinux.
- `src/core/IsoLayout.{h,cpp}` — учесть persistence-раздел в плане.
- `src/core/IsoWriter.cpp` — вызвать `BootloaderInstaller` после форматирования/распаковки.
- `src/ui/ImageOptionsPanel.cpp` — добавить persistence UI.
- `src/ui/MainWindow.cpp` — связать persistence с Job.
- `CMakeLists.txt`, `tests/CMakeLists.txt` — новые таргеты.

---

## 🔧 ТЕХНИЧЕСКИЕ ДЕТАЛИ

### Syslinux установка (как в Rufus)
```cpp
// Псевдокод
bool SyslinuxTool::install(const QString &devicePath, const QString &version) {
    // 1. Найти syslinux бинари в системе (/usr/share/syslinux, /usr/lib/syslinux)
    // 2. Скопировать ldlinux.sys, libcom32.c32, libutil.c32, menu.c32, vesamenu.c32...
    // 3. Вызвать: syslinux --install --directory /boot/syslinux /dev/sdX1
    // 4. Патчить syslinux.cfg: DEFAULT live, LABEL live, KERNEL /casper/vmlinuz, APPEND initrd=/casper/initrd boot=casper persistent
}
```

### Persistence layout
```
GPT:
  1. ESP (FAT32, 512 MiB) — только для Windows/Linux one-volume без persistence
  2. Main (FAT32) — весь контент ISO
  3. Persistence (ext4, размер по слайдеру) — ТОЛЬКО для casper-based
```
Или файловый persistence внутри Main (casper-rw файл) — проще, не требует 3-го раздела.

---

## 📝 ЗАМЕТКИ

- **Лицензия**: Rufus GPLv3 — совместима, можно смотреть исходники (`src/iso.c`, `src/syslinux.c`, `src/format.c`).
- **Тестирование**: Нужен набор тестовых ISO (Fedora, Ubuntu, openSUSE, Arch, Windows) + физические флешки.
- **CI**: Добавить прогон на реальных образах (в docker/qemu) — пока только unit-тесты.

---

## 📅 ИСТОРИЯ ИЗМЕНЕНИЙ

| Дата | Commit | Что |
|---|---|---|
| 2026-10-09 | 160c74d | BootConfigPatcher: патч CDLABEL с оригинальным PVD-лейблом |
| 2026-10-09 | b55ed46 | Single-volume layout для Linux Live (isLive, linuxOneVolume) |
| 2026-10-09 | 8632409 | Запись в AGENTS.md |

---

> **Примечание**: Этот файл — рабочий журнал/план. Коммиты в репозиторий делаются только по явному запросу владельца.