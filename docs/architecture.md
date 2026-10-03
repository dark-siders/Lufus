# Архитектура lufus

## Обзор

lufus — кроссплатформенное Qt 6 приложение для записи ISO/IMG образов на USB-накопители. Архитектура разделяет привилегированные операции (запись на блочные устройства) от пользовательского интерфейса через `pkexec` + JSON IPC.

---

## Компоненты

### 1. Пользовательский слой (UI) — `src/ui/`

| Класс | Назначение |
|-------|------------|
| `MainWindow` | Главное окно, координация, запуск записи через `RootAuthority` |
| `DeviceSelector` | Список накопителей, выбор, оценка риска (`SystemDiskFilter`) |
| `ImageOptionsPanel` | Параметры ISO: схема, цель, ФС, кластер, метка |
| `ProgressPanel` | Прогресс-бар, скорость, ETA, сообщения этапов |
| `LogDock` / `LogDialog` | Журнал операций (уровни Info/Warning/Error/Success) |
| `AboutDialog` / `BlockCheckDialog` | О программе / проверка битых блоков |

---

### 2. Системное ядро — `src/core/`

| Модуль | Назначение |
|--------|------------|
| `DeviceEnumerator` | `lsblk --json` + sysfs + mountinfo → список устройств с метаданными |
| `SystemDiskFilter` | Защита системных дисков (/, /boot, LVM/RAID/LUKS, swap) + предупреждение для внутренних |
| `MountInfo` | Парсинг `/proc/self/mountinfo` (точки монтирования, ro/rw, btrfs, swap) |
| `RawWriter` | DD-режим: побайтовая запись, read-back верификация, отмена, лимит байт |
| `BlockChecker` | Параллельное чтение блоков (до 32 потоков), карта битых секторов, разрушающий режим |
| `PartitionTable` | MBR (4 primary), GPT (primary + backup), CRC32, GUID mixed-endian, гибридный MBR |
| `IsoImage` | Парсинг ISO9660 PVD, El Torito boot catalog, hybrid MBR, оценка размера содержимого |
| `IsoLayout` / `IsoWriter` | Планирование UEFI (ESP + main) / BIOS, запись GPT/MBR/hybrid, ESP extraction, backup GPT |
| `FilesystemFormatter` | `mkfs.vfat/ntfs/ext4/exfat`, валидация кластера, метка, выполнение процессов |
| `MountGuard` | Безопасное размонтирование/монтирование, защищённые точки, временные каталоги |
| `IsoExtractor` | libarchive (ISO9660) + bsdtar fallback, EFI prefix filter, path safety |
| `IsoImageBuilder` | Синтетический ISO9660 для тестов (path tables, nested dirs, both-endian) |
| `MountGuard` | Безопасное размонтирование/монтирование, защищённые точки, временные каталоги |

---

### 3. Привилегированный воркер — `src/main.cpp` + `RootAuthority` / `WriteWorker`

```
┌─────────────────────────────────────────────────────────────┐
│                      MainWindow (UI)                        │
│  - собирает WriteJob                                        │
│  - RootAuthority.start(job)                                 │
└──────────────────────┬──────────────────────────────────────┘
                       │ pkexec + JSON stdin/stdout
                       ▼
┌─────────────────────────────────────────────────────────────┐
│                    runPrivilegedWorker()                    │
│  - Ревалидация: путь образа, устройство, SystemDiskFilter  │
│  - ISO:  IsoWriter::run(job, progress_cb, cancel_cb)       │
│  - DD:   RawWriter::run(opts, progress_cb, cancel_cb)      │
│  - JSON события: progress (stage, done/total/speed/msg)    │
│    done / error                                             │
└─────────────────────────────────────────────────────────────┘
```

**JSON протокол (stdout):**
```json
{"event":"progress","stage":"analysing","done":0,"total":100,"speed":0,"message":"Читаю образ...","device":"/dev/sdb"}
{"event":"done","written":123456789,"total":123456789,"verified":true,"device":"/dev/sdb"}
{"event":"error","message":"...","device":"/dev/sdb"}
```

---

### 4. Тесты — `tests/`

| Файл | Покрытие |
|------|----------|
| `tst_core.cpp` | CRC32 known values, GPT mixed-endian GUIDs, CRC with zeroed field |
| `tst_devices.cpp` | DeviceEnumerator (lsblk JSON, mountinfo), SystemDiskFilter decisions |
| `tst_deviceselector.cpp` | UI: системный диск виден но не выбирается |
| `tst_rawwriter.cpp` | DD: limits, write/read-back, verify, cancel, block check |
| `tst_blockcheck.cpp` | BlockChecker: map, destructive, progress, cancel |
| `tst_isomode.cpp` | ISO: PVD/El Torito/hybrid parse, GPT round-trip, layout UEFI/BIOS, extractor + prefix, FS validation |

---

## Поток данных (ISO write)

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

## Ключевые решения

| Область | Решение |
|---------|---------|
| **Привилегии** | `pkexec` + JSON IPC; привилегированный процесс не держит UI |
| **GPT GUID** | Mixed-endian (Data1/2/3 LE, Data4 BE), всегда 16 байт |
| **Both-endian ISO9660** | LE-first (offset), BE-second (offset+4/2) — исправлено под libarchive |
| **GPT Backup** | 33 сектора в конце диска (entries + header), тот же Disk GUID |
| **Hybrid MBR** | Merge 440 байт bootstrap + partition entries для BIOS boot |
| **ESP extraction** | Отдельный FAT32 раздел (512 MiB), prefix="EFI" |
| **DD verify** | Read-back chunked compare, first mismatch offset |
| **Block check** | Parallel `pread` (32 threads), destructive overwrite mode |
| **Path safety** | libarchive `ARCHIVE_EXTRACT_SECURE_*`, prefix filter, `AE_IFREG` only |
| **Theme** | QSS + runtime dark/light/system switching (planned) |

---

## Сборка и зависимости

```
CMake 3.21+, Qt 6.2+ (Core, Gui, Widgets, Concurrent)
libarchive, Threads
util-linux, gptfdisk, dosfstools, ntfs3g, exfatprogs, e2fsprogs, udisks, polkit
```

**Nix:** `flake.nix` + `default.nix` (stable nixos-26.05, без unstable)

---

## Тестирование

```bash
nix develop
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
```

Все 6 тестовых наборов, 27 тестов — зелёные.

---

## AppImage

Скрипт `scripts/build-appimage.sh`:
- Собирает через `cmake --install DESTDIR=AppDir`
- Excludelist: glibc, libstdc++, libgcc, libpthread, librt, libdl, libm, ld-linux
- `appimagetool deploy --exclude-file` (Docker fallback)
- Результат: `lufus-<version>-x86_64.AppImage`

---

## Дальнейшее развитие (Phase 8)

- i18n (ru/en), runtime theme switching
- QSettings (window state, device list)
- Error log file + crash dump
- Real hardware testing (UEFI, BIOS, blank media)