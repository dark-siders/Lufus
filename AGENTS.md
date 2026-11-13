# AGENTS.md — журнал проекта lufus

Нативный аналог Rufus для Linux: запись ISO/IMG на USB, схема MBR/GPT, BIOS/UEFI,
ФС FAT32/NTFS/ext4/exFAT, проверка на битые блоки. Компоновка Rufus 1:1, но
иконка/лого/название свои (проект не связан с Rufus/Aibo, чужие товарные знаки не
используются).

> Рабочий журнал: решения, статус, ключевые уроки. Правки в
> `~/.config/opencode/AGENTS.md` (глобальный) — отдельно, по явному разрешению.

---

## 1. Зафиксированные решения (согласовано с владельцем)

| Вопрос | Решение |
|---|---|
| Стек | C++17 + Qt 6 Widgets, без QML |
| Режимы записи | `ISO` (разметка + распаковка образа), `DD-RAW` (побайтовая запись), `Non bootable` (разметка + форматирование без образа) — переключатель в UI |
| Привилегии | `pkexec` + polkit-action; job передаётся привилегированному процессу через stdin |
| Упаковка | `CMakeLists.txt` + `.deb` (`debian/`, `scripts/build-deb.sh`) + `flake.nix`/`default.nix` для NixOS |
| Внешний вид | Компоновка Rufus 1:1, собственные иконка/лого/название |
| Имена | бинарь/пакет `lufus`, APP_ID `org.lufus.Lufus`; C++ неймспейс — `lufus` (совпадает с именем проекта) |
| Windows-опции | Паритет с Rufus: unattend + офлайн-правка реестра в `boot.wim`. Выбор редакции, ESD→WIM и удаление OneDrive/Outlook — НЕ делаем |
| Windows To Go | Портативная Windows 10/11 на USB: GPT + UEFI, ESP 300 МиБ + NTFS, `wimlib-imagex apply` на несмонтированный раздел, собственный BCD через `hivexsh` (без Wine и `bcdboot`); обход OOBE в ответном файле, WinRE отключён |
| Linux Live | Mint/Ubuntu/Debian в ISO-режиме (single-volume + persistence); BIOS-загрузка Syslinux, для GRUB-only (openSUSE) GRUB BIOS реализован и проверен на железе |
| Лицензия | GPL-3.0-or-later |
| CI | GitLab CI (`.gitlab-ci.yml`): `nix flake check` + сборка в devShell + `ctest` + `nix build .#lufus`; добавлен 2026-10-19 (был отложен, владелец пересмотрел) |

## 2. Каналы распространения

1. **`.deb`** (основной) — `scripts/build-deb.sh` + `debian/`, сборка в контейнере
   Ubuntu 22.04 (`packaging/docker/Dockerfile.deb`, glibc 2.35) через
   `dpkg-buildpackage` + `debhelper`; совместим с Ubuntu 22.04+ и Debian 12+.
   Внешние утилиты объявлены в `Depends`.
2. **NixOS/nixpkgs** — `default.nix` (нативная сборка) и `flake.nix`
   (`nixpkgs-nixos-26.05`, только stable, без unstable).
3. **`.rpm`** (Fedora) — `scripts/build-rpm.sh` + `packaging/rpm/lufus.spec`,
   сборка в контейнере Fedora (`packaging/docker/Dockerfile.rpm`) через
   `rpmbuild`; версия передаётся из `CMakeLists.txt`, исходники упаковываются
   из файлов git. Внешние утилиты объявлены в `Requires`.

> AppImage **снят с поддержки** (2026-10-13): владелец проверил `.deb` на железе.
> `packaging/docker/Dockerfile.appimage` оставлен на случай возврата, но скрипты,
> AppRun и документация AppImage удалены (см. §9.14).

## 3. Структура репозитория

```
CMakeLists.txt        — сборка (cmake/)
flake.nix default.nix — NixOS-пакет
debian/               — упаковка .deb (control, rules, changelog, copyright)
packaging/            — desktop/, metainfo/, polkit/, icons/, rpm/lufus.spec,
                        docker/Dockerfile.deb, docker/Dockerfile.rpm
scripts/              — build-deb.sh, build-rpm.sh, gen-autorun-ico.py
src/core/             — системная логика:
  DeviceEnumerator/MountInfo/SystemDiskFilter …  — устройства и защита
  RawWriter/BlockChecker …                        — DD и проверка носителя
  SecureErase/AutorunFiles …                      — стирание и метка/иконка тома
  IsoImage/IsoLayout/IsoWriter/IsoExtractor/      — режим ISO
  PartitionTable/FilesystemFormatter …             — разметка и ФС
  BootloaderInstaller/SyslinuxTool/GrubTool/       — загрузчики Linux Live
  BootConfigPatcher/Persistence …                  — persistence
  RootAuthority/WriteWorker …                      — поток и привилегии
  ImageChecksum/WriteVerifier …                    — суммы и verify
  windows/              — Windows: привилегии, WIM, unattend, реестр, BCD, Windows To Go
  download/             — загрузка образов (каталог, сервис, HTTP, downloader)
src/ui/               — MainWindow, DeviceSelector, ImageOptionsPanel, WindowsOptionsPanel, PersistencePanel, DownloadDialog, ChecksumDialog, LogDock …
src/cli/              — headless-режим: CliOptions (каталог опций и проверки), CliRunner (запись без GUI)
src/resources/        — QSS, иконки, переводы (ru/en), uefi-ntfs.img, autorun/autorun.ico, windows/bcd/
tests/                — модульные тесты (Qt Test)
docs/                 — документация (ru/en), man-страница (lufus.1.in)
```

## 4. Актуальный статус

Единая таблица — в README, раздел «Статус возможностей» (ru+en). Журнал прогонов на
железе — `docs/testing.md`. Сводка:

### 4.1 Проверено на реальном железе
- Запись ISO (разметка + распаковка); DD-RAW с обратной верификацией; Non bootable.
- MBR и GPT; BIOS и UEFI; FAT32 / NTFS / exFAT; ext4 (Fedora Everything, GPT+UEFI, 4 КБ).
- Кластер FAT32 64 КБ (Nintendo Switch); быстрое и полное форматирование (FAT32).
- Windows 10/11: unattend, обход проверок, локальная учётка, UEFI + Secure Boot;
  Windows >4 ГиБ: NTFS + UEFI:NTFS и FAT32 + split WIM (26H2, GPT + UEFI).
- Windows To Go: Windows 10 и Windows 11 (GPT + UEFI, ESP 300 МиБ + NTFS);
  обход OOBE, WinRE-фикс и сброс dirty-флага проверены на железе (§9.44–§9.47).
- Linux Live: UEFI single-volume; BIOS (Syslinux, Mint, MBR); BIOS GRUB-only (openSUSE).
- Persistence: casper (Ubuntu/Mint, файл `writable`) и live-boot (Debian Live,
  раздел `persistence`) — BIOS и UEFI; установка Mint в UEFI.
- Контрольные суммы и verify; проверка битых блоков (на исправном носителе,
  битых не найдено); безопасное стирание нулями до конца + случайными данными и
  отмена; защита системных дисков; встроенная загрузка
  Windows ISO и UEFI Shell; темы (тёмная/светлая/системная); локализация ru/en;
  упаковка `.deb` и пакет NixOS.
- Полный CLI-режим записи во всех режимах (ISO, DD, Non bootable, Erase, WTG,
  Windows-опции, `--list-editions`, `--dry-run`, JSON) — прогон на носителе
  2026-11-13 (§9.51).
- Сборка `.rpm` (Fedora): `scripts/build-rpm.sh` + rpmbuild в контейнере
  Fedora 42, пакет собирается и ставится (§9.51).

### 4.2 На железе не проверялось (🟡)
- Advanced format: реальная запись на 4Kn-носителе (нет железа). Отображение
  4Kn (`4096e/4096n`) и предупреждение проверены через `null_blk` (§9.32);
  512e-носитель тоже не гонялся.

> Проверено на железе (2026-10-20): проверка битых блоков (битых не найдено,
> исправный носитель); полное стирание нулями до конца + обнуление; persistence
> live-boot (Debian Live) в **BIOS и UEFI** (§9.33); установка Mint в UEFI и
> регрессия casper-пути (`writable` + `persistent`). См. `docs/testing.md`.
> Ранее: третья волна (§9.22: метка/иконка, «Save log», Erase — нули и случайные
> данные + отмена, §9.25), четвёртая (§9.23/§9.24: полное форматирование и отмена,
> advanced format через `null_blk`), пятая (§9.28: байтовый прогресс ISO + живой
> журнал, полный прогон), шестая (§9.27: O_DIRECT-хвост, онлайн-обновление журнала).

> Матрица ФС × размеры кластеров закрыта на железе (FAT32/NTFS/exFAT, §9.30/§9.31);
> ext4 проверялся ранее (Fedora Everything, 4096, §9.17), в Non bootable недоступен
> по дизайну.

### 4.3 Не реализовано
persistence для Fedora Live (overlay). FreeDOS/MS-DOS — **не планируется**
(сознательный отказ, §9.33). Windows To Go реализован и проверен на железе
(Windows 10 и 11, §9.47).

### 4.4 Планы (не согласовано)
Бэклог паритета с Rufus и план Windows To Go удалены 2026-11-09 как
выполненные (история решений — журнал §9). Открытых пунктов не осталось;
единственное исключение — persistence для Fedora Live (отказ владельца,
2026-10-20). FreeDOS/MS-DOS — «не делаем» (§4.3).

## 5. Сборка и тесты

Сборка — только через `nix develop` (системных cmake/Qt6 нет):
```
nix develop
cmake -S . -B build -G Ninja && cmake --build build
ctest --test-dir build --output-on-failure      # 21/21
nix build .#lufus                                # пакет
```
- Пакеты: `scripts/build-deb.sh` (Ubuntu 22.04), `scripts/build-rpm.sh`
  (Fedora, `rpmbuild`); оба требуют docker.
- Имя `LUFUS_APP_NAME`/`LUFUS_APP_ID` задаётся в `CMakeLists.txt`.
- `nix build` иногда падает ICE gcc — лечится `--max-jobs 1 --cores 2`.
- **В `nix build` попадают только git-индексированные файлы** (`git add -N`);
  `build/` исключён.
- CI (`.gitlab-ci.yml`): `flake-check` (`nix flake check --no-build`) и
  `build-and-test` (devShell + cmake/ninja + ctest + `nix build`). `--all-systems`
  не используется: syslinux не поддерживает aarch64. Тесты — `QT_QPA_PLATFORM=offscreen`.
- Исходный язык приложения — **английский**, русский только в `lufus_ru.ts`;
  сборка `.qm` автоматическая (`lrelease` + цель `lufus_translations`).
- `lupdate` не видит переводы за собственной обёрткой (`cliText("…")`).
  В `src/cli/` вызовы `QCoreApplication::translate("lufus::Cli…", "…")` пишутся
  напрямую — иначе строки не попадают в `.ts` (§9.48).
- Иконки: `QIcon(":/icons/*.svg")` требует плагин `qtsvg` (`libqsvg.so`) — добавлен
  в `default.nix`, devShell и deb-образ; без него SVG молча пустые.

## 6. Ядро и архитектура

**Устройства и защита.** `MountInfo` (разбор `/proc/self/mountinfo`, unescape,
btrfs/swap), `DeviceEnumerator` (`lsblk --json` + sysfs + mountinfo; парсеры
тестируются через `Options::sysfsRoot`), `SystemDiskFilter` (жёсткий запрет
системных носителей, LVM/RAID/LUKS, активного swap; подтверждение для внутренних
дисков). Замечания: `DeviceInfo::writable` справочное (реальные права даёт
pkexec); пустой список — не ошибка; `bus` берётся из `TRAN`, из sysfs — только
если `TRAN` пуст.

**DD и проверка носителя.** `RawWriter` (запись блоками, отмена, `checkLimits()`,
read-back verify), `BlockChecker` (до 32 потоков, карта битых блоков, разрушающий
режим). Замечания: носитель открывается без `O_CREAT`; размер блочного —
`BLKGETSIZE64`, файла — `lseek`; короткий хвост дополняется нулями; проверка
по умолчанию read-only, разрушающая — по снятию галочки.

**Режим ISO.** `IsoImage` (PVD/El Torito ISO9660, hybrid MBR), `PartitionTable`
(MBR 4 primary + GPT с CRC32 и резервной копией), `FilesystemFormatter`
(vfat/ntfs/ext4/exfat + метка), `MountGuard`, `IsoExtractor` (libarchive, fallback
bsdtar/7z, префикс EFI, безопасность путей), `IsoLayout`/`IsoWriter`,
`IsoImageBuilder` (синтетический ISO9660 для тестов). Замечания:
- both-endian поля писать **LE-first** (`putBothEndian32/16`), иначе libarchive
  «Unrecognized archive format»;
- GPT с backup и общим disk GUID; hybrid MBR объединяется с защитной/обычной,
  bootstrap 440 байт переносится;
- UEFI-ESP = отдельный FAT32 **512 MiB** только с `EFI/`;
- тип GPT выбирается по роли, а не по ФС; контент → Basic Data, ESP → ESP-тип
  (см. §9.2).

**Поток и привилегии.** `WriteWorker` в `QThread` (этапы, прогресс, скорость,
отмена), `RootAuthority` (pkexec + JSON через stdin/stdout; воркер запускается тем
же бинарём — путь = `exec.path` polkit-политики), ISO/DD/Format/WTG-режимы в
`runPrivilegedWorker`, ревалидация задания и запрет системного носителя в
root-процессе, `Job`/`Progress` JSON-контракт, `main.cpp --worker-path`
(pkexec чистит окружение — PATH передаётся явно).

**Windows To Go.** `WindowsToGoWriter` (оркестрация: резерв разделов ro от
devmon, разметка ESP 300 МиБ + NTFS, `wimlib-imagex apply` на raw-раздел,
`ntfsfix -d`, копирование загрузчика, ответный файл, правка реестра, BCD),
`BcdBuilder` (сборка из `BCD-RUFUS` через `hivexsh`, device-элемент строго
**88 байт**, проверка объектов и значений ссылок, fail-closed),
`BcdBcdboot` (fallback-путь через Wine, на обычной установке недоступен).
Ключевые уроки — §9.38–§9.47.

## 7. Windows-паритет (как у Rufus)

Модификации, которые Rufus делает по кнопке START. Свой редактор ISO9660 не нужен:
содержимое распаковывается в примонтированный раздел, файлы инъецируются, WIM
правится **на месте**.

**Механизм Rufus.** Он **не патчит исполняемые файлы**: офлайн-правка реестра в
`boot.wim` + `unattend.xml`. **Правится только `boot.wim`** — unattend кладётся в
корень как `Autounattend.xml` (если есть секция `WindowsPE`), иначе в
`sources/$OEM$/$$/Panther/unattend.xml`; в `install.wim` unattend не кладётся.
`SYSTEM`-hive извлекается из `boot.wim`, ключи добавляются, hive возвращается.
`sources\appraiserres.dll` заменяется пустым файлом.

**Матрица паритета**

| Пункт WUE | Механизм |
|---|---|
| Обход RAM/SecureBoot/TPM | `HKLM\SYSTEM\Setup\LabConfig` (5 ключей) — офлайн-правка `SYSTEM`; плюс пустой appraiserres |
| Обход онлайн-учётки | `LocalAccounts` + `HideOnlineAccountScreens`; `BypassNRO` — legacy |
| Отключение телеметрии | `ProtectYourPC=3` в unattend |
| Локальная учётка | `LocalAccounts`; пароль только в памяти |
| Регион | язык/регион хоста в unattend |
| BitLocker | снятие флагов автошифрования в unattend |
| SkuSiPolicy.p7b | `RunSynchronousCommand` при первом входе копирует файл из установленной системы на ESP (KB5042562) |
| CA 2023 bootloaders | на ISO 25H2 уже встроены |

**Решения владельца.** Выбор редакции и ESD→WIM не делаются (Setup сам показывает
выбор; плата — мульти-редакционный ISO не ужимается, «projected size» считается
по полному образу). WIM правит root-воркер на месте. OneDrive/Outlook не удаляются,
меню QoL не реализуется.

**Модули.** `WindowsImage` (детект `install.wim|esd`, `boot.wim`, `ei.cfg`,
`idwbinfo.txt`, номер сборки, «projected size»/`fitsDevice()`; входы `inspectIso()`
и `inspectDirectory()`; пути в нижний регистр; номер сборки — первая группа ≥4
цифр), `RegistryHive` (extract hive, `.reg` в ANSI+CRLF, `reged -C -I`; **`-C`
обязателен**, успех `reged -x` — по содержимому), `WimTool` (`info --xml` UTF-16 с
BOM, `dir`, `extract --preserve-dir-structure`, `update` через stdin;
`bootIndex()`; `--no-progress` не существует; `add` — сначала источник на диске),
`WindowsUnattend` (не экранировать значения вручную), `WindowsCustomizer`
(план преобразований и резерв места), `WindowsApplier` (правит `boot.wim`),
`WindowsOptionsPanel` (диалог; пароль не в QSettings; валидатор с якорями).

**Ключевые уроки.**
- **Правка `install.wim` не нужна** — Rufus открывает его только на чтение, подпись
  не затрагивается; название редакции сохраняется (`DISPLAYNAME`/`DESCRIPTION`).
- `reged` медленный на бинарных значениях — приемлемо (правим мелкие ключи).
- Без выбора редакции мульти-редакционный ISO не ужимается — следим по
  «projected size».

**Встроенная загрузка образов** (`src/core/download/`): Windows 11/10 (официальные
ISO Microsoft) + UEFI Shell 2.2/2.0 (`pbatard/UEFI-Shell`); Linux НЕ качается.
`WindowsIsoCatalog` (зашитый каталог, как Fido v1.71), `WindowsIsoService`
(async-цепочка locale→`vlscppe`→`ov-df`→getsku…→GetProductDownloadLinksBySku),
`HttpClient`/`QNetworkHttpClient`, `FileDownloader` (`.part` + rename). UI —
`DownloadDialog` (мастер Версия→Выпуск→Издание→Язык→Архитектура). Точка входа —
кнопка **«Загрузить»/«Download»** рядом с `SELECT` (в ISO-режиме), после загрузки
образ подставляется автоматически. Риски: Microsoft может менять API/банить IP,
каталог ID обновляется вручную.

## 8. Linux Live (single-volume, Syslinux/GRUB BIOS, persistence)

- **Single-volume (UEFI):** один FAT32-том (`isEsp=true`, `wholeContent=true`), весь
  контент (EFI/ + LiveOS/ + squashfs + casper/) на одном разделе; тип GPT — Basic
  Data. Иначе GRUB/isolinux не находят LiveOS. `IsoImage::detectLive()`,
  `IsoLayoutPlanner::plan(..., linuxIso)`.
- **BIOS-загрузка (Syslinux):** `LiveImageInfo{isLive, distroId, bootloader}`;
  `SyslinuxTool` (`syslinux --install --force --directory`, модули `.c32` из
  `share/syslinux`); `BootloaderInstaller` (staging в корень, `installBootSector`
  после демонтирования); токен `CDLABEL` патчится только при несовпадении меток;
  без `syslinux` в PATH — предупреждение, запись продолжается.
- **Persistence (Ubuntu/Debian/Mint):** `Persistence::createStore()` — файл
  `writable` (ext4, fallback ext2) в корне FAT32; имя `writable` задаёт
  `Persistence::storeFileName()` (casper 20.04+/Mint 20+ ищет именно его;
  `casper-rw` — только для раздела с такой меткой); предел FAT32 — 4 ГиБ минус
  64 МиБ; `Job::persistenceBytes` (+JSON, запрет вне ISO); `BootConfigPatcher::patch`
  дописывает `persistent` (идемпотентно, поддерживает и `---`, и `--`,
  и таб-разделитель); `IsoLayoutPlanner` резервирует место;
  `PersistencePanel` (1…4032 МиБ, только casper).
- **GRUB BIOS:** `grub-install --target=i386-pc` (на весь диск), модули из образа (`boot/grub2/i386-pc`), конфиг копируется в `$prefix/grub/grub.cfg` (prefix = `($root)/grub`). Проверено на железе (openSUSE Tumbleweed, MBR + BIOS).

## 9. Журнал починок

В хронологии. Все перечисленные правки закоммичены (если не сказано иное).

- **9.1 UDF-распаковка и PATH воркера (2026-10-07).** Windows11.iso — UDF-only, а
  libarchive в nixpkgs без UDF → fallback на 7z (только при непустом префиксе или
  UDF-сигнатуре `NSR02`/`NSR03`, чтобы пустые синтетические ISO не уходили в 7z).
  pkexec чистит окружение → `--worker-path` + `qputenv(PATH)`, headless-флаги раньше
  value-флагов. `default.nix` — `p7zip`.
- **9.2 Тип GPT-раздела (0x80300001).** Setup падал до выбора языка: весь контент
  был ESP-типом, а Windows перечисляет тома только для Basic Data. Фикс
  `PartitionTable::gptTypeGuidFor` — ESP только для настоящего ESP (`isEsp &&
  !wholeContent`); контент → Basic Data, ext4 → linux; MBR-FAT32 — `0x0B`. Проверено.
- **9.3 Boot Index.** Правки писались в образ 1, а `boot.wim` содержит 2 образа
  (WinPE + Setup), загрузочный = 2. Фикс `WimTool::bootIndex()`: читается перед
  правкой; 0→образ 1, ошибка фатальна.
- **9.4 Структурные дефекты unattend (oobeSystem).** Падение после 2-й перезагрузки
  (~77/94%). Локали вынесены в `Microsoft-Windows-International-Core`; удалены
  `StartPanelOff` и `HideLocalAccountScreen`. Проверено.
- **9.5 Windows 11 24H2: падение на 58% (specialize).** Дублирующий
  `RunSynchronousCommand` с LabConfig в `specialize` ронял установку. Убран; LabConfig
  делает офлайн-правка `SYSTEM`; возвращён `HideOnlineAccountScreens` в `OOBE`.
  Проверено. Диагностика: `C:\Windows\Panther\UnattendGC\setuperr.log`.
- **9.6 Ревалидация системного носителя в DD.** Блок ревалидации стоял **после** ветки
  `DdRaw` → root-процесс не проверял системный носитель. Поднят выше; жёсткий отказ
  только на `isForbidden()`, «спросить» пропускается (GUI подтвердил).
- **9.7 Крупные Windows (>4 ГиБ): NTFS + UEFI:NTFS.** FAT32 не держит файл >4 ГиБ.
  Схема: большой NTFS-раздел со всем контентом + FAT (1 МиБ) с загрузчиком UEFI:NTFS
  (`EFI/Rufus/ntfs_x64.efi`). GPT: контент — Basic Data, загрузчик — ESP; MBR: контент —
  `0x07`, ESP — `0xEF`. Вендоринг `src/resources/uefi/uefi-ntfs.img` (из Rufus, GPLv3).
  BIOS + крупный Windows → NTFS без UEFI:NTFS с предупреждением.
- **9.8 FAT32 + `install.wim` >4 ГиБ: сплит ДО распаковки.** 7z не мог извлечь
  `install.wim` прямо в FAT32. Режем WIM **во время** распаковки: файл исключается
  (`-x!`, `--exclude`, фильтр записей), извлекается в staging,
  `wimlib-imagex split … 4000`, готовые `install.swm` — в `sources/`. Планировщик:
  `windowsFat32OneVolume` при **явном** FAT32 — один FAT32-том на весь диск. Проверено
  (26H2, GPT + UEFI + FAT32).
- **9.9 Staging-каталог для сплита.** `/tmp` (tmpfs) не вмещал многогигабайтный образ.
  `selectStagingParent()` выбирает по `QStorageInfo::bytesAvailable`: каталог ISO →
  `/var/tmp` → `$TMPDIR` → `$HOME` (FAT32 отбрасываются); нужно `installImageSize` +
  512 МиБ, иначе понятная ошибка вместо `errno=28`. Заодно: `sync -f` ждёт до 30 мин;
  размонтирование неленивое с откатом на lazy.
- **9.10 Полировка UI.** Настройки (тема/язык/журнал) — кнопкой «Настройки»/«Settings»
  (`gear.svg`). Дубль проверки битых блоков убран (осталась кнопка-щит над списком).
  «Показать системные диски» — переключатель (`hard-drive.svg`); «Show all disks» →
  «Refresh list» (`refresh.svg`).
- **9.11 Иконки не отображались.** Не хватало qtsvg-плагина (`libqsvg.so`) — см. §5.
- **9.12 Linux Live BIOS: chain MBR.** BIOS-цель копировала **гибридный MBR образа**
  (код isolinux ищет `isolinux.bin` по boot-info-table) → «isolinux.bin missing or
  corrupt». Фикс: в LBA0 пишется цепной MBR из поставки syslinux
  (`SyslinuxTool::mbrBootstrap()` — `mbr.bin`/`gptmbr.bin`, 440 байт); гибридный —
  только fallback. Проверено.
- **9.13 Linux Live BIOS: «No configuration file found».** SYSLINUX ищет
  `syslinux.cfg`, а Mint кладёт `isolinux.cfg`. Фикс: `SyslinuxTool::ensureConfig()`
  копирует `isolinux.cfg` → `syslinux.cfg` при отсутствии последнего (при смонтированном
  разделе, после `BootConfigPatcher`). Проверено (Mint, MBR + BIOS).
- **9.14 Отказ от AppImage в пользу `.deb` (2026-10-14).** Удалены
  `scripts/build-appimage*.sh`, `packaging/appimage/`, `docs/appimage*.md`, опция
  `LUFUS_INSTALL_APPRUN` и AppImage-ветка в `RootAuthority`; почищены
  `.gitignore`/`.dockerignore`; документация переведена на `.deb`. `Dockerfile.appimage`
  оставлен на случай возврата.
- **9.15 Режим «Non bootable» (2026-10-16).** `WriteMode::Format`,
  `IsoLayoutPlanner::planFormat` (один раздел на весь диск, без ESP, `target` жёстко
  UEFI), `IsoWriter::runFormat` (unmount → wipe → таблицы → ФС). ext4 отклоняется;
  FAT32 64 КБ поддержан; планировщик предупреждает при <65525 кластерах. Проверено.
- **9.16 Контрольные суммы и verify после ISO-записи (2026-10-16).** `ImageChecksum`
  (MD5/SHA-1/SHA-256 за один проход блоками 4 МиБ, отмена) + `ChecksumDialog`
  (QFutureWatcher, поле «Эталон»). `WriteVerifier` перечитывает записанное: в ISO —
  raw-регионы (таблицы, backup GPT, UEFI:NTFS) + сигнатуры ФС; в DD — побайтово.
  `Result.log` → журнал GUI. Прогресс 97–99%. Ограничение: verify в ISO не побайтовый;
  `ChecksumDialog` считает сумму **файла образа**, не носителя.
- **9.17 Проверка ext4-записи (2026-10-16).** Два бага: `MountGuard::mount` передавал
  `umask=0077` (опция FAT/NTFS/exFAT) → ext4-раздел не монтировался для распаковки
  (для ext4 только `-o rw`); `WriteVerifier` сравнивал магию ext4 в обратном порядке
  (`0xEF 0x53` вместо LE `0x53 0xEF`) → verify всегда падал (тест зеркалил ту же
  ошибку — исправлен). Проверено: Fedora Everything, GPT + UEFI, ext4, 4 КБ.
- **9.18 Linux Live BIOS: GRUB-only (openSUSE, 2026-10-17).** Три причины: (1)
  `BootloaderInstaller::bootloaderDirectory()` знал только `isolinux`/`syslinux`, а
  `stage()` для grub выходил с `applied=false` → `grub-install` не вызывался; (2)
  `GrubTool::installBios` получал раздел (`/dev/sdd1`) вместо всего диска → `core.img`
  некуда положить; (3) после `grub-install` verify падал «partition table differs at
  offset 92» — grub переписывает MBR-bootcode, а регион верификации хранил старый
  сектор. Фикс: `grubDirectory()` (`boot/grub2`/`boot/grub`), `diskPath` в `Input`,
  `--directory=<образ>/boot/grub2/i386-pc`, копия конфига в `$prefix/grub/grub.cfg`
  (prefix = `($root)/grub`), исключение сектора 0 из verify для GRUB BIOS. Шаги UI
  обобщены («BIOS bootloader/BIOS boot sector»). Проверено (openSUSE, MBR + BIOS).
- **9.19 Persistence Mint: имя файла и таб-разделитель (2026-10-17).** Тест Mint 22.3
  (GPT + UEFI + FAT32) не сохранял сеанс. Разбор `casper/initrd.lz` (zstd) дал две
  причины: (1) casper 20.04+/Mint 20+ по умолчанию ищет файл **`writable`**, а
  `casper-rw` — только для **раздела** с такой меткой; Lufus создавал `casper-rw` →
  `find_cow_device` не находил; (2) `BootConfigPatcher::isKernelLine()` требовал пробел
  после `linux`, а UEFI-конфиг Mint (`boot/grub/grub.cfg`) использует **таб** →
  токен `persistent` не дописывался. Фикс: `Persistence::storeFileName()` = `writable`
  (файл и метка ext4), `isKernelLine()` принимает любой пробельный разделитель,
  `addPersistentOption()` обрабатывает `---` (Ubuntu) и `--` (Mint). Тест
  `bootConfigAddsPersistentToTabbedLine`. Проверено (Mint 22.3, сеанс сохраняется).
- **9.20 Жёсткая безопасность и полировка по итогам внешней ревизии (2026-10-19).**
  Пакет правок по замечаниям внешнего критика (согласовано):
  **(A)** ревалидация в `runPrivilegedWorker` ужесточена: канонический путь, отказ
  вне `/dev/`, `stat`+`S_ISBLK`, обязательное совпадение с enumeration `lsblk`,
  затем `SystemDiskFilter`; жёсткая блочность (`S_ISBLK`) в `IsoWriter::writeAt` и
  `FilesystemFormatter::run`, `O_NOFOLLOW` в `RawWriter::openDevice`/`writeAt`
  (в тестах RawWriter пишет в обычные файлы — S_ISBLK только в воркер-ветке);
  **(B)** отмена дочерних утилит: `FilesystemFormatter` (mkfs, поллинг
  `waitForFinished(200)`) и `IsoExtractor` (bsdtar/7z/wimlib — `waitCancellable`)
  получили `CancelFn`; отмена в ISO/Format не уходит в fallback; отмена после
  завершения — отдельное событие `cancelled` (раньше «Write failed: Write
  cancelled»), `RootAuthority::emitFinishedOnce` прокидывает флаг, `MainWindow` пишет
  Warning; `closeEvent` во время записи спрашивает подтверждение и ждёт остановки
  воркера (до 180 с) вместо SIGKILL из деструктора; прогресс ISO: `Progress::percent`
  (0..100), полоса по процентам, «X of Y» и ETA — только в байтовом (DD) режиме;
  текст persistence честный: только casper (Ubuntu/Mint), Debian Live (live-boot) не
  поддерживается — UI/README/docs синхронизированы; **(C)** загрузка Windows ISO:
  проверка `Content-Length`, обработка переполнения диска в `FileDownloader`, SHA-256
  скачанного образа после загрузки для сверки с сайтом Microsoft; удалён мёртвый
  `WriteWorker`; polkit: `allow_active` = `auth_admin` вместо `auth_admin_keep`
  (пароль на каждый запуск); добавлен `SECURITY.md` (модель угроз). Переводы:
  lupdate +25 строк. Сборка и 17/17 — зелёные; на железе не проверялось.

- **9.21 Вторая волна: CI и T-пункты (2026-10-19).** Порядок согласован владельцем.
  **CI:** `.gitlab-ci.yml` — `flake-check` (`nix flake check --no-build`, без
  `--all-systems` — syslinux без aarch64) и `build-and-test` (devShell + cmake/ninja
  + `ctest` + `nix build`, `QT_QPA_PLATFORM=offscreen`); бейдж pipeline в README.
  **T5:** `FileDownloader::finalUrl()` (редиректы), `DownloadDialog` показывает
  «Source: URL». **T2:** `Job::deviceRdev` (не сериализуется) + сверка `fstat().st_rdev`
  при каждом открытии (`RawWriter::openDevice`, `IsoWriter::writeAt`, `WriteVerifier`,
  `expectedRdev`=0 по умолчанию для тестов); отказ «Device identity mismatch».
  **T3:** `WriteJob::validateTransforms()` из `fromJson` (т.е. и в root-воркере):
  модификации только при `isWindows`, файлы только из корней
  `autounattend.xml|sources/|efi/|boot/`, PatchRegistry — только `sources/boot.wim` +
  hive `SYSTEM` + префикс HKLM + `\Setup\LabConfig`; 4 новых теста (`tst_core` 25).
  **T6:** `IsoWriter::Stage.kind` (реальная фаза) вместо percent-бакетов в `main.cpp`;
  `writeStageKey()`; мапа «mounting» в `RootAuthority`; шаги «Mounting partition» и
  «Extracting image contents». **T1:** `IsoWriter::cleanupCancelledWrite()` — unmountAll
  + обнуление первых/последних 1 МиБ + строки в журнал; из `abort()` ISO/Format при
  `deviceTouched` и в `main.cpp` после отменённого DD. Переводы: +20 строк.
  Сборка 17/17. **На железе не проверялось**; T4 (PATH-харден) не делалось —
  ограничение в SECURITY.md.

- **9.22 Третья волна: Save log, метка/иконка тома, безопасное стирание (2026-10-19).**
  **Save log:** `LogDialog::saveText()` + пункт «Save log...» (`m_actSaveLog`),
  `MainWindow::saveLog()` (имя `lufus-log-yyyyMMdd-HHmmss.txt`). **Метка/иконка:**
  новый `src/core/AutorunFiles` — `infContents()` (`[autorun]`, `label=`,
  `icon=autorun.ico`, CRLF) и `write()`/`writeFiles()`; ассет
  `src/resources/autorun/autorun.ico` в `lufus.qrc`; флаг `WriteJob::extendedLabel`
  (только ISO/Non bootable, валидация в `fromJson`); чекбокс в `ImageOptionsPanel`
  (гаснет в DD/Erase); запись после распаковки в `run` и после mkfs в `runFormat`;
  сбой — предупреждение, запись продолжается. **Безопасное стирание:**
  `WriteMode::Erase` (ключ `"erase"`), `WriteStage::Erasing` (`"erasing"`), новый
  `src/core/SecureErase` (unmountAll → open `O_NOFOLLOW`+rdev → BLKGETSIZE64/lseek →
  блоки 4 МиБ нулями или `/dev/urandom` → fsync; отмена между блоками, прогресс по
  байтам, откат не делается); ветка воркера в `main.cpp` (`needsImage` исключает
  Format и Erase); UI: пункт «Безопасное стирание»/`BootMode::Erase`, строка
  `m_eraseRow` с чекбоксом «случайные данные вместо нулей», обязательное
  подтверждение `QMessageBox::warning`; SELECT/Download/Checksum в Erase выключены.
  Тесты: `tst_core` +2 режима, `tst_rawwriter` +4 (`SecureErase`); всего 17/17,
  `tst_core` 31, `tst_rawwriter` 23. Переводы: +34 строки. README (ru/en) — три 🟡.
  **На железе не проверялось.** **Дополнение:** генератор иконки —
  `scripts/gen-autorun-ico.py` (пути от корня репо, повторный прогон — тот же `.ico`);
  неймспейс переименован `lufsus` → `lufus` глобально (907 вхождений в 127 файлах);
  контексты в `.ts` переименованы до `lupdate` → переводы не потеряны. Исправлен
  устаревший путь в manpage: `~/.config/lufus/lufus.conf`.

- **9.23 Четвёртая волна: быстрое/полное форматирование и advanced format (2026-10-19).**
  **Полное форматирование:** `WriteJob::fullFormat` (сериализуется только при true;
  в `fromJson` только `WriteMode::Iso`/`Format`, иначе «Full format is only supported
  in ISO and Non bootable modes»); helper `wipeRange` (open
  `O_WRONLY|O_CLOEXEC|O_NOFOLLOW`, `S_ISBLK`+rdev, блоки нулями, прогресс, `fsync`);
  в `run` и `runFormat` перед `FilesystemFormatter::run` — этап `WriteStage::Erasing`,
  отмена между блоками, прогресс 26–33% (Format) и `base+1..base+3` (ISO). UI: строка
  `m_formatRow` с «Full format (wipe the partition with zeros)» в ISO/Non bootable;
  `currentJob()` выставляет `job.fullFormat` только в этих режимах. Быстрое = только
  `mkfs`. **Advanced format (512e/4Kn):** `DeviceInfo::logicalSectorSize/physicalSectorSize`
  (0 — неизвестно), `SysfsProbe` + `queue/{logical,physical}_block_size` в
  `DeviceEnumerator::readSysfs`; `lsblk --output` дополнен `LOG-SEC,PHY-SEC`;
  `detailText()` показывает `«<phy>e/<log>n»`, если не 512; `WriteJob::sectorSize`
  (default 512, только 512/4096 в `fromJson`), из устройства в `MainWindow::currentJob()`;
  `FilesystemFormatter::Request.sectorSize` задействован (FAT32 `-s`), кластер FAT32
  не ниже сектора; для 4096 `IsoWriter` предупреждает (разметка в 512-байтовых LBA).
  Тесты: `tst_core` +4. Переводы: +9 строк. README (ru/en) — две 🟡. Сборка 17/17.
  **На железе не проверялось.**

- **9.24 Полное форматирование на железе + три починки (2026-10-19).** Проверка на
  USB 2.0 (61.5 GB) выявила:
  **(1) Неверная подпись этапа.** Показывалось «Erasing device: Full format: wiping…»
  — полное форматирование использовало `WriteStage::Erasing` («Erasing device»).
  Добавлен `WriteStage::Wiping` (ключ `wiping`, имя «Wiping partition») в `Progress.h`,
  `Progress.cpp`, парсинг в `RootAuthority.cpp`, оба блока `IsoWriter.cpp`.
  **(2) Кракозябры в журнале** («ÐÐ¸Ð»): `humanSize()` в `IsoLayout.cpp` держал
  кириллицу как `const char*` + `QLatin1String` → двойное кодирование. Заменено на
  `QString`/`QStringLiteral`.
  **(3) Скорость/ETA для затирания.** `IsoWriter::Stage` получил `bytesDone/bytesTotal`;
  `wipeRange` отдаёт байты; воркер шлёт их в `Progress`; `ProgressPanel` считает
  скорость по приросту байтов и показывает ETA и «X of Y» и в процентных этапах.
  **(4) Мгновенная отмена затирания (проверено на железе).** Было ~2.5 мин: `fsync`/
  `umount` сбрасывали весь грязный кэш, без `O_DIRECT` очередной `pwrite` блокировался
  на throttling; GUI залипал. Фикс `wipeRange`: блок 1 МиБ + проверка отмены перед
  каждым, `fsync` только при успехе, `O_DIRECT` с буфером на `posix_memalign` и
  откатом на буферный режим. Отмена стала мгновенной (`Отмена записи...` → `Запись
  отменена` за секунду), повторный запуск без «device busy».
  Полное форматирование на железе проверено (fsck.vfat чистый); тесты 16/16 (syslinux
  пропущен — бинарь зависает в окружении). Журнал прогонов — `docs/testing.md`.

- **9.25 Безопасное стирание на железе + быстрая отмена (2026-10-19).** Проверка
  режима Erase на USB 2.0 (61.5 GB) выявила **медленную отмену (~2 мин)** и
  **ETA, который «рос»** вместо уменьшения.
  **(1) Отмена в `SecureErase`.** Стирание открывало носитель **без `O_DIRECT`** и
  писало блоками 4 МиБ (`SecureErase.h`), поэтому очередной `write` блокировался
  на writeback-throttling, а проверка отмены ждала завершения блока — тот же баг,
  что чинили в `wipeRange` (§9.24). Фикс: `stat`+`S_ISBLK` → открытие с `O_DIRECT`
  (откат на буферный режим), блок **1 МиБ** с выровненным буфером (`posix_memalign`
  4096), `fsync` только при успехе и только в буферном режиме. После правки отмена
  мгновенная (обе проверки: нули и случайные данные — `Отмена записи...` → `Запись
  отменена` за 0 с).
  **(2) ETA в `ProgressPanel`.** Скорость не сглаживалась, а пауза попадала в
  следующий интервал замера → редкий кадр давал мусорную скорость, и ETA рос.
  Фикс: сглаживание скорости (EWMA), пауза (`deltaBytes == 0`) не засчитывается в
  интервал, при нулевой скорости ETA сохраняется (не раздувается). Тесты 16/16.
  **На железе проверено: 2.1 (нули) и 2.2 (случайные данные) с отменой.**

- **9.26 Байтовый прогресс распаковки ISO + живой журнал (2026-10-19).** ISO-ветка
  слала только проценты-вехи; байтовый ход был лишь на затирании при полном
  форматировании. Журнал (`result.log`) уходил в GUI **одним пакетом после
  завершения** — во время записи почти не двигался.
  **Реализовано:**
  - `IsoExtractor::extract()`/`extractWithTransforms()` — новый `ProgressFn(done,total)`;
    libarchive отдаёт байты по ходу (троттлинг 1 МиБ).
  - `IsoWriter::run()` оборачивает прогресс в `Stage` с `bytesDone/bytesTotal`
    (total = размер раздела) → `ProgressPanel` считает скорость/ETA и «X of Y»,
    полоса остаётся по процентам.
  - `IsoWriter::run()`/`runFormat()` — `LogFn logLine`: каждая строка (mount,
    распаковка, чистка при отмене) транслируется в GUI сразу; в `main.cpp`
    повторная отправка `result.log` после записи убрана (иначе дубли).
  - План записан в `docs/plans/rufus-parity-backlog.md` §10.
  Сборка чистая, 16/16. На железе — в рамках прогонов ISO.

- **9.27 O_DIRECT-хвост и онлайн-журнал (2026-10-20).** Ревизия Grok, две правки:
  **(1) O_DIRECT-хвост.** `wipeRange` (IsoWriter) и `SecureErase::run` писали
  последний блок через O_DIRECT без проверки кратности хвоста логическому
  сектору → на носителе с некратным размером хвостовой `write` падал бы EINVAL.
  Фикс: `ioctl(BLKSSZGET)` (fallback 512), при некратности `offset`/`bytes`
  носитель **переоткрывается буферно** на весь прогон (без второго fd в горячем
  пути, с повторной проверкой `S_ISBLK` и `rdev`); в тестах (обычные файлы)
  поведение прежнее. Убран двойной тернарный `blockBytes`.
  **(2) Онлайн-журнал.** Причина «переоткрывать окно, чтобы увидеть строки» —
  `LogDialog` («Показать журнал целиком...») показывал снапшот при открытии и не
  обновлялся, пока открыт (сигналы шли в `LogDock` мимо него). Фикс:
  `LogDock::lineAppended(plainLine)` (HTML-строка дублируется в plain-виде с
  NBSP как в `plainText()`) → `LogDock::lineAppended` подписывается в
  `showFullLog()` до `setText`, `LogDialog::appendLine` дописывает строку с
  автопрокруткой «только если внизу». Плюс `RootAuthority::readOutput` переведён
  на постоянный `m_outputBuffer` + `processOutputLine()`: JSON, разорванный
  границей `readyRead`, больше не даёт «Invalid JSON» и не теряет хвост; хвост
  без `\n` обрабатывается в `finished`. Прогресс ISO подтверждён по коду:
  вехи 0…100% (`step`) + байтовый ход на затирании/распаковке/verify.
  Сборка чистая, 17/17. Новых строк для перевода нет. **На железе проверено**
  (2026-10-20): Full format + отмена, secure erase (нули и случайные) + отмена —
  все отмены мгновенные, без «device busy» (регрессия §9.24/§9.25 пройдена).

- **9.28 Байтовый прогресс для 7z/bsdtar и сплита WIM (2026-10-20).** Первый
  железный прогон плана после §9.27: онлайн-журнал ✅, но **прогресс ISO-записи
  замирал** — Windows-образ идёт через UDF → `7z`, а `7z`/`bsdtar`/`wimlib-imagex`
  не отдают байтов (в §9.26 байты добавили только для libarchive). Быстрая
  проверка Non bootable без полного форматирования — mkfs ~12 с, полоса
  26%→100% прыжком, это норма. Фикс в `IsoExtractor.cpp`:
  - `waitCancellable` получил опциональные `progress`, `watchDir`, `totalBytes`:
    раз в секунду суммирует размер файлов в `watchDir` (`directoryBytes`,
    троттлинг из-за дорогого обхода тысяч файлов на FAT32) и вызывает
    `ProgressFn`;
  - `run7z`/`runBsdtar` (основная распаковка) — опрос каталога назначения,
    total=0 (у IsoWriter свой extractTotal из размера раздела);
  - `performWimSplit`: извлечение install.wim — опрос staging-каталога
    (total=requiredBytes), сплит — опрос `sources/` с растущими `install*.swm`
    (total=размер исходного wim).
  Прогресс упирается в те же вехи `base+8..base+19` в `IsoWriter::extractProgress`,
  новые UI-строки не нужны, lupdate не требуется. Сборка чистая, 17/17.
  **На железе подтверждено** (2026-10-20, полный прогон Windows 11 26H2 на
  FAT32+GPT): полоса идёт при распаковке через 7z и сплите (~5 мин), отмена
  ISO мгновенная, verify, Save log — всё ✅.
  **Якорь прогресса (§9.28а, там же):** `extractTotal` был `partition.sizeBytes`
  → подпись «X of Y» и ETA вели себя неверно (ETA в ~7 раз завышен, вехи
  `base+8..base+19` почти неподвижны, 8.7/61). Заменён на размер файла образа
  (`QFileInfo(job.imagePath).size()`): ISO9660/UDF хранят файлы без сжатия,
  распакованное содержимое ≤ образа (в прогоне 8.70 GB ≤ 8.75 GB). **На железе
  проверено** (2026-10-20, полный прогон): «X of Y» и ETA по образу, вехи идут.

- **9.29 «Random data Option is only supported in erase mode» в FAT32/ISO
  (2026-10-20).** При переключении на Non bootable/ISO с выбранной ФС появлялся
  отказ `Job::fromJson`. Причина: `MainWindow::currentJob()` **всегда** читал
  `job.eraseRandom` из чекбокса «Random data instead of zeros», а чекбокс живёт в
  строке Erase и не сбрасывается при смене режима → его состояние просачивалось в
  ISO/Format, и `fromJson` отвергал задание (проверка «только в Erase»). Фикс,
  как у `fullFormat`: `job.eraseRandom = mode == Erase && isChecked()`. Сборка
  чистая, 17/17; новых строк перевода нет.
  **README (ru/en):** по итогам железных прогонов два 🟡 → ✅ — «Save log» и
  «Очистка при отмене записи» (отмена ISO даёт `Cancelled write cleaned up`).
  **Переводы:** `lupdate` нашёл 1 новую строку (`Extracting image contents...`,
  §9.28) → добавлен русский перевод; `lrelease` — 667/667 finished, 0 unfinished.
  `lufus_en.ts/.qm` не трогали (английский — исходный язык, файл рудимент).

- **9.30 NTFS с кластером >4096 падал (2026-10-20).** Железный прогон матрицы
  «ФС × кластеры» (Non bootable): `mkfs.ntfs -s 8192` → `The sector size is
  invalid. The minimum size is 256 bytes and the maximum is 4096 bytes`. Причина:
  в `FilesystemFormatter::buildCommand` кластер у NTFS передавался в **`-s`**
  (sector-size), а для кластера у `mkfs.ntfs` есть отдельный **`-c`**
  (cluster-size); 512/4096 «прокатывали» (ntfs-3g молча правил на 4096), а
  >4096 — отказ. Фикс: NTFS → `-c <кластер>`. Проверено: `mkfs.ntfs -c`
  принимает 512/4096/8192/32768/65536. Тест `tst_isomode` дополнен (NTFS `-c`,
  без `-s`, границы). Сборка чистая, 17/17.
  Матрица FAT32 (авто/512/4096/8192/16384/32768/65536) на железе ✅; popup-том
  форматирования FAT32/64 КБ монтируется системой во время прогона — авто-unmount
  при следующем запуске работает (`Device is busy` → `Unmounted`).

- **9.31 exFAT 64 КБ и UI↔валидатор (2026-10-20).** Железный прогон продолжил
  матрицу: exFAT-пункт «64 KB» из UI падал на старте — `Cluster size 65536 is
  outside the 4096-32768 range for exFAT`. Причина: два независимых источника
  правды разошлись — список вариантов в `Types.cpp` (`exfatClusters()`)
  предлагал до 256 КБ, а `FilesystemFormatter::maxClusterSize(Exfat)` = 32768.
  Фактическая проверка `mkfs.exfat -c`: 32768/65536/131072/262144 — все OK,
  значит валидатор был занижен; `mkfs.ext4 -b`: 65536 OK, 131072+ FAIL, значит
  UI-ext4 был завышен (лишние 128/256 КБ). Фикс: `maxClusterSize(Exfat)` →
  262144; из `ext4Clusters()` убраны 128/256 КБ. Добавлен тест
  `uiClusterOptionsWithinValidatorRange` — каждый вариант кластера из UI обязан
  проходить `FilesystemFormatter::validate` (ловит рассинхрон списка и границ).
  Сборка чистая, 17/17. На железе exFAT 4096…262144 ✅ (2026-10-20).
  **README (ru/en):** матрица ФС закрыта на железе (FAT32/NTFS/exFAT), «Быстрое и
  полное форматирование» 🟡 → ✅ (§9.24); в §4.2 убран 🟡 матрицы кластеров.
  ext4 в Non bootable недоступен по дизайну (как в Rufus) — матрица ext4 только
  в ISO, ранее проверен 4 КБ (§9.17).

- **9.32 Иконки кнопок и advanced format на null_blk (2026-10-20).** Два наблюдения
  из железного прогона.
  **(1) Иконки кнопок сливались с фоном.** Все `src/resources/icons/*.svg` были
  захардкожены цветом `#4a4a4a` (расчёт на светлую тему); в тёмной теме — почти
  невидимы, а у `hard-drive.svg` в состоянии `QToolButton:checked` (фон `#4a4a4a`)
  иконка пропадала совсем. Фикс: 7 кнопочных иконок (`hard-drive`, `refresh`,
  `gear`, `download`, `checksum`, `arrow-up/down`) перекрашены в фиолетовый
  `#a78bfa` — различимы и на тёмном, и на белом. `info`/`shield-check` (синие) и
  крупная `usb-drive` не тронуты.
  **(2) Advanced format 4Kn.** Реального 4Kn нет; `null_blk` в этом ядре не имеет
  параметров `logical_block_size`/`physical_block_size` — только `bs=` (задаёт и
  логический, и физический). `sudo modprobe -r null_blk && sudo modprobe null_blk
  nr_devices=1 bs=4096` → `/dev/nullb0` становится `4096/4096`. Чтобы увидеть его
  в Lufus, нужен переключатель «Показать системные диски» (`null_blk` не
  removable и без `TRAN` → фильтр `DeviceEnumerator` его иначе скрывает). Detail
  показал `4096e/4096n`, предупреждение — по коду. Записи не гонялись (данные в
  никуда). README (ru/en): advanced format 🟡 → ✅ с оговоркой «отображение через
  null_blk»; §4.2 обновлён.

- **9.33 Расширенный persistence (live-boot/Debian) и отказ от FreeDOS (2026-10-20).**
  **(A) Persistence обобщён, casper-путь не изменён.** Новый `enum class
  PersistenceKind { None, Casper, LiveBoot }` в `Persistence.h`; `kindFor(distroId)`
  (ubuntu/mint → Casper, debian → LiveBoot, иначе None), `kernelToken(kind)`
  (Casper — `persistent`, LiveBoot — `persistence`), `partitionLabel()` = `persistence`,
  `liveBootConfigName()` = `persistence.conf`, `prepareLiveBoot(mountPoint, log,
  cancelled)` пишет `/ union` в `persistence.conf`. `BootConfigPatcher::patch(...)`
  получил параметр `const QString &persistenceToken = QString()` вместо `bool
  addPersistent`; `hasOptionToken`/`addPersistentOption` обобщены на токен.
  Детект Debian Live в `IsoImage` (`live/vmlinuz`, `live/initrd`,
  `live/filesystem.squashfs` → distroId `debian`). Планировщик: для LiveBoot
  резервируется **отдельный** хвостовой ext4-раздел `persistence`
  (`IsoLayoutPlanner::plan(..., PersistenceKind)`), основной single-volume том
  ужимается; в BIOS-ветке байты persistence в основной том не добавляются
  (не двойной резерв). `IsoWriter`: casper-ветка без изменений (файл `writable`),
  для live-boot — mkfs ext4 с меткой `persistence`, монтирование и запись
  `persistence.conf`. UI: `MainWindow::updatePersistenceSupport()` включает панель
  для любого non-None kind, хранит `m_persistenceKind`; предел FAT32 (4 ГиБ) к
  live-boot не применяется (там ext4). Тесты: `tst_persistence` +5
  (`persistenceKindForDistro`, `kernelTokenPerKind`, `bootConfigAddsLiveBootToken`,
  `bootConfigDoesNotTreatPersistenceAsPersistent`, `prepareLiveBootWritesConfig`),
  `tst_isomode` +1 (`planLiveBootAddsPersistencePartition`). Сборка чистая, 17/17.
  README (ru/en): casper → ✅ отдельной строкой, live-boot — 🟡 (на железе не
  проверялось).
  **(B) FreeDOS/MS-DOS снят с планов.** Требует вендоринга бинарных файлов
  FreeDOS; официальный BootCD недоступен из окружения (нет сети для
  скачивания/извлечения), готового пакета в nixpkgs нет. Решение владельца
  (2026-10-20) — не поддерживать вообще. Бэклог §4a помечен «снято с планов»,
  README (ru/en) обновлены. `docs/plans/rufus-parity-backlog.md` §4a + раздел
  «Осознанно НЕ делаем».

- **9.34 Автообновление: проверка релизов на GitLab (2026-10-20).** Реализована
  проверка новых версий по публичному GitLab Releases API проекта
  (`dark_siders/lufus`, без токенов).
  **Модули:** `src/core/VersionCompare.{h,cpp}` — `normalizeVersion` (снимает
  ведущий `v`) и `compareVersions` (по числовым сегментам, недостающие = 0,
  суффиксы `-rc1`/`+build` отбрасываются); `src/core/UpdateChecker.{h,cpp}` —
  `UpdateChecker : QObject`, DI через `HttpClient` (как `WindowsIsoService`),
  `check()` → `finished(UpdateInfo)`/`failed(QString)`, URL
  `https://gitlab.com/api/v4/projects/dark_siders%2Flufus/releases?per_page=20`;
  выбирается **максимальная** версия по `tag_name` (имена/теги прошлых релизов
  расходились), ссылка — `_links.self` (fallback — страница релиза).
  **UI (`MainWindow`):** кнопка **Updates** (`m_checkUpdatesButton`, иконка
  `refresh.svg`) рядом с «Настройки» — ручная проверка; чекбокс **«Check for
  updates on startup»** в меню «Настройки» (`checkUpdatesOnStartup`, default on);
  фоновая проверка при запуске (`QTimer::singleShot(0, ...)`); одноразовый баннер
  (`m_updateBanner`: текст, **Open release** → `QDesktopServices::openUrl`,
  **Dismiss**). Результат — строки в журнал (`Success` при новой версии, `Info`
  при актуальной, `Warning` при сетевом сбое: «Could not check for updates...»).
  **Тесты:** `tests/tst_versioncompare.cpp` (normalize/сравнение/сегменты/суффиксы)
  и `tests/tst_updatechecker.cpp` (фейковый `HttpClient`: новая/текущая версия,
  выбор максимума, сетевой/HTTP/malformed/пустой ответ, URL запроса); всего
  **18/18** (было 16). `lupdate`: +14 строк, переведены, `lufus_ru.qm` = 692/692.
  README (ru/en) — автообновление 🟡; `docs/usage` (ru/en) — раздел «Проверка
  обновлений»; бэклог §1 помечен выполненным. **На железе не проверялось.**

- **9.35 Windows To Go: план и документация (2026-10-21).** Отдельная
  подсистема «переносная Windows»: WIM на NTFS-раздел + собственный BCD.
  **Решения владельца:** BCD — `hivexsh` + вендоренный бинарный шаблон
  `BCD-NEW` из BCD-SYS (GPL-3.0, обязательна атрибуция; Perl `hivexregedit` и
  bash не используются); apply — `wimlib-imagex` на **несмонтированный**
  NTFS-раздел (в смонтированный каталог теряются ACL/junctions → бесконечный
  OOBE при установке); редакция Windows — выбор в UI (список из
  `WimTool::listImages`); ESP — фиксированно 300 МиБ; режим только GPT+UEFI;
  имя редакции в BCD — `WimImageInfo::displayName`; язык загрузчика — `en-US`;
  объект resume — как в эталоне; минимальный носитель — 32 ГиБ; запас места —
  `contentSize + 300 МиБ + 512 МиБ`.
  **План и разбор BCD:** `docs/plans/windows-to-go.md` (границы MVP, research,
  архитектура, контракт `WriteJob`, фазы Ф0–Ф7, карта файлов, риски, чек-лист
  ручного прогона). Связано с бэклогом `docs/plans/rufus-parity-backlog.md` §7.
  **Эмпирически проверено на `hivex-1.3.24`:** шаблон `BCD-NEW` (8192 Б,
  sha256 `887169c3…`, сигнатура `regf`) почти пуст — корень `NewStoreRoot`,
  `Description/KeyName = BCD00000001`, `Objects` **пуст**; объекты BCD создаёт
  reg-merge `hivexregedit --merge --prefix BCD00000001`, значит в lufus их
  создаёт наш скрипт; флаги `hivexsh [-dfwu]`, команды `add/cd/setval/del/
  commit`, форматы значений `string:`/`dword:0x…`/`hex:<тип>:<байты>`
  (тип 7 = REG_MULTI_SZ); разобран состав объектов и значений эталонного BCD
  (см. §3.6 плана).
  **Реализация не начата** — по решению владельца ведётся только документация.

- **9.36 Windows To Go: фаза Ф0 — ресурсы BCD (2026-10-22).** Подготовлены
  ресурсы для сборки собственного BCD (план `docs/plans/windows-to-go.md`, Ф0).
  **Файлы:** `src/resources/windows/bcd/BCD-NEW` (8192 Б, sha256 `887169c3…`,
  из BCD-SYS `Templates/BCD-NEW`, без изменений), `src/resources/windows/bcd/
  winload.hivex` (шаблон скрипта `hivexsh` — порт `Linux/winload.sh` +
  `Templates/winload.reg`), `src/resources/windows/bcd/README` (атрибуция,
  GPL-3.0, что изменено при портировании); регистрация в
  `src/resources/lufus.qrc` (`/windows/bcd/…`).
  **Плейсхолдеры шаблона:** `%LOADER_GUID%`, `%RESUME_GUID%`, `%DEVICE%`
  (раздел Windows, полное значение `hex:3:…`), `%DEVICE_ESP%`, `%LOCALE%`,
  `%PRODUCT%`, `%DISPLAY_ORDER%` (80 байт REG_MULTI_SZ).
  **Проверено:** подстановка плейсхолдеров + `hivexsh -w -f` (hivex 1.3.24) →
  разбор `hivexml`: все три объекта (WBM, Windows Boot Loader, Windows Resume
  Application) **побайтно совпадают** с эталонным BCD BCD-SYS; корневой
  `Description` — `KeyName = BCD00000000`, `System = 1`; ресурсы извлекаются
  из бинаря байт-в-байт (sha256 совпадает). Сборка чистая, `ctest` 19/19.
  **Особенности `hivexsh`:** `setval N` читает ровно 2×N следующих строк (пустые
  строки и комментарии между именем и значением ломают значение); `cd ..` —
  вверх, `cd \путь` — от корня; `add` падает на существующем ключе (скрипт
  только на свежую копию `BCD-NEW`); `string:` — только 7-битный ASCII; `hex:`
  игнорирует не-hex символы (запятые допустимы).
  **Уточнения к плану:** `22000002` загрузчика — `string:\Windows` (в плане
  было без обратного слэша); `%DISPLAY_ORDER%` — 80 байт (UTF-16LE «{guid}» +
  `00` конец строки + `00 00` конец списка); корневой `Description` создаёт
  наш скрипт (в BCD-SYS это делает `winload.sh`, а не reg-файл).
  **Висящие ссылки (решение владельца 2026-10-22):** `14000006` (WBM →
  firmware-объект `{7ea2e1ac…}`, загрузчик → `{6efb52bf…}`, resume →
  `{1afa9c49…}`) и `24000010` (→ Windows Memory Diagnostic `{b2721d73…}`)
  ссылаются на объекты, которые в MVP не создаются; значения оставлены как в
  эталоне, загрузку проверить на железе.
  **На железе не проверялось.**

- **9.37 Windows To Go: фаза Ф1 — модель и контракт (2026-10-22).** Модельная
  часть режима (план `docs/plans/windows-to-go.md`, Ф1); ядро, воркер и UI не
  начаты. **`WriteMode::WindowsToGo`** добавлен **в конец** enum `WriteMode`
  (`Types.h`) — `QSettings["writeMode"]` хранит int, порядок прежних значений
  не смещается; `writeModeName()` → «Windows To Go».
  **`WriteJob`:** поля `wimIndex` (int, 1-based, 0 — редакция не выбрана) и
  `stagedWimPath` (QString, пусто — воркер извлечёт WIM сам). Ключ режима в
  JSON — канонический `"writeMode"` (по контракту плана); рядом пишется прежний
  `"mode"` с тем же значением, разбор предпочитает `"writeMode"` (задания без
  него читаются по `"mode"`). `wimIndex`/`stagedWimPath` сериализуются только
  когда заданы (как `persistenceBytes`).
  **Проверки `fromJson` для WTG:** `scheme == Gpt`, `target == Uefi`,
  `wimIndex >= 1`, `stagedWimPath` — абсолютный и без компонента «..»
  (`hasParentDirComponent`); пустой `imagePath` отсекается общей проверкой, а
  трансформы, persistence, extended label, full format и random data —
  прежними проверками (fail-closed).
  **Тесты:** `tst_core` +4 функции (`wtgJobRoundTrip`, `wtgModeKeyIsCanonical`,
  `wtgJobRejectsUnsupportedLayout`, `wtgJobRejectsBadEditionAndPath`) —
  39 passed; всего `ctest` 19/19. **Переводы:** +5 строк в `lufus_ru.ts`
  (ошибки проверок), `lrelease` — 705/705 finished. **На железе не
  проверялось** (модельная фаза).

- **9.38 Windows To Go: три причины пустого синего экрана (2026-11-03).** Отчёт
  владельца после прогона на железе: загрузка WTG обрывается пустым синим
  экраном без кода и без «:(» — `winload.efi` падает раньше, чем поднимается UI
  ошибок. Разбор дал три независимые причины плюс отсутствующие ключи реестра.
  **(1) osdevice в патче BCD.** `winload.efi` ищет `\Windows\System32\config\SYSTEM`
  по элементу **`21000001` (osdevice)**, а он в `BCD-RUFUS` указывал на раздел
  чужой машины: патч `winload-patch-rufus.hivex` правил только `11000001`.
  В отчёте номера были перепутаны: `22000002` — это **systemroot**, обычная
  строка `\Windows` (у resume — `\hiberfil.sys`), а не device. Теперь
  `21000001` получает тот же `%DEVICE%`, что и `11000001`; заодно переписаны
  все остальные device-элементы шаблона (WBM, resume-объект, Windows Memory
  Diagnostic `{b2721d73…}`) — ни один не ссылается на чужой носитель.
  **(2) `commit` в скриптах `hivexsh`.** В `winload-patch-rufus.hivex` и
  `winload-patch.hivex` не было `commit`/`unload`. По man-странице `hivexsh`
  даже с ключом `-w` на диск ничего не пишется без `commit`, а его отсутствие
  не считается ошибкой: скрипт завершается с кодом 0, BCD остаётся шаблонным.
  Именно поэтому пункт (1) не проявлялся как ошибка — правки просто не доезжали
  до hive. **(3) Локаль загрузчика.** `bcdboot`-путь жёстко ставил `/l ru-RU`,
  шаблонный — `en-US`. Новый `WindowsToGoWriter::bootLocaleFor` берёт язык из
  WIM (`WimTool`: поля `defaultLanguage`/`languages`, разбор
  `<LANGUAGES>`/`<LANGUAGE>`/`<DEFAULT_LANGUAGE>`, первый язык как fallback) и
  сверяет с каталогами `Windows\Boot\EFI\<locale>` применённого образа;
  кандидат обязан быть языковым тегом Windows (`^[A-Za-z]{2,3}(-[A-Za-z0-9]{2,8})+$`)
  — имя локали glibc (`ru_RU.UTF-8`) отвергается, `hivexsh string:` пишет
  только 7-bit ASCII; итоговый fallback — `en-US`. Локаль пишется в журнал
  строкой «Boot loader locale: %1». **(4) Ключи реестра WTG.** После
  `wimlib-imagex apply` и монтирования NTFS правится
  `Windows/System32/config/SYSTEM` через `RegistryHive::applyDwords`:
  `\ControlSet001\Services\partmgr\Parameters\SanPolicy = 4` и
  `\ControlSet001\Control\PortableOperatingSystem = 1` (по одному значению за
  вызов). Без них Windows на внешнем носителе падает с
  `INACCESSIBLE_BOOT_DEVICE` (0x7B) до OOBE. Шаг fail-closed: нет `reged` или
  нет hive — запись прерывается понятной ошибкой. **Тесты:** `tst_wimtool` —
  разбор `<LANGUAGES>` и `parsesLanguagesWithoutDefault` (+1); `tst_wtg` —
  `bcdRufusPatchWritesOsdevice` (сборка BCD из `BCD-RUFUS`, проверка
  osdevice/systemroot/locale через `hivexsh` и отсутствия чужих GUID в файле —
  это же ловит регресс «забыли commit») и `bootLocaleSelection` (+2); всего
  `ctest` 20/20. **Переводы:** `lupdate` из каталога
  `src/resources/translations` (`lupdate ../../ -ts lufus_ru.ts`) добавил
  39 незавершённых строк WTG-модулей, все переведены, `lrelease` — без
  незавершённых. **Документация:** `docs/plans/windows-to-go.md` (решения по
  локали и `21000001`, раздел «Ф8. Правки по отчёту о пустом синем экране»),
  `src/resources/windows/bcd/README` (раздел «Рабочий путь: `BCD-RUFUS` +
  `winload-patch-rufus.hivex`», требование `commit`, правило osdevice).
  **На железе не проверялось.**

- **9.39 Windows To Go: ложное «нет SYSTEM hive» — автомонтирование и ntfs3
  (2026-11-03).** Второй прогон на железе (Windows 10, 4.72 ГБ, USB 2.0) прошёл
  apply, но упал на проверке hive: `The applied image has no SYSTEM hive at
  .../Windows/System32/config/SYSTEM`. По логу `devmon` примонтировал
  `/dev/sda2` **через секунду после `mkfs.ntfs`**
  (`udisksctl mount -b /dev/sda2 -o noexec,nosuid,nodev,noatime`), и том висел
  смонтированным все 88 минут, пока `wimlib-imagex` писал в этот же раздел
  сырым способом. Драйвер в ядре только `ntfs3` (`/proc/filesystems`; `ntfs-3g`
  есть в PATH воркера, но `mount` без `-t` его не берёт): он копил в памяти
  пустую метадату, пометил том dirty (`ntfs3(sda2): Mark volume as dirty due to
  NTFS errors`), а наш следующий `mount` переиспользовал тот же суперблок
  (ядро кэширует sb по устройству) и показал пустой корень. Данные были целы:
  `ntfsls -f -p /Windows/System32/config /dev/sda2` показывает `SYSTEM`
  (9.7 МБ) и `SOFTWARE` (71 МБ). **Правки в `WindowsToGoWriter`:** (1) перед
  `WimTool::apply` и ещё раз перед собственным `mount` — `MountGuard::unmountAll`
  (чужое монтирование снимается, при неудаче понятная ошибка); (2) если `SYSTEM`
  всё равно не виден — один повторный unmount+mount (самолечение) и только
  потом отказ, а в журнал выводится листинг корня применённого раздела;
  (3) `clusterSizeFor` теперь возвращает минимум 4 КиБ (`kFormatClusterBytes`),
  больше — только для 4Kn: раньше для сектора ≤ 1024 отдавался 1024 и
  `mkfs.ntfs -c 1024`, что вдобавок растянуло apply до 88 минут. Тест
  `tst_wtg::formatClusterForWtg` обновлён. `ctest` 20/20, переводы — +4 строки
  (872 сообщения, 0 незавершённых), `lrelease` чистый. Документация:
  `docs/plans/windows-to-go.md` §Ф9. **На железе после правки не проверялось.**

- **9.40 Windows To Go: пустой синий экран — висячие ссылки на объекты BCD
  (2026-11-03).** Главная причина незагрузки — **несовпадение GUID ссылок с
  GUID объектов** в шаблоне. `WindowsToGoWriter::run` в fallback-ветке ставил
  `bcdOptions.loaderGuid/resumeGuid = QUuid::createUuid()`, а в `BCD-RUFUS`
  объекты созданы `bcdboot` и имеют фиксированные GUID: WBM
  `{9dea862c-…}`, загрузчик `{f6839bc7-d455-11f1-a52b-e884a56b72d0}`, resume
  `{f6839bc6-d455-11f1-a52b-e884a56b72d0}`. `winload-patch-rufus.hivex`
  подставляет `%LOADER_GUID%`/`%RESUME_GUID%` **только в ссылки** (WBM
  `23000003`/`23000006`/`24000001`, загрузчик `23000003`), объекты не создаёт.
  Со случайными GUID WBM ссылался на несуществующий загрузчик, `bootmgr.efi`
  не находил его и падал **до** `winload.efi` — пустой синий экран без кода и
  без «:(». **Правки:** (1) `BcdBuilder::kTemplateLoaderGuid` /
  `kTemplateResumeGuid` (сверены с `BCD-RUFUS`), fallback использует их вместо
  `QUuid`; (2) fail-closed: после `hivexsh` `BcdBuilder::build` проверяет
  `hiveContainsObject()` для обоих GUID и при отсутствии объекта удаляет
  результат с ошибкой «The boot configuration references a missing BCD object»;
  (3) тесты: `bcdRufusPatchWritesOsdevice` собирает BCD с константами и
  дополнительно сверяет ссылки WBM/загрузчика и существование объектов, новый
  `bcdBuildRejectsDanglingGuid` подтверждает отказ при случайных GUID.
  **Важно:** `wine` не входит в зависимости пакета, поэтому
  `BcdBcdboot::isWineAvailable()` на обычной установке ложно и основной путь —
  именно fallback с `BCD-RUFUS`. Переводы: +3 строки в контексте
  `lufus::BcdBuilder`, `lrelease` — 876/876 без незавершённых. Сборка чистая,
  `ctest` 20/20 (26 тестов в `tst_wtg`). Документация:
  `docs/plans/windows-to-go.md` §Ф10, `src/resources/windows/bcd/README`.
  **Проверено на реальной флешке** (BCD с ESP после прогона 14:54): WBM
  `23000003` = `{c15ef05d-…}`, `23000006` = `{443c8791-…}` — оба GUID
  отсутствуют в `\Objects` (объекты `{f6839bc7-…}` и `{f6839bc6-…}` на месте),
  device-элементы `11000001`/`21000001` и ключи реестра `SanPolicy=4` /
  `PortableOperatingSystem=1` корректны. BCD на носителе пропатчен вручную
  (ссылки + `24000001`), бэкап — `EFI/Microsoft/Boot/BCD.bak`; загрузка
  проверяется владельцем. **На железе (загрузка) ещё не проверялось.**

- **9.41 Windows To Go: devmon/ntfs3 монтирует раздел во время apply — ro-резерв
  и force (2026-11-03).** Прогон 16:04–17:10 (Windows 10, 4.72 ГБ, USB 2.0,
  кластер 4 КиБ) прошёл разметку, форматирование (`mkfs.ntfs -Q -f -c 4096`,
  `mkfs.vfat -F 32 -s 8`) и apply (65 мин), но упал на монтировании:
  `ntfs3(sda2): volume is dirty and "force" flag is not set!` →
  `mount: … wrong fs type, bad option, bad superblock on /dev/sda2`. Причина:
  `devmon` (udisks2) монтирует `/dev/sda2` через секунду после `mkfs.ntfs` и
  держит том **rw** всё время сырой записи `wimlib-imagex`; ntfs3 копит
  метадату в памяти и помечает том dirty. Прежний `unmountAll` перед apply
  оставлял окно в секунды, и devmon успевал смонтировать раздел заново.
  **Правки:** (1) `MountGuard::Access {ReadWrite, ReadOnly}` + параметр `force`
  у `MountGuard::mount` (ro → `-o ro`, force добавляется только для NTFS);
  (2) `WindowsToGoWriter::run` создаёт каталоги монтирования **до** apply и
  сразу после `unmountAll` бронирует оба раздела **ro** (цикл до 6 попыток:
  `unmountAll` + 300 мс): udisks не монтирует уже смонтированное устройство, а
  ro ничего не пишет — том остаётся чистым; после apply резерв снимается и
  разделы монтируются rw; (3) rw-монтирование NTFS идёт с `force` (и в
  самолечении «SYSTEM hive is not visible»), чтобы dirty-том всё же открылся.
  Новые строки перевода («Reserving the Windows and EFI partitions...»,
  «Cannot reserve the partitions…») — `lrelease` 878/878 без незавершённых.
  Сборка чистая, `ctest` 20/20. Документация:
  `docs/plans/windows-to-go.md` §Ф11. **На железе не проверялось.**

- **9.42 Windows To Go: проверка не только объектов, но и значений ссылок BCD
  (2026-11-05).** Ревизия §9.40 показала дыру в верификации: пост-проверка
  `BcdBuilder::build` убеждалась только в **наличии** объектов загрузчика и
  resume. Шаблон `BCD-RUFUS` эти объекты уже содержит, поэтому патч, который
  забыл переписать ссылки (или не выполнил `commit`), проходил проверку молча —
  `winload.efi` затем ссылался на чужой/несуществующий объект и давал пустой
  синий экран. Напомним: сами «плохие» GUID `{c15ef05d…}`/`{443c8791…}` из
  отчёта — следствие **до-§9.40** кода, который передавал случайные `QUuid`;
  подстановка и `commit` в `hivexsh` работали корректно (проверено вручную).
  **Правки в `BcdBuilder`:**
  (1) константа `kTemplateBootManagerGuid` (WBM `{9dea862c-…}`) рядом с
  `kTemplateLoaderGuid`/`kTemplateResumeGuid`;
  (2) `hiveElementValue()` — чтение значения элемента
  `\Objects\{guid}\Elements\<id>` через `hivexsh lsval`, разбор `REG_SZ` и
  `hex(N)` с приведением байтов к GUID/строке;
  (3) `verifyBootReferences()` — сверяет, что WBM `23000003`/`23000006`
  указывают на шаблонные загрузчик/resume, загрузчик `23000003` — на resume, а
  `24000001` (boot order, `REG_MULTI_SZ`) **побайтно** равен ожидаемым 80 байтам
  («{guid}» UTF-16LE + `00` + `00 00`); вызов в `build()` после проверки
  существования объектов, fail-closed с удалением результата; успех пишется
  строкой «BCD references verified (loader, resume, boot order)».
  `WindowsToGoWriter` дополнительно журналирует «Boot configuration references:
  loader %1, resume %2».
  **Тесты (`tests/tst_wtg.cpp`):** `bcdBuildFixesCorruptedReferences` (порча
  ссылок в шаблоне → сборка чинит и проверка проходит),
  `bcdBuildRejectsStaleReferences` (несовпадение `24000001` → отказ),
  `bcdBuildRejectsMissingCommit` (скрипт без `commit` → отказ); `tst_wtg`
  29/29. Тесты копируют ресурс с `QFile::setPermissions(…, WriteOwner)`, иначе
  `hivexsh -w` не может писать в read-only файл из qrc.
  **Переводы:** `lupdate` добавил 12 строк (`lufus::BcdBuilder`,
  `lufus::WindowsToGoWriter`), все переведены, `lrelease` — 889/889 без
  незавершённых. **Документация:** `docs/plans/windows-to-go.md` §Ф12,
  `src/resources/windows/bcd/README` (таблица readback-проверок).
  **На железе не проверялось.**

- **9.43 Windows To Go: пустой синий экран — device-элемент BCD 92 байта вместо
  88 (2026-11-05).** Причина найдена и доказана дифференциально в QEMU на
  реальной флешке (Windows 10, GPT + UEFI). Симптом: пустой однотонный экран
  `#2067B2` без кода и без «:(», гость уходит в S5 через ~60–70 с, чтений с
  NTFS почти нет (41 КБ за весь прогон).
  **Причина:** `BcdBuilder::deviceElement()` писал **92 байта** по раскладке
  BCD-SYS (`Linux/update_device.sh`), а `bcdboot`/Rufus пишут **88**: первые
  88 байт совпадают, дальше 4 лишних нуля. Windows-парсер BCD отвергает
  элемент неэталонной длины, `bootmgr.efi` падает **до** `winload.efi` и до
  отрисовки текста ошибки — отсюда ровно один цвет на экране.
  **Бисекция** (одна и та же флешка, менялся только BCD):

  | вариант | чтения NTFS | вердикт |
  |---|---|---|
  | device-элемент 88 байт | 2102 МиБ (49 935 чтений) | грузится, спиннер Windows |
  | `FirmwareModified = 1` | 24 КБ | синий экран |
  | `250000f3/f4/f5` → REG_DWORD | 24 КБ | синий экран |

  То есть остальные расхождения с эталоном (отсутствующий
  `\Description\FirmwareModified`, тип `250000f3/f4/f5`) на загрузку не влияют.
  Версия «дело в кластере 4 КиБ» опровергнута: та же флешка с теми же FAT32
  4 КиБ / NTFS 4 КиБ грузится после правки длины BCD.
  **Правки:** `kDeviceElementSize = 88` в `BcdBuilder.h`; `deviceElement()`
  пишет 88 байт с честным комментарием; `verifyBootReferences()` дополнительно
  сверяет device-элементы WBM `11000001`, загрузчика `11000001` и `21000001` —
  **строго 88 байт** (константа, а не сравнение с `deviceElement()`, иначе
  регресс в обе стороны прошёл бы молча) и побайтное содержимое; три новые
  строки перевода, fail-closed с удалением результата.
  **Тесты (`tests/tst_wtg.cpp`):** `deviceElementLayout()` ожидает 88 и 16
  хвостовых нулей; новый golden-тест `deviceElementMatchesRufusReference()`
  читает `11000001` из `BCD-RUFUS`, подставляет GUID и сравнивает побайтно;
  в `bcdRufusPatchWritesOsdevice()` добавлены проверки длины всех трёх
  device-элементов.
  **Мёртвые ресурсы удалены:** `src/resources/windows/bcd/BCD-BCD`,
  `BCD-BCD-FALLBACK` и `winload-patch.hivex` — ссылок в коде не было, а
  device-элементы внутри 92-байтовые (готовая ловушка); записи убраны из
  `lufus.qrc`. Рабочий путь один: `BCD-RUFUS` + `winload-patch-rufus.hivex`.
  **Документация:** `docs/plans/windows-to-go.md` §Ф13,
  `src/resources/windows/bcd/README` (раздел «88 байт», «Что удалено»).
  Флешка владельца оставлена с рабочим 88-байтовым BCD для проверки на
  реальном железе.

- **9.44 Windows To Go: падение OOBE 0x8007001F — Windows RE и dirty-флаг
  (2026-11-05).** После §9.43 носитель грузится: `bootmgr.efi`/`winload.efi`
  отрабатывают, specialize проходит (в `setupapi.dev.log` все Device Install —
  `[Exit status: SUCCESS]`), но в проходе **oobeSystem** `setup.exe` умирает за
  4–7 с с `exit 0x1f` → `0x8007001F`, и Windows показывает «Компьютер неожиданно
  перезагрузился или возникла непредвиденная ошибка. Невозможно продолжить
  установку Windows». В `UnattendGC/setupact.log` от `Setup.exe` нет ни строки —
  падение раньше, чем он что-либо пишет.
  **Проверка образа:** все hive'ы (`SYSTEM/SOFTWARE/COMPONENTS/DRIVERS/DEFAULT/
  SAM/SECURITY`) читаются `hivexsh`; `Winre.wim` (478 МБ) на месте,
  `ReAgent.xml` — `InstallState=0`, `ScheduledOperation=4`; каталоги
  `WER/ReportArchive|ReportQueue|Temp` пусты; `oobe/Setup.exe` (294 256 Б),
  `Sysprep/sysprep.exe` (1 376 768 Б), `ntoskrnl.exe` присутствуют. Живой
  `SYSTEM`: `SanPolicy=4` ✅, `PortableOperatingSystem=0` (код пишет 1 —
  Windows перезаписал), `SysprepStatus` — только `GeneralizationState=4`.
  **Причина (по гайду Microsoft «Deploy Windows To Go»):**
  `WinRE-RecoveryAgent` в проходе oobeSystem пытается развернуть `Winre.wim`
  на съёмный носитель без раздела восстановления и роняет setup до OOBE.
  `bcdedit /set {default} recoveryenabled no` (так делает Rufus) у нас уже
  закрыт шаблоном `BCD-RUFUS` (у загрузчика `16000009 = hex(3):00`), но
  компонент читает именно `unattend.xml`, а его не было.
  **Правки в `WindowsToGoWriter`:**
  (1) `sysprepUnattendXml()` — `pass="oobeSystem"`, компонент
  `Microsoft-Windows-WinRE-RecoveryAgent` для x86 и amd64,
  `UninstallWindowsRE=true`; файл пишется в
  `Windows\System32\Sysprep\unattend.xml` (шаг 89, «Disabling the Windows
  Recovery Environment...»); устаревший `Windows\Panther\unattend.xml`
  удаляется — setup читает `%SystemRoot%\Panther` первым и старый файл
  перебил бы наш;
  (2) `clearDirtyFlag()` — `ntfsfix -d` между apply и монтированием (до
  `step(87)`): devmon/udisks может смонтировать раздел во время сырой записи,
  ntfs3 помечает том dirty, и Windows запускает autochk — лишний шанс упасть
  до OOBE; ошибка фатальна, отмена проверяется между срезами ожидания,
  `ntfsfix` входит в `ntfs3g` (есть в PATH воркера);
  (3) после монтирования проверяются 4 критичных файла (`ntoskrnl.exe`,
  `oobe/Setup.exe`, `Sysprep/sysprep.exe`, `config/SYSTEM`) — fail-closed,
  чтобы неполная распаковка не доезжала до владельца;
  (4) `resolvePathInsensitive()` — `QDir::mkpath` на NTFS создаёт второй
  каталог при несовпадении регистра (`sysprep` vs `Sysprep`), поэтому все
  обращения к каталогам образа идут по реальному регистру.
  **Тесты:** `tst_wtg::sysprepUnattendDisablesWinRe` — XML разбирается
  `QXmlStreamReader` (pass, обе архитектуры, `UninstallWindowsRE=true`,
  ASCII-only); `ctest` 20/20. **Переводы:** +12 строк, `lufus_ru.ts` 903/903.
  **Методика прошлого прогона была загрязнена:** OOBE шёл в QEMU (`boot.py`
  подключает физический `/dev/sda`), `devmon` держал разделы смонтированными
  rw (`FAT-fs: Volume was not properly unmounted`, `ntfs3: Mark volume as
  dirty`), том dirty `0x0201`, `ntfsresize --info` падал на MFT-записи 106462;
  но владелец видел тот же экран и на реальном ноутбуке — артефакт методики
  не объясняет падение целиком.
  **Открытый вопрос:** кто сбрасывает `PortableOperatingSystem` в 0 (Rufus это
  значение не пишет вовсе). **На железе после правки не проверялось.**

- **9.45 Windows To Go: OOBESETTINGS после создания пользователя — обход OOBE
  в ответном файле (2026-11-05).** После §9.44 носитель грузится, драйверы и
  OOBE проходят, пользователь создаётся, но первый вход падает с
  `OOBESETTINGS`: в ISO-режиме этот шаг закрывает `autounattend.xml`
  (`Microsoft-Windows-Shell-Setup` / `LocalAccounts` / `OOBE`), а WTG-ответный
  файл содержал только `WinRE-RecoveryAgent`, и учётная запись создавалась
  вручную через OOBE — на съёмном носителе Windows 10 не доводит этот проход
  до конца.
  **Решение владельца:** не хардкодить имя учётки, а показывать в WTG тот же
  диалог, что и в ISO, с обходом создания учётной записи, **включённым по
  умолчанию**; WinRE-фикс (`UninstallWindowsRE=true`) сохраняется.
  **Состав ответного файла** (`WindowsToGoWriter::sysprepUnattendXml(const
  UnattendOptions&)`, путь прежний —
  `Windows\System32\Sysprep\unattend.xml`; устаревший
  `Windows\Panther\unattend.xml` по-прежнему удаляется): WinRE-компонент для
  `x86` и `amd64`; при `bypassOnlineAccount` — `Microsoft-Windows-Shell-Setup`
  (`amd64`) с `UserAccounts/LocalAccounts/LocalAccount`
  (`wcm:action="add"`, `Group=Administrators`, пароль в открытом виде
  `Password/Value` + `PlainText=true`) и `OOBE`
  (`HideOnlineAccountScreens`, `HideWirelessSetupInOOBE`, при
  `disableTelemetry` — `ProtectYourPC=3`). XML собирается
  `QXmlStreamWriter` (имя и пароль экранируются), декларация — вручную.
  `WindowsUnattend::generate()` намеренно не переиспользуется: он добавляет
  проходы `windowsPE` и `specialize` с `RunSynchronousCommand`; `windowsPE` в
  применённом образе не выполняется, а `specialize` с командами ронял
  установку на 24H2 (§9.5).
  **Контракт задания:** новое поле `WriteJob::unattendOptions`
  (`UnattendOptions`) сериализуется только в `WriteMode::WindowsToGo`
  (ключ `"unattend"`: `bypassOnlineAccount`, `localUsername`, `localPassword`,
  `disableTelemetry`). В других режимах ключ — ошибка `fromJson`; при
  включённом обходе root-воркер дополнительно вызывает
  `WindowsUnattend::validate()` (fail-closed). Пароль в QSettings не пишется,
  но едет в JSON задания по stdin.
  **UI:** `WindowsOptionsPanel(options, parent, /*windowsToGo=*/true)` —
  заголовок «Windows To Go: first start», скрыты группы «Remove requirements»
  (LabConfig) и «SkuSiPolicy» (относятся к Windows Setup, а не к применённому
  образу). `MainWindow::prepareWindowsCustomization()` ставит
  `bypassOnlineAccount = true`, принудительно выключает
  `bypassHardwareChecks`/`applySkuSiPolicy`, не переносит пароль из ISO-диалога
  и запоминает только имя пользователя; флаги ISO-режима не меняются. Логи:
  «Windows To Go: the local account «%1» will be created at first start» /
  «Windows To Go: OOBE account creation is not bypassed»; шаг 89 переименован
  в «Preparing the Windows first-run answer file...», после записи —
  «OOBE account creation bypassed: …».
  **Тесты:** `tst_core` — `wtgUnattendRoundTrip`,
  `wtgUnattendOnlyInWindowsToGo`, `wtgUnattendRejectsBadUsername`;
  `tst_wtg::sysprepUnattendBypassesOobeAccount` — полный разбор XML
  (`QXmlStreamReader`), экранирование пароля `p&ss<1`, отсутствие
  `LocalAccounts` при выключенном обходе, 7-bit ASCII. Сборка чистая,
  `ctest` 20/20 (единственное падение `deviceselector` — среда: на этом ПК
  `/dev/sdb` и `/dev/sdc` — реальные внутренние SATA-диски, демо-флешки
  получают `Caution`; к правке отношения не имеет).
  **Переводы:** `lupdate` +8 строк, `lufus_ru.ts` 910/910, `lrelease` без
  незавершённых. Документация: `docs/plans/windows-to-go.md` §Ф15.
  **На железе не проверялось.**

- **9.46 Эталон BCD Windows 11 и предпроверка образа (2026-11-06).** С флешки,
  записанной Rufus 4.15 (Win11 26H2, build 26300, GPT + UEFI: ESP 260 МиБ +
  MSR 128 МиБ + NTFS 56,9 ГБ), снят эталонный BCD. **Вывод: отдельный шаблон
  под Windows 11 не нужен** — BCD от `bcdboot` структурно совпадает с
  `BCD-RUFUS`, различия только в GUID объектов/раздела/диска, байтах
  device-элементов и подписи `12000004` («Windows 10» → «Windows 11»); всё
  остальное (включая `16000009=00`, `250000f3/f4/f5` как REG_BINARY,
  `FirmwareModified=1`, device-элементы 88 байт) идентично. Rufus берёт
  обычные загрузчики из `Windows\Boot\EFI` (sha256 `4bb32c30…`), а не
  `EFI_EX` (MS2023) — наш код делает так же.
  **Фикстура и тест (не закоммичено):** `tests/data/wtg/BCD-win11.bin`
  (20 480 Б, sha256 `acd04ed5…`) + `tst_wtg::bcdTemplateMatchesWindows11Reference`
  — сравнение канонизированного `hivexml` шаблона и эталона: вычищаются
  `<mtime>`/`<byte_runs>`, GUID → `{GUID}`, device-элементы → `device:88`
  (длина сохраняется — 92 байта валили загрузку, §9.43), `12000004\Windows N`
  → `<edition>`. Отдельно фиксируется хеш эталона (защита от «починки»
  теста правкой фикстуры) и невырожденность результата: 5 device-элементов,
  `11000001`, путь `winload.efi`, размер > 4 КБ. Путь к данным —
  `LUFUS_TEST_DATA_DIR` из `tests/CMakeLists.txt`; для `nix build` файл
  добавлен через `git add -N`.
  **Предпроверка локального ISO** (`~/Downloads/ISO/Win11_25H2.iso`,
  7,0 ГБ, метка `CCCOMA_X64FRE_RU-RU_DV9` — та же, что у Rufus-флешки, но
  это **не** тот образ: 25H2 build 26200, а на флешке 26H2 build 26300):
  редакций 6 (Home, Home SL, Education, Pro, Pro Education, Pro for
  Workstations), язык только `ru-RU`, `install.wim` 6,2 ГБ, Pro —
  23 137 553 407 Б (≈21,5 ГиБ, влезает в 57,3 ГБ с запасом);
  `Windows\Boot\EFI\ru-RU` есть (локаль `bootLocaleFor` = `ru-RU` валидна),
  `EFI_EX` в образе присутствует (не используется), критичные файлы
  `Sysprep\sysprep.exe`, `oobe\Setup.exe`, `Recovery\Winre.wim` +
  `ReAgent.xml` на месте. Замечание: `DISPLAYNAME` у Home/Education —
  кириллица, поэтому имя редакции в BCD упадёт в фоллбэк «Windows»
  (косметика, строка в журнале); у Pro `DISPLAYNAME` = «Windows 11 Pro»,
  ASCII, подпись корректна.
  **Сборка/тесты:** `ctest` 20/20, `tst_wtg` 33/33, `nix build .#lufus` —
  успешно. Запись Win11 владелец делает сам через GUI; результат на железе
  ещё не проверен.

- **9.47 Windows To Go подтверждена на Windows 11, релиз 1.3.0 (2026-11-06).**
  Владелец проверил WTG на Windows 11 x64 на реальном железе: носитель
  (GPT + UEFI, ESP 300 МиБ FAT32 + NTFS) грузится и доходит до рабочего стола.
  Вместе с ранее подтверждённой Windows 10 (§9.44/§9.45) режим считается
  проверенным на обеих целевых версиях; незакрытыми остаются включённый
  Secure Boot, ARM-образы и корпоративные LTSC.
  **Документация:** README (ru/en) — Windows To Go переведён из «не реализовано»
  в ✅; `docs/usage*.md` — новый раздел «Windows To Go» (требования, порядок,
  что делает lufus, ограничения); `docs/testing.md` — запись прогона 2026-11-06;
  `docs/plans/windows-to-go.md` — статус, чек-лист закрыт, добавлен §Ф16.
  **Версия:** относительно `main` (`v1.2.0`) — **1.3.0**: новая подсистема
  (Windows To Go), а не патч. Обновлены `CMakeLists.txt`, `default.nix`,
  `debian/changelog` (`1.3.0-1`) и бейдж версии в README (ru/en).
  **Эталон BCD Windows 11** (§9.46): отдельный шаблон не нужен; фикстура
  `tests/data/wtg/BCD-win11.bin` (20 480 Б, sha256 `acd04ed5…`) и тест
  `tst_wtg::bcdTemplateMatchesWindows11Reference` закоммичены. Сборка чистая,
  `ctest` 20/20. **На железе проверено** (загрузка Windows 11).

- **9.48 Полный CLI-режим записи и упаковка `.rpm` (2026-11-09).**
  Запись без GUI: тот же бинарь `lufus` при наличии хотя бы одной опции записи
  (`--image`/`--iso`, `--device`, `--mode`, `--list-editions`) не создаёт
  `QApplication` и работает headless.
  **Модель.** `src/cli/CliOptions.{h,cpp}` — единый каталог опций
  (`makeOptions`), `isInvocation` по argv (нужно до создания `QApplication`),
  `fromParser` со строгими проверками режимов: `--full-format`/`--extended-label`
  только ISO+format, `--persistence` только ISO, `--erase-random` только Erase,
  `--wtg-*`/`--wim-index` только WTG, `--win-*` только ISO, `--win-password`
  требует `--win-user`, `--wtg-no-bypass` несовместим с `--wtg-user/password`,
  ext4 запрещена в format. Режимы: `iso`, `dd`, `format`, `erase`, `wtg`.
  **Исполнение.** `src/cli/CliRunner.{h,cpp}`: опрос `DeviceEnumerator` +
  `SystemDiskFilter` (системные диски — всегда код 5, внутренние — только с
  `--allow-internal`), подготовка `WriteJob` (Windows-детект, `WindowsCustomizer`,
  WTG-редакции через staging `install.wim` + `WimTool`, проверка лимитов),
  `--dry-run`, `--json` (события `log/warning/progress/plan/editions/done/error/
  cancelled` в stdout, прогресс — в stderr), `--quiet`, подтверждение `--yes`
  (без TTY — отказ, код 5), SIGINT/SIGTERM через `QTimer` + atomic и код 130.
  **Привилегии.** `RootAuthority` получил `LaunchMode { Pkexec, Direct }`:
  под `euid == 0` воркер запускается напрямую, иначе через `pkexec`;
  добавлены `workerEvent()` и `processFinished(int, bool)`, чтобы CLI читал
  события воркера без GUI. Коды выхода: 0 успех, 1 аргументы, 2 образ/задание,
  3 лимиты, 4 запись, 5 защита, 130 отмена.
  **Точка входа.** `src/main.cpp`: `CliOptions::makeOptions()` в парсер,
  секция CLI и примеры в `buildHelpText`, `TranslationManager` создаётся до
  `makeOptions()` для headless-запуска (русские описания из `lufus_ru.ts`).
  **Переводы.** `lupdate` не извлекает строки из собственной обёртки
  `cliText("…")` — в `src/cli/` вызовы `QCoreApplication::translate()` написаны
  напрямую. `lufus_ru.ts`: было 909, стало 1026 сообщений (117 новых),
  0 незавершённых; `lufus_ru.qm` пересобран.
  **Тесты.** `tests/tst_cli.cpp` + цель `cli` (`add_test(NAME cli ...)`):
  12 тестов (режимы, значения, сочетания опций, `isInvocation`, каталог).
  Сборка чистая, `ctest` **21/21**.
  **RPM.** `packaging/rpm/lufus.spec` (Fedora: `%cmake`/`%ctest`/`%cmake_install`,
  `Requires` на утилиты записи, версия из `%{lufus_version}`),
  `packaging/docker/Dockerfile.rpm` (Fedora 42 + Qt6/linguist/libarchive/rpm-build)
  и `scripts/build-rpm.sh`: тарбол из `git ls-files -z --cached --others
  --exclude-standard` (`lufus-<version>/` внутри, попадают и незакоммиченные
  файлы), `rpmbuild -bb` с `--define '_topdir …'`, `lufus_version` и
  `dist .fc<NN>`, результат в `build-rpm/rpmbuild/RPMS/<arch>/`; флаги
  `--no-clean` и `--nocheck`. `.gitignore`: `build-rpm/`, `*.rpm`.
  **Документация:** `docs/usage*.md` — полный раздел CLI (режимы, опции,
  примеры, безопасность, коды выхода) и сборка `.rpm`; `docs/lufus.1.in` —
  опции записи, коды выхода и примеры; README (ru/en) — статусы CLI и `.rpm`
  (оба 🟡) и сборка пакетов.
  **Не проверено:** реальная запись через CLI на носитель (только справка,
  аргументы, отказы защиты и `--list-editions` без образа) и сборка `.rpm`
  (в окружении агента нет доступа к docker). `nix build .#lufus` — не гонялся,
  нужен для проверки упаковки после новых файлов.

- **9.49 CLI: молча потерянные опции из-за `\ ` и подтверждение устройства
  (2026-11-10).** Отчёт владельца: запись Windows 11 CLI-командой прошла, но
  Setup показал требования TPM/Secure Boot — обход не применился.
  **Причина не в коде модификаций, а в командной строке.** Во всех запусках из
  `~/.zsh_history` стояло `\ ` (обратный слэш + пробел) вместо `\` в конце
  строки: экранированный пробел склеивал следующий токен в позиционный
  аргумент, и `--scheme`/`--win-bypass` (а также `gpt`) переставали быть
  опциями — `QCommandLineParser` их молча выбрасывал. Распознались только
  `--target uefi`, `--fs fat32`, `--label WIN11`, `--win-user User`.
  **Доказательства:** на флешке `PTTYPE=dos` (MBR), хотя просили GPT;
  `sources/appraiserres.dll` 0 байт и `Autounattend.xml` в `boot.wim` образ 2
  есть (эти действия применились), `\Setup\LabConfig` отсутствует в обоих
  образах `boot.wim`; `--dry-run` со сломанной командой даёт `MBR`,
  модификаций 3, с правильными флагами — `GPT`, модификаций 4. Временный
  harness (`WindowsApplier::applyWimActions` на копии `boot.wim`) пишет
  `Registry key \Setup\LabConfig patched`, `hivexsh` видит все пять
  `Bypass*Check=1` — путь правки реестра рабочий.
  **Правки:**
  (1) `CliOptions::fromParser` отклоняет позиционные аргументы (код 1):
  перечисляет токены и подсказывает про `\ ` после переноса строки —
  сломанный ввод больше не проходит молча;
  (2) `CliRunner::prepare` (ISO-ветка): если образ Windows и опции Windows
  заданы, а `--win-bypass` нет — предупреждение «Hardware-check bypass is
  off…» (раньше общая строка «Windows options were not requested» молчала при
  одном `--win-user`);
  (3) тексты подтверждения устройства больше не говорят «internal» про любой
  рискованный носитель: «Device requires confirmation: %1 / Pass
  --allow-internal to confirm and write anyway», «Writing to a device that
  requires confirmation: %1»; описание `--allow-internal` уточнено (внутренний
  диск **или** занятые разделы, системный по-прежнему запрещён).
  **Тесты:** `tst_cli::rejectsPositionalArguments` (токены `" --scheme"`,
  `" --win-bypass"` попадают в текст ошибки; без активного задания
  позиционные аргументы ошибкой не считаются) — `ctest` 21/21.
  **Переводы:** `lupdate` +5 строк (4 новых + изменённое описание
  `--allow-internal`), `lufus_ru.ts` — 1028 сообщений, 0 незавершённых.
  **Документация:** `docs/usage*.md` — новый раздел «Продолжение строки в
  оболочке» / «Shell Line Continuation», уточнены таблица опций и раздел
  безопасности; `docs/lufus.1.in` — описание `--allow-internal`.
  **Не проверено на железе:** повторная запись правильной командой за
  владельцем (в окружении агента `sudo` требует пароль).

- **9.50 Переезд на altlinux.space: автообновление смотрит на Forgejo
  (2026-11-13).** Репозиторий переехал с GitLab на **Forgejo**
  (`https://altlinux.space/dark-siders/lufus`), namespace стал `dark-siders`
  (через дефис). `UpdateChecker` переведён на Releases API Forgejo:
  `https://altlinux.space/api/v1/repos/dark-siders/lufus/releases?limit=20`.
  **Правки:** (1) URL API и запасная ссылка на релиз
  (`…/releases/tag/<tag>`) — в `UpdateChecker.cpp`; (2) ссылка на страницу
  релиза берётся из поля `html_url` (у GitLab было `_links.self`); (3) релизы
  с `draft=true` или `prerelease=true` пропускаются — `VersionCompare`
  отбрасывает суффикс, и `v2.0.0-rc1` иначе выглядел бы стабильной 2.0.0.
  **Тесты (`tests/tst_updatechecker.cpp`):** фикстуры переведены на форму
  Gitea/Forgejo; добавлены `draftReleaseIsIgnored`, `prereleaseIsIgnored`,
  `releaseUrlFallsBackToReleasePage`; `requestsExpectedApiUrl` сверяет хост
  `altlinux.space`, путь `/api/v1/repos/dark-siders/lufus/releases` и
  `html_url` в `newerVersionIsReportedAvailable`. API проверено вручную:
  отдаёт `v1.3.0` с `html_url`.
  **Документация:** README (ru/en) — бейдж Forgejo вместо GitLab (shields.io
  не умеет бейджи Forgejo-инстансов, поэтому вместо последнего коммита и
  пайплайна статический бейдж со ссылкой на репозиторий; бейдж пайплайна
  убран — CI пока остаётся на GitLab), новые URL клонирования, `nix run
  git+https://altlinux.space/dark-siders/lufus`, ссылки на репозиторий и
  баг-трекер; `docs/usage*.md` — раздел проверки обновлений и явная оговорка
  про draft/prerelease; `docs/testing.md` — формулировки про площадку и
  закрыт пункт «фильтр pre-release».
  **Ссылка-переключатель языка (404).** Forgejo (как и Gitea) переписывает
  относительные пути только в markdown-синтаксисе, а `href` внутри сырого
  HTML оставляет как есть. `<a href="README_en.md">` на странице
  `/dark-siders/lufus` резолвился в `/dark-siders/README_en.md` → 404
  (проверено запросом: 404; правильный `/src/branch/main/README_en.md` — 200).
  В обоих README ссылки-переключатели языка переведены на абсолютные URL
  (`…/lufus/src/branch/main/README*.md`). В `docs/usage*.md` относительные
  ссылки оставлены: там URL оканчивается на `/docs/usage.md`, и браузер
  резолвит соседний файл правильно.
  **Сборка/тесты:** сборка `-j1` (первый прогон в параллель упал на ICE gcc в
  `BootConfigPatcher.cpp`, лечится `-- -j1`), `ctest` — **21/21**,
  `tst_updatechecker` — 13 passed (11 функций + init/cleanup).
  **Метаданные пакетов (отдельным шагом, по просьбе владельца):**
  `debian/control` — `Maintainer` (`dark-siders@noreply.altlinux.space`) и
  `Homepage`; `debian/copyright` — `Source`; `packaging/rpm/lufus.spec` —
  `URL`; `SECURITY.md` переписан: у Forgejo **нет confidential issues**,
  поэтому приватный отчёт — через страницу проекта/профиль, а публичный issue
  допустим только без технических деталей и логов. Исторические записи в
  `debian/changelog` и changelog RPM (со старыми адресами) не переписывались.
  **CI не трогали:** `.gitlab-ci.yml` остаётся, на Forgejo Actions выключены
  (`has_actions=false`).
  **На железе не проверялось** (проверка обновления выполняется на старте
  приложения и кнопкой «Обновления»).

- **9.51 Релиз 1.3.1: CLI и `.rpm` проверены на железе (2026-11-13).** Два
  последних пункта 🟡 из README закрыты прогоном владельца.
  **CLI:** запись без GUI проверена на носителе во всех режимах — ISO, DD,
  Non bootable, Erase, Windows To Go (с Windows-опциями, `--list-editions`,
  `--dry-run` и JSON-выводом). **`.rpm`:** `scripts/build-rpm.sh` собирает
  пакет в контейнере Fedora 42 (`packaging/docker/Dockerfile.rpm`) через
  rpmbuild; пакет устанавливается и запускается.
  **Версия:** относительно `main` (`v1.3.0`) — **1.3.1** (патч: закрыты
  остаточные 🟡 и правки CLI/Forgejo из §9.49–§9.50). Обновлены
  `CMakeLists.txt`, `default.nix`, `debian/changelog` (`1.3.1-1`), changelog
  и пример команды в `packaging/rpm/lufus.spec`, бейдж версии в README (ru/en).
  **Документация:** README (ru/en) — CLI и `.rpm` 🟡 → ✅;
  `docs/testing.md` — запись прогона 2026-11-13 и закрытый пункт в плане;
  этот файл — §4.1/§4.2. Сборка/тесты не перегонялись (изменений в коде нет —
  только версия и документация).

## 10. Известные риски и ограничения

1. **BIOS в ISO-режиме.** Linux Live Syslinux — цепной MBR + `syslinux.cfg`,
  проверено (Mint, MBR + BIOS). Гибридный MBR — только fallback. **GRUB BIOS
  (openSUSE)** реализован и проверен на железе (MBR + BIOS, ✅); для GRUB-only Fedora
  всё равно надёжнее DD — механизм общий, но гарантии для Fedora нет.
2. **Комбинации ФС и загрузчика.** NTFS/ext4 не читаются Windows для legacy —
   предупреждения, без жёстких запретов.
3. **Переносимость `.deb` = glibc базы сборки** (Ubuntu 22.04, glibc 2.35):
   Ubuntu 22.04+ / Debian 12+. Nix-сборка (~2.42) на старых дистрибутивах не
   стартует. AppImage снят с поддержки (2026-10-13).
4. **Windows-модификации зависят от `wimlib-imagex` и `reged`** — без них панель
   отключается с пояснением (`WindowsApplier::missingReason()`).
5. **Обход учётки Microsoft не гарантирован** — Microsoft меняет поведение OOBE.
6. **Загрузка образов** зависит от API Microsoft — возможны изменения/бан по IP;
   каталог ID обновляется вручную; проверки User-Agent.
7. **Windows To Go** проверен только с GPT + UEFI и выключенным Secure Boot;
   включённый Secure Boot, ARM-образы и корпоративные LTSC не проверялись.
   BCD собирается собственным кодом (`hivexsh`), поэтому любое расхождение с
   эталоном `bcdboot` ловится тестами и проверкой ссылок, а не «на глаз».

## 11. Правила работы с репозиторием

### Границы работы
- **Не выходить за пределы репозитория.** Читать, менять, запускать вне `~/lufus`
  — только по отдельному разрешению владельца. Временные каталоги — только в
  `/tmp/opencode`.
- Исключение без отдельной просьбы — правка самого `AGENTS.md` (этого файла).

### Установка софта
- **Никогда** не использовать `nix profile install/remove/list`, `nix-env -i/-e/-u`
  и прочее управление профилями.
- Софт — только через `nix develop`/`nix build`/`flake.nix`/`default.nix`.
  Не хватает пакета — добавить в `devShells.default.packages` (`flake.nix`).
- Только stable: `nixos-26.05`, без `unstable`/`nixpkgs-unstable`.

### Порядок работы
- Правки в файлы проекта — только по явному согласованию с владельцем.
- Коммит — только по отдельной просьбе; текст сообщения показывается до коммита.
- Комментарии и документация — на русском (англ. версии — парой `<file>_en.md`).
- Документация публичная: без личных путей, имён хостов и персональных деталей.
