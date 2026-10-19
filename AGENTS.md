# AGENTS.md — журнал проекта lufus

Нативный аналог Rufus для Linux: запись ISO/IMG на USB-накопители, схема разделов
MBR/GPT, целевая система BIOS/UEFI, ФС FAT32/NTFS/ext4/exFAT, проверка носителя
на битые блоки. Компоновка интерфейса Rufus 1:1, но иконка, логотип и название —
свои (проект не связан с Rufus/Aibo и не использует его товарные знаки).

> Рабочий журнал: решения, статус, ключевые уроки. Правки в
> `~/.config/opencode/AGENTS.md` (глобальный файл) — отдельно, по явному
> разрешению владельца.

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
| Linux Live | Mint/Ubuntu/Debian в ISO-режиме (single-volume + persistence); BIOS-загрузка Syslinux, для GRUB-only (openSUSE) GRUB BIOS реализован и проверен на железе |
| Лицензия | GPL-3.0-or-later |
| CI | GitLab CI (`.gitlab-ci.yml`): `nix flake check` + сборка в devShell + `ctest` + `nix build .#lufus`; добавлен 2026-10-19 (раньше решение было «не на текущем этапе», владелец пересмотрел) |

## 2. Каналы распространения

1. **`.deb`** (основной) — `scripts/build-deb.sh` + `debian/`, сборка в контейнере
   Ubuntu 22.04 (`packaging/docker/Dockerfile.deb`, glibc 2.35) через
   `dpkg-buildpackage` + `debhelper`; совместим с Ubuntu 22.04+ и Debian 12+.
   Внешние утилиты объявлены в `Depends`.
2. **NixOS/nixpkgs** — `default.nix` (нативная сборка) и `flake.nix`
   (`nixpkgs-nixos-26.05`, только stable, без unstable).
3. `.rpm` — вне текущего объёма.

> AppImage **снят с поддержки** (2026-10-13): владелец проверил `.deb` на железе.
> `packaging/docker/Dockerfile.appimage` оставлен на случай возврата, но скрипты,
> AppRun и документация AppImage удалены (см. §9.14).

## 3. Структура репозитория

```
CMakeLists.txt        — сборка (cmake/)
flake.nix default.nix — NixOS-пакет
debian/               — упаковка .deb (control, rules, changelog, copyright)
packaging/            — desktop/, metainfo/, polkit/, icons/ (лого PNG), docker/Dockerfile.deb
scripts/              — build-deb.sh, gen-autorun-ico.py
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
  windows/              — Windows: привилегии, WIM, unattend, реестр
  download/             — загрузка образов (каталог, сервис, HTTP, downloader)
src/ui/               — MainWindow, DeviceSelector, ImageOptionsPanel, WindowsOptionsPanel, PersistencePanel, DownloadDialog, ChecksumDialog, LogDock …
src/resources/        — QSS, иконки, переводы (ru/en), uefi-ntfs.img, autorun/autorun.ico
tests/                — модульные тесты (Qt Test)
docs/                 — документация (ru/en) и plans/
```

## 4. Актуальный статус

Единая таблица статуса — в README, раздел «Статус возможностей» (ru+en). Сводка:

### 4.1 Проверено на реальном железе
- Запись ISO (разметка + распаковка); DD-RAW с обратной верификацией.
- Non bootable (только разметка и формат); кластер FAT32 64 КБ (Nintendo Switch).
- MBR и GPT; целевые системы BIOS и UEFI; ФС FAT32 / NTFS / exFAT.
- ext4 — запись + verify (Fedora Everything, GPT + UEFI, кластер 4 КБ).
- Windows 10/11: unattend, обход проверок, локальная учётка; UEFI + Secure Boot.
- Windows >4 ГиБ: NTFS + UEFI:NTFS; FAT32 + split WIM (26H2, GPT + UEFI).
- Linux Live: UEFI single-volume; BIOS (Syslinux, Mint, MBR); BIOS GRUB-only (openSUSE, ✅ на железе).
- Persistence Linux Live (Ubuntu/Mint, файл `writable`): сохранение сеанса между загрузками.
- Контрольные суммы (MD5/SHA-1/SHA-256) и verify после ISO-записи.
- Проверка битых блоков (на исправном носителе).
- Защита системных дисков; встроенная загрузка Windows ISO и UEFI Shell.
- Темы (тёмная/светлая/системная); локализация ru/en.
- Упаковка `.deb` (контейнер Ubuntu 22.04) и пакет NixOS.

### 4.2 На железе не проверялось (🟡)
- **Матрица ФС × размеры кластеров** (авто/ручной) — проверен только ext4 кластер 4 КБ.
- **Linux Live: BIOS (GRUB, openSUSE)** — проверено на железе (openSUSE: GRUB-only Live, ✅). Для GRUB-only Fedora всё равно надёжнее DD (недостаточно данных в ISO для проверки).
- Проверка битых блоков на заведомо «убитой» флешке (на исправной — ✅).
- **Третья волна** (§9.22): безопасное стирание (режим Erase), метка/иконка тома
  (`autorun.inf` + `.ico`), «Save log» из окна; очистка при отмене (§9.21) — тоже
  без проверки на железе.

### 4.3 Не реализовано
FreeDOS/MS-DOS, Windows To Go, автообновление (проверка версии на GitLab), полное
форматирование, persistence кроме casper, advanced format (512e/4Kn).

### 4.4 Планы (не согласовано)
Бэклог паритета с Rufus и порядок шагов — `docs/plans/rufus-parity-backlog.md`;
план режима Non bootable — `docs/plans/non-bootable.md`. Выполнено из бэклога:
метка/иконка тома (`autorun.inf`+`.ico`), «Save log» из окна, безопасное стирание
(§9.22). Ориентир по оставшемуся: автообновление → быстрое/полное форматирование →
persistence шире casper. Решения «не делаем» — в §1 и §7.

## 5. Сборка и тесты

Сборка — только через `nix develop` (системных cmake/Qt6 нет):
```
nix develop
cmake -S . -B build -G Ninja && cmake --build build
ctest --test-dir build --output-on-failure      # сейчас 17/17
nix build .#lufus                                # пакет
```
- Имя `LUFUS_APP_NAME`/`LUFUS_APP_ID` задаётся в `CMakeLists.txt`.
- `nix build` иногда падает ICE gcc — лечится `--max-jobs 1 --cores 2`.
- **В `nix build` попадают только git-индексированные файлы** (`git add -N`);
  `build/` исключён.
- CI (`.gitlab-ci.yml`): два job'а на `nixos/nix` — `flake-check`
  (`nix flake check --no-build`) и `build-and-test` (devShell + cmake/ninja +
  ctest + `nix build`). `--all-systems` не используется: syslinux (зависимость)
  не поддерживает aarch64. Тесты гоняются с `QT_QPA_PLATFORM=offscreen`.
- Исходный язык приложения — **английский**, русский только в `lufus_ru.ts`
  (591 сообщение, 0 непереведённых; `lufus_en.ts` — пустые). Сборка `.qm`
  автоматическая (`lrelease` + цель `lufus_translations`).
- Иконки: `QIcon(":/icons/*.svg")` требует imageformat-плагин `qtsvg`
  (`libqsvg.so`). Он добавлен в `default.nix`, devShell (`flake.nix`) и deb-образ;
  без него все SVG молча рисуются пустыми.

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
же бинарём — путь = `exec.path` polkit-политики), ISO/DD/Format-режимы в
`runPrivilegedWorker`, ревалидация задания и запрет системного носителя в
root-процессе, `Job`/`Progress` JSON-контракт, `main.cpp --worker-path`
(pkexec чистит окружение — PATH передаётся явно).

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

- **9.1 UDF-распаковка и PATH воркера (2026-10-07).** Windows11.iso — UDF-only;
  libarchive в nixpkgs собран без UDF → fallback на 7z (только при непустом
  префиксе или UDF-сигнатуре `NSR02`/`NSR03`, чтобы честно-пустые синтетические
  ISO не уходили в 7z). pkexec чистит окружение → `--worker-path` + `qputenv(PATH)`,
  headless-флаги раньше value-флагов. `default.nix` — `p7zip`.
- **9.2 Тип GPT-раздела (0x80300001).** Setup падал до выбора языка: весь контент
  помечался ESP-типом, а Windows перечисляет тома только для Microsoft Basic Data.
  Фикс `PartitionTable::gptTypeGuidFor` — ESP-тип только для настоящего ESP
  (`isEsp && !wholeContent`); контент → Basic Data, ext4 → linux; MBR-FAT32 — `0x0B`.
  Проверено на железе. Secure Boot: `bootx64.efi` совпадает с ISO.
- **9.3 Boot Index.** Модификации писались в образ 1, а `boot.wim` содержит 2 образа
  (WinPE + Setup), загрузочный индекс = 2. Фикс `WimTool::bootIndex()` —
  читается перед правкой; 0→образ 1, ошибка → фатальна.
- **9.4 Структурные дефекты unattend (oobeSystem).** Падение после 2-й перезагрузки
  (~77/94%). Локали вынесены в компонент `Microsoft-Windows-International-Core`;
  удалены `StartPanelOff` и `HideLocalAccountScreen`. Проверено на железе.
- **9.5 Windows 11 24H2: падение на 58% (specialize).** Дублирующий
  `RunSynchronousCommand` с LabConfig в `specialize` ронял установку. Убран;
  LabConfig делает офлайн-правка `SYSTEM`; возвращён `HideOnlineAccountScreens` в
  `OOBE`. Проверено на железе. Диагностика: `C:\Windows\Panther\UnattendGC\setuperr.log`.
- **9.6 Ревалидация системного носителя в DD.** Блок ревалидации стоял **после**
  ветки `DdRaw` — root-процесс не проверял, что носитель не системный. Поднят выше;
  жёсткий отказ только на `isForbidden()`, «спросить» пропускается (GUI подтвердил).
- **9.7 Крупные Windows (>4 ГиБ): NTFS + UEFI:NTFS.** FAT32 не держит файл >4 ГиБ.
  Схема: большой NTFS-раздел со всем контентом + FAT (1 МиБ) с загрузчиком
  UEFI:NTFS (`EFI/Rufus/ntfs_x64.efi`). В GPT контент — Basic Data, загрузчик — ESP;
  в MBR контент — `0x07`, ESP — `0xEF`. Вендоринг `src/resources/uefi/uefi-ntfs.img`
  (из Rufus, GPLv3). BIOS + крупный Windows → NTFS без UEFI:NTFS с предупреждением.
- **9.8 FAT32 + `install.wim` >4 ГиБ: сплит ДО распаковки.** 7z не мог извлечь
  `install.wim` прямо в FAT32. Режем WIM **во время** распаковки: файл исключается
  из основной распаковки (`-x!`, `--exclude`, фильтр записей), извлекается в
  staging, `wimlib-imagex split … 4000`, готовые `install.swm` кладутся в
  `sources/`. Планировщик: `windowsFat32OneVolume` при **явном** FAT32 — один
  FAT32-том на весь диск. Проверено на железе (26H2, GPT + UEFI + FAT32).
- **9.9 Staging-каталог для сплита.** `/tmp` (tmpfs) не вмещал многогигабайтный
  образ. `selectStagingParent()` выбирает по `QStorageInfo::bytesAvailable`:
  каталог ISO → `/var/tmp` → `$TMPDIR` → `$HOME` (FAT32-кандидаты отбрасываются);
  нужно `installImageSize` + 512 МиБ, иначе понятная ошибка вместо `errno=28`.
  Заодно: `sync -f` ждёт до 30 мин; размонтирование неленивое с откатом на lazy.
- **9.10 Полировка UI (несколько правок).** Настройки (тема/язык/журнал) — отдельной кнопкой
  «Настройки»/«Settings» (иконка `gear.svg`). Дубль проверки битых блоков убран
  (осталась кнопка-щит над списком). «Показать системные диски» — переключатель в
  строке выбора устройства (`hard-drive.svg`). «Show all disks» заменена на
  «Refresh list» (`refresh.svg`).
- **9.11 Иконки не отображались.** Не хватало qtsvg-плагина (`libqsvg.so`) — см. §5.
- **9.12 Linux Live BIOS: chain MBR.** BIOS-цель копировала **гибридный MBR образа**
  (код isolinux, ищет `isolinux.bin` по boot-info-table) → «isolinux.bin missing or
  corrupt». Фикс: в LBA0 пишется цепной MBR из поставки syslinux
  (`SyslinuxTool::mbrBootstrap()` — `mbr.bin`/`gptmbr.bin`, 440 байт); гибридный —
  только fallback. Проверено на железе.
- **9.13 Linux Live BIOS: «No configuration file found».** SYSLINUX ищет
  `syslinux.cfg`, а Mint кладёт `isolinux.cfg` (это имя ISOLINUX). Фикс:
  `SyslinuxTool::ensureConfig()` копирует `isolinux.cfg` → `syslinux.cfg` при
  отсутствии последнего (при смонтированном разделе, после `BootConfigPatcher`).
  Проверено на железе (Mint, MBR + BIOS).
- **9.14 Отказ от AppImage в пользу `.deb` (2026-10-14).** Удалены
  `scripts/build-appimage*.sh`, `packaging/appimage/`, `docs/appimage*.md`; убраны
  опция `LUFUS_INSTALL_APPRUN` и AppImage-ветка в `RootAuthority`; почищены
  `.gitignore`/`.dockerignore`; документация переведена на `.deb`.
- **9.15 Режим «Non bootable» (2026-10-16).** `WriteMode::Format`,
  `IsoLayoutPlanner::planFormat` (один раздел на весь диск, без ESP, `target` жёстко
  UEFI), `IsoWriter::runFormat` (unmount → wipe → таблицы → ФС). ext4 отклоняется;
  FAT32 64 КБ поддержан; планировщик предупреждает при <65525 кластерах.
  Проверено на железе.
- **9.16 Контрольные суммы и verify после ISO-записи (2026-10-16).**
  `ImageChecksum` (MD5/SHA-1/SHA-256 за один проход блоками 4 МиБ, отмена) +
  `ChecksumDialog` (QFutureWatcher, поле «Эталон»). `WriteVerifier` перечитывает
  записанное: в ISO — собственные raw-регионы (таблицы, backup GPT, UEFI:NTFS) +
  сигнатуры ФС; в DD — побайтово `RawWriter`. `Result.log` → журнал GUI. Прогресс
  97–99%. Ограничение: verify в ISO не побайтовый; `ChecksumDialog` считает сумму
  **файла образа**, не носителя.
- **9.17 Проверка ext4-записи (2026-10-16).** Два бага, из-за которых ext4-ветка на
  железе не работала: `MountGuard::mount` передавал `umask=0077` (опция FAT/NTFS/exFAT),
  и ext4-раздел не монтировался для распаковки → для ext4 только `-o rw`;
  `WriteVerifier` сравнивал магию ext4 в обратном порядке (`0xEF 0x53` вместо
  little-endian `0x53 0xEF`) → verify всегда падал (тест зеркалил ту же ошибку —
  исправлен). Проверено: Fedora Everything, GPT + UEFI, ext4, кластер 4 КБ.
- **9.18 Linux Live BIOS: GRUB-only (openSUSE, 2026-10-17).** Три причины отказа
  BIOS-загрузки GRUB-only образов: (1) `BootloaderInstaller::bootloaderDirectory()`
  знал только `isolinux`/`syslinux`, а `stage()` для grub выходил с `applied=false`
  → `grub-install` вообще не вызывался; (2) `GrubTool::installBios` получал раздел
  (`/dev/sdd1`) вместо всего диска → `core.img` некуда положить; (3) после
  `grub-install` verify падал «partition table differs at offset 92» — grub
  переписывает MBR-bootcode, а регион верификации хранил старый сектор.
  Фикс: `grubDirectory()` (`boot/grub2`/`boot/grub`), `diskPath` в `Input`,
  `--directory=<образ>/boot/grub2/i386-pc`, копия конфига в `$prefix/grub/grub.cfg`
  (prefix = `($root)/grub`), исключение региона сектора 0 из verify для GRUB BIOS.
  Шаги UI обобщены («BIOS bootloader/BIOS boot sector»). Проверено на железе:
  openSUSE Tumbleweed GNOME Live, MBR + BIOS — запись и загрузка.
- **9.19 Persistence Mint: имя файла и таб-разделитель (2026-10-17).** Тест Mint 22.3
  (GPT + UEFI + FAT32) не сохранял сеанс. Разбор `casper/initrd.lz` Mint 22.3
  (zstd-архив) показал две причины: (1) `root_persistence_label` в casper 20.04+/Mint 20+
  по умолчанию ищет файл **`writable`**, а `casper-rw` — только если есть **раздел**
  с такой меткой; Lufus создавал `casper-rw` → `find_cow_device` не находил файл;
  (2) `BootConfigPatcher::isKernelLine()` требовал пробел после `linux`, а UEFI-конфиг
  Mint (`boot/grub/grub.cfg`) использует **таб** (`linux\t/casper/vmlinuz … --`) →
  токен `persistent` не дописывался. Фикс: `Persistence::storeFileName()` = `writable`
  (файл и метка ext4), `isKernelLine()` принимает любой пробельный разделитель,
  `addPersistentOption()` обрабатывает и `---` (Ubuntu), и `--` (Mint). Итог: в
  `boot/grub/grub.cfg` дописывается `persistent`, casper находит файл `writable`.
  Добавлен тест `bootConfigAddsPersistentToTabbedLine`. Проверено на железе:
  Mint 22.3 (GPT + UEFI + FAT32) — сеанс (созданная папка) сохраняется между
  перезагрузками.
- **9.20 Жёсткая безопасность и полировка по итогам внешней ревизии (2026-10-19).**
  Пакет правок по замечаниям внешнего критика (согласовано владельцем):
  **(A)** ревалидация в `runPrivilegedWorker` ужесточена: канонический путь,
  отказ вне `/dev/`, `stat`+`S_ISBLK`, обязательное совпадение устройства с
  enumeration `lsblk` (иначе отказ), затем `SystemDiskFilter`; **(A)** жёсткая
  блочность (`S_ISBLK`) в `IsoWriter::writeAt` и `FilesystemFormatter::run`,
  `O_NOFOLLOW` в `RawWriter::openDevice`/`IsoWriter::writeAt` (в тестах RawWriter
  пишет в обычные файлы, поэтому S_ISBLK только в воркер-ветке); **(B)** отмена
  дочерних утилит: `FilesystemFormatter` (mkfs, поллинг `waitForFinished(200)`)
  и `IsoExtractor` (bsdtar/7z/wimlib — `waitCancellable`) получили `CancelFn`;
  отмена в ISO/Format больше не уходит в fallback-ветки; **(B)** отмена после
  завершения теперь отдельное событие `cancelled` (раньше GUI показывал
  «Write failed: Write cancelled»), `RootAuthority::emitFinishedOnce` прокидывает
  флаг, `MainWindow` пишет Warning; **(B)** `MainWindow::closeEvent` во время
  записи спрашивает подтверждение и ждёт корректной остановки воркера
  (до 180 с) вместо мгновенного SIGKILL из деструктора; **(B)** прогресс ISO:
  поле `Progress::percent` (0..100), полоса по процентам, «X of Y» и ETA — только
  в байтовом (DD) режиме; **(B)** текст persistence честный: только casper
  (Ubuntu/Mint), Debian Live (live-boot) не поддерживается — UI, README и docs
  синхронизированы; **(C)** загрузка Windows ISO: проверка `Content-Length`,
  обработка ошибки записи (диск переполнен) в `FileDownloader`, SHA-256
  скачанного образа считается после загрузки и показывается для сверки с сайтом
  Microsoft; **(C)** удалён мёртвый `WriteWorker` (не вызывался, дублировал
  `main.cpp`); **(C)** polkit: `allow_active` = `auth_admin` вместо
  `auth_admin_keep` (пароль на каждый запуск воркера); добавлен `SECURITY.md`
   (модель угроз, как сообщать об уязвимостях). Переводы ru обновлены
   (lupdate + 25 новых строк), `docs/architecture` (ru/en) — реальные JSON-события
   и проценты. Сборка и 17/17 тестов — зелёные; на железе пакет не проверялся.

- **9.21 Вторая волна после внешней ревизии: CI и мелкие→крупные T-пункты (2026-10-19).**
  Порядок согласован владельцем («всё по нарастающей, CI добавим»). Выполнено:
  **CI:** `.gitlab-ci.yml` — два job'а на `nixos/nix:latest`: `flake-check`
  (`nix flake check --no-build`, без `--all-systems` — syslinux не поддерживает
  aarch64) и `build-and-test` (devShell + cmake/ninja + `ctest` + `nix build`,
  `QT_QPA_PLATFORM=offscreen`); бейдж pipeline в README (ru/en); строка CI в §1.
  **T5 (честный источник загрузки):** `FileDownloader::finalUrl()` (редиректы),
  `DownloadDialog` показывает «Source: URL» в статусе и в итоговом сообщении.
  **T2 (идентичность носителя):** поле `Job::deviceRdev` (не сериализуется) +
  сверка `fstat().st_rdev` при каждом открытии — `RawWriter::openDevice`,
  `IsoWriter::writeAt`, `WriteVerifier` (параметр `expectedRdev`, по умолчанию 0,
  чтобы тесты RawWriter в обычные файлы работали); отказ «Device identity mismatch».
  **T3 (whitelist трансформов):** `WriteJob::validateTransforms()` — вызывается из
  `fromJson` (т.е. и в root-воркере): модификации только при `isWindows`, файлы
  только из корней `autounattend.xml|sources/|efi/|boot/`, PatchRegistry — только
  `sources/boot.wim` + hive `SYSTEM` + префикс HKLM + ключ `\Setup\LabConfig`,
  чужие поля не по типу — отказ. 4 новых теста в `tst_core` (всего 25 методов).
  **T6 (честный прогресс ISO):** `IsoWriter::Stage.kind` (реальная фаза) вместо
  percent-бакетов в `main.cpp`; `writeStageKey()` в `Progress`; добавлена мапа
  «mounting» в `RootAuthority` (раньше этап не отображался); новые шаги
  «Mounting partition» и «Extracting image contents» (две долгие фазы раньше молчали).
  **T1 (очистка при отмене):** `IsoWriter::cleanupCancelledWrite()` — unmountAll +
  обнуление первых/последних 1 МиБ (`writeAt` с rdev) + честные строки в журнал;
  вызывается из `abort()` ISO/Format при `deviceTouched` (флаг ставится перед первым
  wipe) и в `main.cpp` после отменённого DD (если записана хоть страница).
  Переводы: lupdate + 20 новых ru-строк (0 unfinished; en как source-language).
  `docs/architecture` (ru/en) — stage из `Stage.kind` + очистка при отмене.
  Сборка чистая, 17/17 ctest. **На железе второй волне не проверялась** (в т.ч.
  очистка при отмене); T4 (PATH-харден) — не делалось, ограничение в SECURITY.md.

- **9.22 Третья волна: Save log, метка/иконка тома, безопасное стирание (2026-10-19).**
  Владелец выбрал три пункта из бэклога паритета («делаем»). Выполнено:
  **Save log:** `LogDialog::saveText(text, fileName, error)` (статическая, `saveToFile`
  делегирует) + пункт меню «Save log...» (`m_actSaveLog`) и `MainWindow::saveLog()`
  (имя `lufus-log-yyyyMMdd-HHmmss.txt`, ошибка — `QMessageBox::warning`, успех —
  строка в журнал). **Метка/иконка тома:** новый `src/core/AutorunFiles` —
  `infContents()` (`[autorun]`, `label=`, `icon=autorun.ico`, CRLF, пустая метка
  пропускается) и `write()`/`writeFiles()` (для тестов без Qt-ресурсов); ассет
  `src/resources/autorun/autorun.ico` (48×48 BMP + 256×256 PNG-запись, сгенерирован
  из `packaging/icons/lufus_applogo.png` скриптом-однодневкой в `/tmp`, в репо не
  добавлен) в `lufus.qrc`; флаг `WriteJob::extendedLabel` (только ISO/Non bootable,
  валидация в `fromJson`); чекбокс в `ImageOptionsPanel`
  (+`setExtendedLabelAvailable`, доступен в ISO/Format, гаснет в DD/Erase); запись
  после распаковки в `IsoWriter::run` (контентный раздел) и после mkfs в `runFormat`
  (mount → write → unmount); сбой — предупреждение в журнал, запись продолжается.
  **Безопасное стирание:** `WriteMode::Erase` (ключ `"erase"`, имя «Secure erase»),
  `WriteStage::Erasing` (ключ `"erasing"`, мапа в `RootAuthority`), новый
  `src/core/SecureErase` (unmountAll → open с `O_NOFOLLOW`+сверкой rdev → BLKGETSIZE64/
  lseek → блоки 4 МиБ нулями или из `/dev/urandom` → fsync; отмена между блоками,
  прогресс по байтам, откат не делается — цель и есть затирание); ветка в воркере
  `main.cpp` (`needsImage` теперь исключает Format и Erase) с теми же событиями
  (progress со `stage:"erasing"`, done/error/cancelled); UI: четвёртый пункт
  комбобокса «Безопасное стирание»/`BootMode::Erase`, строка `m_eraseRow` с
  чекбоксом «случайные данные вместо нулей» (видна только в Erase; панели опций и
  persistence прячутся), обязательный `QMessageBox::warning`-подтверждение с
  «носитель будет перезаписан»; кнопки SELECT/Download/Checksum в Erase выключены.
  Заодно исправлена неточность: сообщение про недоступные Windows-опции больше не
  говорит «в режиме DD» (режимов стало больше). Тесты: `tst_core` +2 режима
  (round-trip `erase`, `eraseRandom` только в Erase) и обновлённые наборы стадий,
  `tst_rawwriter` +4 (`SecureErase`: нули, random, отмена, отсутствующий носитель);
  всего 17/17 ctest, `tst_core` 31, `tst_rawwriter` 23. Переводы: lupdate + 34 новых
  ru-строки (0 unfinished). README (ru/en) — три строки статуса 🟡 и убраны
  выполненные пункты из «не реализовано»; `docs/architecture` (ru/en) — модули,
  ветка Erase и событие `erasing`. **На железе третья волна не проверялась.**
  **Дополнение (2026-10-19):** генератор иконки перенесён из временного каталога в
  `scripts/gen-autorun-ico.py` (пути считаются от корня репозитория, запуск из любого
  каталога; повторный прогон даёт побайтово тот же `.ico`). По указанию владельца
  неймспейс переименован `lufsus` → `lufus` глобально (907 вхождений в 127 файлах
  `src/`+`tests/`, включая жёсткие ожидания контекстов в `tst_i18n`); контексты в
  `.ts` переименованы до `lupdate`, поэтому переводы не потерялись (`lupdate`: 0 new
  / 654 existing, ru — 0 unfinished). Заодно исправлен устаревший путь в manpage:
  `~/.config/lufus/lufus.conf` (в коде `setOrganizationName("lufus")`).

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
