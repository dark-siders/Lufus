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
| `ChecksumDialog` | Контрольные суммы образа (MD5/SHA-1/SHA-256), копирование и сверка с эталоном |
| `PersistencePanel` | Опция persistence (файл `writable`) для Ubuntu/Mint Live |
| `WindowsOptionsPanel` | Диалог «Настроить установку Windows?» — параметры WUE |
| `DownloadDialog` | Мастер загрузки образа (Windows/UEFI Shell): версия→выпуск→издание→язык→архитектура, прогресс, отмена |

---

### 2. Системное ядро — `src/core/`

| Модуль | Назначение |
|--------|------------|
| `DeviceEnumerator` | `lsblk --json` + sysfs + mountinfo → список устройств с метаданными; логический/физический сектор (`queue/{logical,physical}_block_size`, advanced format) |
| `SystemDiskFilter` | Защита системных дисков (/, /boot, LVM/RAID/LUKS, swap) + предупреждение для внутренних |
| `MountInfo` | Парсинг `/proc/self/mountinfo` (точки монтирования, ro/rw, btrfs, swap) |
| `RawWriter` | DD-режим: побайтовая запись, read-back верификация, отмена, лимит байт |
| `SecureErase` | Режим Erase: перезапись всего носителя нулями или случайными данными (`/dev/urandom`), размонтирование перед стартом, прогресс и отмена |
| `AutorunFiles` | Расширенная метка тома: `autorun.inf` (`[autorun]`, CRLF) + иконка в корне контентного раздела (ISO/Non bootable) |
| `BlockChecker` | Параллельное чтение блоков (до 32 потоков), карта битых секторов, разрушающий режим |
| `PartitionTable` | MBR (4 primary), GPT (primary + backup), CRC32, GUID mixed-endian, гибридный MBR |
| `IsoImage` | Парсинг ISO9660 PVD, El Torito boot catalog, hybrid MBR, оценка размера содержимого |
| `IsoLayout` / `IsoWriter` | Планирование: Windows UEFI (ESP + main) / BIOS, **Linux Live single-volume** (один FAT32-том, isEsp+wholeContent), **Non bootable** (один раздел на весь диск), запись GPT/MBR/hybrid, ESP extraction, backup GPT, **NTFS + UEFI:NTFS** для Windows >4 ГБ, **полное форматирование** (`wipeRange` — затирание области раздела нулями), обратное чтение записанного (`WriteVerifier`) |
| `FilesystemFormatter` | `mkfs.vfat/ntfs/ext4/exfat`, валидация кластера, метка, размер сектора (`sectorSize`, FAT32 `-s`), выполнение процессов |
| `MountGuard` | Безопасное размонтирование/монтирование, защищённые точки, временные каталоги |
| `IsoExtractor` | libarchive (ISO9660) + bsdtar fallback, EFI prefix filter, path safety, UDF через 7z, распаковка с трансформациями и WIM split |
| `IsoImageBuilder` | Синтетический ISO9660 для тестов (path tables, nested dirs, both-endian) |
| `SyslinuxTool` / `BootloaderInstaller` / `GrubTool` | BIOS-загрузчики Linux Live: установка Syslinux (+модули `.c32`), staging в корень и установка boot-сектора, GRUB BIOS |
| `BootConfigPatcher` | Идемпотентная правка загрузочных параметров (`persistent`, метка `CDLABEL`) |
| `Persistence` | Создание/очистка файла `writable` (ext4, fallback ext2), лимиты размера |
| `ImageChecksum` | Контрольные суммы образа (MD5/SHA-1/SHA-256) за один проход, с прогрессом и отменой |
| `WriteVerifier` | Обратное чтение после записи: сверка регионов (таблицы разделов, готовые образы) и сигнатур ФС разделов |

---

### 3. Windows-модификации (Phase 9) — `src/core/windows/`

| Модуль | Назначение |
|--------|------------|
| `WindowsImage` | Детект Windows ISO: `sources/install.wim|esd`, `sources/boot.wim`, `ei.cfg`, номер сборки, признак Win11 22H2+ |
| `WindowsUnattend` | Генерация `autounattend.xml`: `LocalAccounts`, `ProtectYourPC=3`, locale, `RunSynchronousCommand` для SkuSiPolicy (LabConfig сюда **не** пишется), `HideOnlineAccountScreens` |
| `RegistryHive` | Офлайн-правка `SYSTEM` из `boot.wim` через `reged` (chntpw): извлечение → `.reg` import → верификация |
| `WimTool` | Обёртка над `wimlib-imagex`: `info --xml`, `dir`, `extract`, `update` (на месте), безопасность путей, таймауты, отмена |
| `WindowsCustomizer` | Оркестратор: входные опции → план `TransformAction` (LabConfig, appraiserres rename, unattend в boot.wim или Panther), оценка прироста, проверка размера носителя |
| `WindowsApplier` | Исполнение WIM-правок на примонтированном разделе: группировка по WIM, извлечение hive/ unattend во временный каталог, `RegistryHive::applyDwords`, `WimTool::update` одной командой на образ, отмена, верификация |
| `UnattendOptions` | Сохранение/загрузка опций Windows (без пароля) в `QSettings` |

---

### 3a. Загрузка образов — `src/core/download/`

| Модуль | Назначение |
|--------|------------|
| `WindowsIsoCatalog` | Каталог версий/выпусков/изданий (productEditionId) и построение URL цепочки Microsoft; константы (org_id, profile, instanceId); парсеры SKU/ссылок/ov-df/архитектур UEFI Shell |
| `WindowsIsoService` | Асинхронная цепочка запросов к API Microsoft (locale-check → ov-df → getsku → links), слияние языков, сигналы `languagesReady`/`linksReady`/`failed`; ветка UEFI Shell без сессий |
| `HttpClient` (абстракция) | Интерфейс GET с referer/no-redirect/callback — позволяет подменять сеть в тестах |
| `QNetworkHttpClient` | Реализация на `QNetworkAccessManager` (UA, Referer, redirect policy) |
| `FileDownloader` | Скачивание файла с прогрессом/отменой, запись во временный `.part` + rename |

**План преобразований (`TransformAction`)** сериализуется в `WriteJob`, передаётся в привилегированный воркер через JSON stdin, и там исполняется:

- **InjectFile / ReplaceFile / DeleteFile / RenameFile** → через `IsoExtractor` при распаковке (appraiserres, unattend на носитель)
- **InjectUnattend** (`injectIntoBootWim=true`) → `wimlib-imagex update` в `sources/boot.wim` под корнем `/Autounattend.xml`
- **PatchRegistry** → извлечь `Windows/System32/config/SYSTEM` из `boot.wim` (индекс читается из заголовка WIM через `WimTool::bootIndex()`, 0 → образ 1), импорт `.reg` через `reged`, `wimlib-imagex update` обратно

**Инъекция unattend** (как в Rufus 4.15):
- если `boot.wim` есть и unattend содержит секцию `<WindowsPE>` → файл кладётся в `boot.wim` как `/Autounattend.xml`
- иначе → на носитель по пути `sources/$OEM$/$$/Panther/unattend.xml`
- `install.wim` **не трогается** (только чтение)

**appraiserres.dll** — всегда: переименовывается в `appraiserres.bak`, на месте создаётся пустой файл (отключает аппрейзер полностью).

**LabConfig** (обход TPM/Secure Boot/RAM/CPU/Storage): пять DWORD в `HKLM\SYSTEM\Setup\LabConfig` — `BypassTPMCheck`, `BypassSecureBootCheck`, `BypassRAMCheck`, `BypassCPUCheck`, `BypassStorageCheck` = 1.

**Офлайн-учётка**: `LocalAccounts` в unattend + `HideOnlineAccountScreens=1` (документированный Microsoft) + legacy `BypassNRO=1`.

---

### 4. Привилегированный воркер — `src/main.cpp` + `RootAuthority`

```
┌─────────────────────────────────────────────────────────────┐
│                      MainWindow (UI)                        │
│  - собирает WriteJob (в т.ч. transforms + reserve)          │
│  - prepareWindowsCustomization() → диалог, план             │
│  - RootAuthority.start(job)                                 │
└──────────────────────┬──────────────────────────────────────┘
                       │ pkexec + JSON stdin/stdout
                       ▼
┌─────────────────────────────────────────────────────────────┐
│                    runPrivilegedWorker()                    │
│  - Ревалидация: канонический путь, S_ISBLK, обязательное    │
│    совпадение с enumeration (lsblk) + SystemDiskFilter      │
│  - ISO:  IsoWriter::run(job, progress_cb, cancel_cb)       │
│  - Non bootable: IsoWriter::runFormat(job, ...)            │
│  - DD:   RawWriter::run(opts, progress_cb, cancel_cb)      │
│  - Erase: SecureErase::run(opts, progress_cb, cancel_cb)   │
│  - JSON события: progress (stage, percent|done/total,      │
│    speed, msg), done / error / cancelled                    │
└─────────────────────────────────────────────────────────────┘
```

**JSON протокол (stdout):**
```json
{"event":"progress","stage":"analysing","percent":0,"speed":0,"message":"Читаю образ...","device":"/dev/sdb"}
{"event":"progress","stage":"writing","done":524288000,"total":4294967296,"speed":31457280,"device":"/dev/sdb"}
{"event":"progress","stage":"erasing","done":1048576000,"total":16000000000,"speed":42000000,"device":"/dev/sdb"}
{"event":"done","written":123456789,"total":123456789,"verified":true,"device":"/dev/sdb"}
{"event":"error","message":"...","device":"/dev/sdb"}
{"event":"cancelled","written":123456789,"device":"/dev/sdb"}
```

Этап (`stage`) берётся из реальной фазы записи (`Stage.kind`), а не выводится из
процента. При отмене записи воркер размонтирует носитель и обнуляет первые и
последние 1 МиБ, чтобы частичный образ не выглядел загрузочным (и в DD-режиме
тоже — после первой записанной страницы). В режиме Erase откат не нужен: отмена
оставляет уже перезаписанный диапазон затёртым (это и есть цель), воркер только
сообщает событие `cancelled` с числом записанных байт.

---

### 5. Тесты — `tests/`

| Файл | Покрытие |
|------|----------|
| `tst_core.cpp` | CRC32 known values, GPT mixed-endian GUIDs, CRC with zeroed field |
| `tst_devices.cpp` | DeviceEnumerator (lsblk JSON, mountinfo), SystemDiskFilter decisions |
| `tst_deviceselector.cpp` | UI: системный диск виден но не выбирается |
| `tst_rawwriter.cpp` | DD: limits, write/read-back, verify, cancel, block check |
| `tst_blockcheck.cpp` | BlockChecker: map, destructive, progress, cancel |
| `tst_isomode.cpp` | ISO: PVD/El Torito/hybrid parse, GPT round-trip, layout UEFI/BIOS, extractor + prefix, FS validation, extractor transforms, NTFS+UEFI:NTFS layout, WIM split |
| `tst_windowsinfo.cpp` | Детект Windows ISO (WIM/ESD, ei.cfg форматы, build number, 25H2/26H2 idwbinfo) |
| `tst_wimtool.cpp` | wimlib: info/dir/extract/update round-trip на синтетическом WIM |
| `tst_registry.cpp` | reged import/export round-trip на синтетическом REGF hive (+ real SYSTEM hive по env) |
| `tst_windowsunattend.cpp` | XML structure, escaping, well-formedness, PE section detection, locale component |
| `tst_windowscustomizer.cpp` | План действий, reserve, warnings, needsWimTools |
| `tst_windowsoptionspanel.cpp` | UI валидация, сохранение/загрузка, пароль только в памяти |
| `tst_i18n.cpp` | Каталоги переводов, контексты, ресурсы |
| `tst_syslinux.cpp` | Syslinux: install, modules, CDLABEL patch, BIOS bootloader |
| `tst_persistence.cpp` | Persistence: creation of `writable`, size limits, boot config patch |
| `tst_checksum.cpp` | Контрольные суммы: эталонные векторы MD5/SHA-1/SHA-256, отмена, прогресс, подбор алгоритма |

---

## Поток данных (ISO write)

```
User selects ISO + USB
        │
        ▼
MainWindow.currentJob() → WriteJob
        │
        ▼
prepareWindowsCustomization()  ── Windows ISO? ── диалог → план (transforms, reserve)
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
        ├─ IsoLayoutPlanner::plan() → partitions (ESP + main / single) + reserve
        ├─ buildTables() → GPT/MBR + hybrid MBR + backup GPT
        ├─ writeAt(0, tables) → partition table
        ├─ For each partition:
        │    partitionPath() → /dev/sdXN
        │    waitForPartitionNode()
        │    mkfs.* (Fat32/NTFS/exFAT/ext4)
        │    mount → IsoExtractor::extract/extractWithTransforms(prefix="EFI" for ESP)
        │    sync → umount
        │    **WIM patch** (если needsWimTools): WindowsApplier::applyWimActions()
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
| **WIM update** | На месте (`wimlib-imagex update`), метаданные сохраняются, перезаписи нет |
| **SYSTEM hive** | Извлекается из boot.wim, патчится reged, возвращается — никакого temp-файла WIM на хосте |
| **unattend** | Один XML со всеми пунктами; путь (boot.wim vs Panther) — по наличию PE-секции |
| **appraiserres** | Rename + zero-file — как у Rufus |
| **Windows >4 GB** | **Авто: NTFS + UEFI:NTFS** (GPT: контент=Basic Data, загрузчик=ESP; MBR: контент=0x07, ESP=0xEF). Если **явно выбрана FAT32** — WIM split на лету (`install.swm` < 4 ГБ) в `/tmp` → `sources/` |
| **Linux Live** | UEFI: **single-volume FAT32** (ESP+LiveOS на одном разделе, тип Basic Data). BIOS: Syslinux (модули .c32); для GRUB-only (openSUSE) — GRUB BIOS (`grub-install --target=i386-pc` на весь диск), проверен на железе. Persistence: файл `writable` (ext4/ext2) в корне FAT32 |
| **Theme** | QSS + runtime dark/light/system switching, QSettings persistence |
| **Загрузка образов** | Каталог Microsoft зашит (как Fido), асинхронная цепочка запросов; `HttpClient` — абстракция для тестов; UEFI Shell тянется с GitHub |
| **i18n** | lupdate + lrelease, английский = source, русский в `.ts`, runtime switch |

---

## Сборка и зависимости

```
CMake 3.21+, Qt 6.2+ (Core, Gui, Widgets, Concurrent, Test)
libarchive, Threads
util-linux (lsblk, mount, umount, sync, udevadm), polkit (pkexec)
dosfstools (mkfs.vfat), ntfs3g (mkfs.ntfs), exfatprogs (mkfs.exfat), e2fsprogs (mkfs.ext4/ext2)
wimlib (wimlib-imagex), chntpw (reged) — для Windows-модификаций
syslinux (syslinux/extlinux), grub2 (grub-install/grub-mkimage) — BIOS-загрузчики Linux Live
p7zip (7z) — UDF-образы Windows, libarchive/bsdtar — ISO9660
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

Все 15 тестовых наборов — зелёные.

---

## Упаковка (.deb)

Скрипт `scripts/build-deb.sh`:
- Сборка в контейнере Ubuntu 22.04 (glibc 2.35) через `dpkg-buildpackage` + `debhelper` — совместимость с Ubuntu 22.04+ и Debian 12+
- `debian/rules` опирается на `install()`-правила CMake (бинарь, `.desktop`, metainfo, polkit policy, man-страница, иконка)
- Внешние утилиты (wimlib, 7z, reged, `mkfs.*`, syslinux, GRUB) объявлены в `Depends` и подтягиваются автоматически
- Результат: `build-deb/lufus_<version>-1_amd64.deb`

---

## Дальнейшее развитие

- Legacy BIOS boot (гибридный MBR / Syslinux / GRUB BIOS) на старом железе
- Флешка с битыми секторами → BlockChecker
- Разные ФС (FAT32/NTFS/exFAT/ext4): запись/чтение, ручной размер кластера
- Реальный persistence-сеанс (Ubuntu/Mint) на железе
- Автообновление (проверка версии на GitLab)