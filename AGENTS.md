# AGENTS.md — журнал проекта lufus

Нативный аналог Rufus для Linux: запись ISO/IMG на USB-накопители, схема разделов
MBR/GPT, целевая система BIOS/UEFI, ФС FAT32/NTFS/ext4/exFAT, проверка носителя
на битые блоки. Компоновка интерфейса Rufus 1:1, но иконка, логотип и название —
свои (проект не связан с Rufus/Aibo и не использует его товарные знаки).

> Рабочий журнал: архитектурные решения, статус фаз, важные договорённости.
> Правки в `~/.config/opencode/AGENTS.md` (глобальный файл) — отдельно, по
> явному разрешению владельца.

---

## 1. Зафиксированные решения (согласовано с владельцем)

| Вопрос | Решение |
|---|---|
| Стек | C++17 + Qt 6 Widgets, без QML |
| Режимы записи | `ISO` (разметка + распаковка образа), `DD-RAW` (побайтовая запись), `Non bootable` (только разметка + форматирование без образа), переключатель в UI |
| Привилегии | `pkexec` + polkit-action; job передаётся привилегированному процессу через stdin |
| Упаковка | `CMakeLists.txt` + `.deb` (`debian/`, `scripts/build-deb.sh`) + `flake.nix`/`default.nix` для NixOS |
| Внешний вид | Компоновка Rufus 1:1, собственные иконка/лого/название |
| Имена | бинарь/пакет `lufus`, APP_ID `org.lufus.Lufus`; C++ неймспейс — `lufsus` (намеренно, для совместимости тестов) |
| Windows-опции | Паритет с Rufus: unattend + офлайн-правка реестра в `boot.wim`. Выбор редакции, ESD→WIM и удаление OneDrive/Outlook — НЕ делаем |
| Linux Live | Mint/Ubuntu/Debian в ISO-режиме (single-volume + persistence); BIOS-загрузка Syslinux, для GRUB-only (Fedora) GRUB BIOS реализован, но на железе не проверен — надёжнее DD |
| Лицензия | GPL-3.0-or-later |
| CI | Не добавляется на текущем этапе (решение владельца) |

## 2. Каналы распространения

1. **`.deb`** (основной канал для обычных дистрибутивов) — `scripts/build-deb.sh`
   + `debian/`, сборка в контейнере Ubuntu 22.04 (`packaging/docker/Dockerfile.deb`,
   glibc 2.35) через `dpkg-buildpackage` + `debhelper`; совместим с Ubuntu 22.04+
   и Debian 12+. Внешние утилиты объявлены в `Depends`.
2. **NixOS/nixpkgs** — `default.nix` (нативная сборка) и `flake.nix`
   (`nixpkgs-nixos-26.05`, только stable-канал, без unstable).
3. `.rpm` — вне текущего объёма.

> AppImage **снят с поддержки** (2026-10-13): владелец проверил `.deb` на железе,
> канал переключён на `.deb`. `packaging/docker/Dockerfile.appimage` оставлен на
> случай возврата, но скрипты/AppRun/документация AppImage удалены.

## 3. Структура репозитория

```
CMakeLists.txt      cmake/         — сборка
flake.nix           default.nix    — NixOS
AGENTS.md                          — этот журнал
src/core/           — системная логика (устройства, права, запись, ФС, разметка)
src/ui/             — интерфейс Qt Widgets
src/resources/      — стиль, иконки, переводы
debian/             — упаковка .deb (control, rules, changelog, copyright)
packaging/desktop/  — .desktop-шаблон
packaging/metainfo/ — AppStream metainfo
packaging/polkit/   — polkit policy (.in)
packaging/icons/    — иконка приложения
packaging/docker/   — Dockerfile.deb (сборочный образ)
scripts/            — build-deb.sh
tests/              — модульные тесты (Qt Test)
docs/               — документация (ru/en)
```

## 4. Журнал фаз (1–8)

Порядок фаз: сначала ядро, потом упаковка, потом документация. Фаза закрыта,
когда проходит `nix develop` → `cmake` → `ctest`. Сборка — только через
`nix develop` (системных cmake/Qt6 нет): `cmake -S . -B build -G Ninja &&
cmake --build build`, затем `ctest --test-dir build --output-on-failure`.
`nix build .#lufus` собирает пакет. Имя LUFUS_APP_NAME/LUFUS_APP_ID задаётся в
`CMakeLists.txt`.

- **Фаза 1 — каркас, CMake, UI** (завершена 2026-10-02): структура каталогов,
  `CMakeLists.txt`, `flake.nix`/`default.nix`, заголовки ядра, главное окно
  (выбор устройства, опции образа, прогресс, лог), диалоги (журнал, About,
  проверка битых блоков), ресурсы и SVG-иконки, `main.cpp`, `packaging/appimage/*`.
  На старте `DeviceEnumerator` отдаёт демо-набор.
- **Фаза 2 — устройства и защита** (2026-10-02): `MountInfo` (разбор
  `/proc/self/mountinfo`, unescape, btrfs/swap), `DeviceEnumerator`
  (`lsblk --json` + sysfs + mountinfo; тестируемые парсеры через
  `Options::sysfsRoot`), `SystemDiskFilter` (жёсткий запрет системных носителей,
  LVM/RAID/LUKS, активный swap; подтверждение для внутренних дисков), UI-пометки
  и блокировка READY, `--list-devices` / `--all-devices`.
  Замечания: `DeviceInfo::writable` — справочное (реальные права даёт pkexec);
  пустой список — не ошибка; `bus` берётся из `TRAN`, а из sysfs — только если
  `TRAN` пуст; тест `tst_deviceselector` (offscreen); **в `nix build` попадают
  только git-индексированные файлы (`git add -N`), `build/` исключён**.
- **Фаза 3 — DD и проверка носителя** (2026-10-02): `RawWriter` (запись блоками,
  отмена, `checkLimits()`, read-back verify), `BlockChecker` (до 32 потоков, карта
  битых блоков, разрушающий режим), диалог проверки с картой, `--block-check`.
  Замечания: носитель открывается без `O_CREAT`; размер блочного — `BLKGETSIZE64`,
  файла — `lseek`; короткий хвост дополняется нулями; проверка по умолчанию
  read-only, разрушающий режим — по снятию галочки; хвост короче блока не
  проверяется. Тесты `tst_rawwriter`, `tst_blockcheck`.
- **Фаза 4 — режим ISO** (2026-10-03): `IsoImage` (PVD/El Torito ISO9660, hybrid
  MBR), `PartitionTable` (MBR 4 primary + GPT с CRC32 и резервной копией),
  `FilesystemFormatter` (vfat/ntfs/ext4/exfat + метка), `MountGuard`, `IsoExtractor`
  (libarchive, fallback bsdtar, префикс EFI, безопасность путей), `IsoLayout`/
  `IsoWriter`, `IsoImageBuilder` (синтетический ISO9660 для тестов).
  Замечания: исправлена both-endian (`putBothEndian32/16`, LE-first — иначе
  libarchive «Unrecognized archive format»); GPT с backup и общим disk GUID;
  hybrid MBR объединяется с защитной/обычной MBR, bootstrap 440 байт переносится;
  UEFI-ESP = отдельный FAT32 512 MiB с только `EFI/`. Тесты 6/6, 27.
- **Фаза 5 — поток и привилегии** (2026-10-03): `WriteWorker` в `QThread` (этапы,
  прогресс, скорость, отмена), `RootAuthority` (pkexec + JSON через stdin/stdout),
  ISO- и DD-режимы в `runPrivilegedWorker`, ревалидация задания в root-процессе,
  polkit `.policy`, интеграция в `MainWindow` (START → pkexec, прогресс, отмена,
  модальное подтверждение для внутренних дисков).
- **Фаза 6 — упаковка** (2026-10-03): `cmake --install` (бинарь, AppRun, .desktop,
  metainfo, иконка, policy), `scripts/build-appimage.sh` (`--docker`,
  `--appdir-only`, `--no-clean`), excludelist (glibc-семейство), упаковка
  `appimagetool` (хостовый путь). В nixpkgs 26.05 `appimagetool` отсутствует —
  полноценная AppImage через nix не настроена, используется скрипт (docker).
  Все шаблоны переименованы под `lufus`/`org.lufus.Lufus`. Позже (2026-10-10)
  упаковка переведена на `linuxdeploy` + `linuxdeploy-plugin-qt` в образе
  сборщика Ubuntu 22.04 (`packaging/docker/Dockerfile.appimage`,
  `scripts/build-appimage-portable.sh`); `--docker` делегирует ему. Сборка
  **проверена**: `build-appimage/lufus-1.0.0-x86_64.AppImage` (~27 МБ) запускается
  в Ubuntu 22.04 (`--appimage-extract-and-run --help`). Версия для имени файла
  извлекается из блока `project(...)` `CMakeLists.txt` (устойчиво к переносу
  `VERSION` на отдельную строку; в `linuxdeploy` — `LINUXDEPLOY_OUTPUT_VERSION`).
  В контейнере нет FUSE → linuxdeploy-обёртки запускаются через
  `--appimage-extract-and-run`.
- **Фаза 7 — тесты и документация** (2026-10-03): Qt Test (CRC32 GPT, ISO9660 PVD,
  фильтр дисков, ФС↔кластер), `README`/`README_en` (бейджи, переключатель языка),
  `docs/architecture*`, `docs/usage*` (ru/en).
- **Фаза 8 — полировка** (2026-10-03, аудит 2026-10-03): i18n (274 строки, ru/en),
  темы (тёмная/светлая/системная), QSettings (геометрия, тема, язык, режим,
  последний образ), смена языка на лету (`retranslateUi` + `changeEvent`), журнал
  ошибок в файл и crash dump. Аудит выявил 3 причины неработающих переводов:
  (1) локальный `tr()`-хелпер в ядре давал контекст `"RawWriter"` вместо
  `lufsus::RawWriter` — все вызовы переведены на явный
  `QCoreApplication::translate("lufsus::Класс", ...)`; (2) `lufus.qrc` дублировал
  префиксы (`:/styles/styles/...`) — весь ресурс переведён на `prefix="/"`;
  (3) `.qm` лежали вне `qrc` — каталог перенесён в `src/resources/translations/`.
  Сборка `.qm` автоматическая (`lrelease` + `lufus_translations`); в Nix добавлен
  `qt6.qttools`. Исходный язык — **английский**, русский только в `lufus_ru.ts`.
  Регрессии: `tests/tst_i18n.cpp`.

## 5. Фаза 9 — Windows 11: паритет с Rufus

Статус: **завершена по коду**, проверена на реальном железе (см. §6). Цель —
модификации, которые Rufus делает по кнопке START (диалог «Customize Windows
installation?»). Свой редактор ISO9660 не нужен: содержимое распаковывается в
примонтированный раздел, файлы инъецируются, WIM правится на месте.

### 5.0 Что выяснено о Rufus
- Rufus **не патчит исполняемые файлы**. Механизм — офлайн-правка реестра в
  `boot.wim` + `unattend.xml`. **Правится только `boot.wim`**: unattend кладётся
  в корень как `Autounattend.xml` (если есть секция `WindowsPE`), иначе — на
  носитель в `sources/$OEM$/$$/Panther/unattend.xml`. В `install.wim` unattend
  **не** кладётся.
- `Windows\System32\config\SYSTEM` извлекается из `boot.wim`, ключи добавляются,
  hive возвращается в образ.
- `sources\appraiserres.dll` заменяется пустым файлом (appraiser отваливается
  целиком — обход всех проверок разом).
- Пункты диалога: MSG_329/330/331/332/333/334/335/323/350 + меню QoL. Rufus 4.15.

### 5.1 Матрица паритета
| Пункт WUE | Механизм |
|---|---|
| Обход RAM/SecureBoot/TPM (MSG_329) | `HKLM\SYSTEM\Setup\LabConfig`: 5 ключей (BypassTPMCheck, BypassSecureBootCheck, BypassRAMCheck, BypassCPUCheck, BypassStorageCheck) — офлайн-правка `SYSTEM`; плюс пустой appraiserres |
| Обход онлайн-учётки (MSG_330) | `LocalAccounts` + `HideOnlineAccountScreens`; `BypassNRO` оставлен как legacy |
| Отключение телеметрии (MSG_331) | `ProtectYourPC=3` в unattend |
| Локальная учётка (MSG_333) | `LocalAccounts`; пароль только в памяти |
| Регион (MSG_334) | язык/регион хоста в unattend |
| BitLocker (MSG_335) | снятие флагов автошифрования в unattend |
| SkuSiPolicy.p7b (MSG_323) | `RunSynchronousCommand` при первом входе копирует файл из установленной системы на ESP (KB5042562) |
| CA 2023 bootloaders (MSG_350) | на ISO 25H2 уже встроены |

### 5.2 Решения владельца
- **Выбор редакции и ESD→WIM не делаются** (Setup сам показывает выбор). Плата:
  мульти-редакционный ISO не ужимается, «projected size» считается по полному
  образу, при нехватке — предупреждение.
- **WIM правит привилегированный воркер на месте** (гигабайтный temp не нужен).
- **OneDrive/Outlook не удаляются**, меню QoL не реализуется.
- Обход учётки: документированный `HideOnlineAccountScreens` + `LocalAccounts`,
  `BypassNRO` — legacy.

### 5.3 Подзадачи (все выполнены)
- **9.1 Детект Windows-образа** — `src/core/windows/WindowsImage.{h,cpp}`:
  `install.wim|esd`, `boot.wim`, `ei.cfg`, номер сборки, признак Win11 22H2+,
  «projected size»/`fitsDevice()`. Два входа: `inspectIso()` (libarchive) и
  `inspectDirectory()`. Пути в нижний регистр; `ei.cfg` — два формата значений
  (`Build=22631` со знаком «=», `[Channel]`/`[EditionID]`/`[Language]` без);
  номер сборки — первая группа ≥4 цифр (10.0.19045→19045). `IsoImageBuilder`
  получил `fileContents`. Тест `tst_windowsinfo.cpp`.
- **9.2 Офлайн-редактор реестра** — `RegistryHive.{h,cpp}`: extract hive из
  `boot.wim`, генерация `.reg`, импорт `reged -C -I <hive> <prefix> <file.reg>`,
  верификация обратным экспортом. Только `QProcess` (без shell). Замечания:
  `-C` обязателен (иначе reged молча ничего не пишет); успех `reged -x`
  определяется по содержимому, а не коду возврата; `.reg` в ANSI + CRLF;
  `isSafeKeySpec()` запрещает переводы строк, управляющие символы, скобки,
  кавычки. Тест `tst_registry.cpp` + `roundTripOnRealSystemHive` (по env
  `LUFUS_TEST_SYSTEM_HIVE`, без неё — QSKIP).
- **9.3 Обёртка wimlib** — `WimTool.{h,cpp}`: `info --xml`, `dir`, `extract`,
  `update` (команды через stdin), отмена, таймауты, безопасность путей,
  `bootIndex()`. Замечания: правка на месте — `wimlib-imagex update` через stdin
  (полная перезапись не нужна); `append --update-of=N` НЕ правит образ (только
  подсказка для нового образа); `add` — сначала источник на диске, потом путь
  внутри; `--no-progress` не существует; `info --xml` — UTF-16 с BOM (парсить
  байтами `QXmlStreamReader`); `extract` требует `--preserve-dir-structure`;
  таймауты 120 с info/dir, 30 мин extract, 60 мин update; метаданные
  `NAME`/`DESCRIPTION` сохраняются. Тест `tst_wimtool.cpp`.
- **9.4 Генератор unattend** — `WindowsUnattend.{h,cpp}`. Замечания: НЕ
  экранировать значения вручную (двойное экранирование `&`/`"`); XML-декларация
  пишется один раз; `writeNamespace()` в Qt 6.11 пишет аргументы в обратном
  порядке — `xmlns:wcm` объявляется через `writeAttribute`. Тест
  `tst_windowsunattend.cpp` (`xmlIsWellFormed`, `localeComponentStructure`).
- **9.5 Оркестратор** — `WindowsCustomizer.{h,cpp}`: план преобразований, резерв
  места, `PatchRegistry`. Замечания: НЕ создавать по действию на каждый пункт
  (пустой `content` затёр бы готовый unattend); LabConfig — `PatchRegistry`, а не
  пустой `InjectFile`; без `boot.wim` обход аппаратных проверок пропускается с
  предупреждением; appraiserres добавляется всегда. Тест
  `tst_windowscustomizer.cpp`.
- **9.6 Интерфейс** — `WindowsOptionsPanel.{h,cpp}`: диалог с пунктами Rufus,
  подсказками, валидацией имени. Замечания: панель не хранит состояние сама
  (QSettings — забота вызывающего); пароль в QSettings не пишется; валидатор с
  якорями `^...$` (иначе «User/Name» проходит); в DD-режиме панель недоступна;
  GUI-тесту — `QT_QPA_PLATFORM=offscreen`. Тест `tst_windowsoptionspanel.cpp`.
- **9.7 Интеграция в ISO-конвейер** — хуки `IsoExtractor::applyTransforms`
  (Inject/Replace/Delete/Rename), резерв в `IsoLayout` (Σ заменяемых ×1.2, мин
  256 МиБ), путь unattend (boot.wim vs `$OEM$`), `RenameFile` appraiserres ДО
  Inject пустого. `WindowsApplier` правит `boot.wim` в root-воркере.
- **9.8 Воркер и границы доверия** — этапы прогресса и отмена в `WriteWorker`,
  JSON-контракт `Job`/`Progress` (transforms base64, `transformReserveBytes`),
  `IsoWriter::run` принимает `WriteJob`; ревалидация путей
  (`IsoExtractor::isSafeEntryPath`, `WimTool::isSafeWimPath`,
  `RegistryHive::isSafeKeySpec`). **Пишется только `boot.wim`**, `install.wim` —
  read-only.
- **9.9 Тесты трансформаций** — `tst_isomode.cpp`: инъекция, пропуск
  существующего, замена с созданием каталогов, удаление, переименование,
  порядок Rename→Inject, действие вне префикса ESP, небезопасные пути, Panther-
  путь, end-to-end. `IsoWriter::extractorTransforms` сделан public static. Итог
  фазы: 13/13 наборов, 189 тестов.
- **9.10 Сборка/зависимости** — `wimlib` и `chntpw` (`reged`) в devShell и
  runtime + PATH обёртки; в `build-appimage.sh` `bundle_tool wimlib-imagex`,
  `bundle_tool reged` (библиотеки в `usr/lib/<tool>-<name>`).
- **9.11 Документация и переводы** — `docs/architecture*`, `docs/usage*`;
  Windows-контексты переведены (`unfinished: 0`).

### 5.4 Ключевые уроки фазы
- **Правка `install.wim` не нужна**: Rufus открывает его только на чтение,
  подпись не затрагивается. Название редакции в Проводнике сохраняется
  (метаданные `DISPLAYNAME`/`DESCRIPTION` в XML-ресурсе WIM; теряется только при
  `export`+`capture`, чего мы не делаем).
- `reged` медленный на бинарных значениях — приемлемо (правим мелкие ключи).
- Без выбора редакции мульти-редакционный ISO не ужимается — следим через
  «projected size».

## 6. Реальные прогоны и починки (2026-10-07 … 2026-10-13)

Итог: **Windows 11 устанавливается с флешки полностью** (аппаратные проверки
проходят, локальная учётка создаётся, обходы работают); UEFI и Secure Boot — OK;
Linux Mint в ISO-режиме — OK (в т.ч. **BIOS + MBR**, меню Syslinux);
DD-режим (`.img`/`.dd` + верификация) — OK.

### 6.1 UDF-распаковка и PATH воркера (2026-10-07)
- Windows11.iso — **UDF-only** (ISO9660-часть пуста; 1058 файлов в UDF). libarchive
  из nixpkgs собран **без UDF**; 7z UDF читает.
- Первый прогон упал на `bsdtar not found`: pkexec чистит окружение, воркер не
  находил bsdtar/7z/wimlib/reged.
- Фиксы: `main.cpp` — `--worker-path` + `qputenv("PATH", ...)`, headless-флаги
  раньше value-флагов; `RootAuthority` передаёт воркеру `PATH`; `IsoExtractor` —
  fallback на bsdtar/7z (только при непустом префиксе либо UDF-сигнатуре
  `NSR02`/`NSR03` в VRS, чтобы честно-пустые синтетические ISO не уходили в 7z);
  `WindowsImage` — `scanVia7z()`/`readEiCfgVia7z()`; метка тома из задания;
  `unmountPart` → фатальная ошибка; `default.nix` — `p7zip`. Тест-регрессия
  `extractTransformsPantherUnattendMediaPath`.
- «failed to flush partition data» — `sync -f` не уложился в 120 с на USB при
  4.6 ГБ, данные корректны (некритично). pkexec требует `SHELL` из `/etc/shells`
  (в `nix develop` обход: `env SHELL=/run/current-system/sw/bin/bash ...`).

### 6.2 Тип GPT-раздела носителя (0x80300001)
- Симптом: Setup падал сразу, до выбора языка. Причина: тип GPT выбирался по ФС,
  и весь контент помечался ESP (`C12A7328-…`); Windows перечисляет тома только
  для Microsoft Basic Data (FindFirstVolume) → нет источника.
- Фикс: `PartitionTable::gptTypeGuidFor(kind, isEsp)` — ESP-тип только для
  настоящего ESP (`isEsp && !wholeContent`), контент → Basic Data
  (`EBD0A0A2-…`), ext4 → linux. Прошивке тип не важен (ищет
  `\EFI\BOOT\BOOTX64.EFI` на любом FAT). MBR-FAT32 остался `0x0B`.
  Регрессия `tst_isomode::gptTypeGuidFollowsPartitionRole`. Проверено на железе.
- Secure Boot: `efi/boot/bootx64.efi` совпадает с ISO (подпись Microsoft ПК 2011),
  грузится с SB. На одном HP падало из-за сбитого Platform Key — проблема
  прошивки, не приложения. `nix build` иногда падает ICE gcc — лечится
  `--max-jobs 1 --cores 2`.

### 6.3 Boot Index (модификации писались не в тот образ)
- Симптом: Windows ставилась, но обход учётки не срабатывал.
- Причина: `WindowsApplier` правил образ 1, а `boot.wim` содержит 2 образа
  (WinPE + Setup), загрузочный индекс = 2 из заголовка WIM (`info --header`).
- Фикс: `WimTool::bootIndex()`/`parseBootIndex()`, индекс читается перед правкой
  (extract/update hive + unattend), 0→образ 1, ошибка чтения → фатальная.
  Тесты `parsesBootIndex`, `readsBootIndexFromWim`, `applierTargetsBootImage`.

### 6.3.1 Структурные дефекты unattend (oobeSystem)
- Симптом: падение после второй перезагрузки (~77% / ~94%). Вторая перезагрузка
  = проход `oobeSystem`.
- Фиксы в `WindowsUnattend.cpp`: локали вынесены в отдельный компонент
  `Microsoft-Windows-International-Core` (InputLocale/SystemLocale/UserLocale/
  UILanguage; `InputPreferences` не существует); удалены `StartPanelOff` и
  `HideLocalAccountScreen`; в windowsPE `ProductKey` добавлен пустой `<Key />`.
- Проверено на железе: установка проходит, локальная учётка создаётся.
- Регрессия `localeComponentStructure`.

### 6.3/24H2. Windows 11 24H2: падение на 58% (specialize)
- Симптом: установка доходила до ~58%, затем «неожиданно перезагрузился».
- Причина: дублирующий `RunSynchronousCommand` с LabConfig в проходе
  `specialize` (Rufus issue #192/#2434) ронял установку на 24H2. Обход железа и
  так делает офлайн-правка `SYSTEM`.
- Фикс: убран `RunSynchronousCommand` с LabConfig из `specialize`; условие
  `specialize` — `bypassOnlineAccount || applySkuSiPolicy`; возвращён
  `HideOnlineAccountScreens` в `OOBE`; `WindowsCustomizer::needUnattend` не
  включает `bypassHardwareChecks`. Тесты обновлены (`tst_windowsunattend`,
  `tst_registry`, `tst_windowscustomizer`). **Проверено на железе — установка
  проходит.**
- Диагностика при повторе: `C:\Windows\Panther\UnattendGC\setuperr.log`
  (Shift+F10 на экране ошибки).

### 6.4 Ревалидация системного носителя в DD-воркере (2026-10-10)
- Симптом/риск: в `main.cpp` ревалидация задания (существование образа/устройства,
  `/dev/`, запрет системного носителя через `SystemDiskFilter`) стояла **после**
  ветки `mode == DdRaw`. DD-режим вызывал только `RawWriter::checkLimits` (размеры
  образа/носителя) — root-процесс не проверял, что носитель не системный.
- Фикс: блок ревалидации поднят выше `if (job.mode == DdRaw)` — теперь он общий
  для DD и ISO. Жёсткий отказ только на `isForbidden()`; «спросить» (внутренний
  диск) пропускается — GUI уже подтвердил. `checkLimits` оставлен как есть.
- `ctest` 15/15 зелёный.

### 6.5 Крупные Windows-образы (>4 ГиБ): NTFS + UEFI:NTFS (2026-10-12)
- Проблема: 25H2/26H2 содержат `sources/install.wim` 6.5–7.8 ГиБ, а FAT32 не
  держит файл больше 4 ГиБ. Прошлый прогон 25H2: FAT32-раздел не вместил
  `install.wim`, распаковка упала на пустой ISO9660-части (135 байт маркера
  README.TXT), но запись отчиталась как успешная.
- Решение (схема Rufus): для UEFI-образа Windows с install-файлом > 4 ГиБ —
  большой **NTFS**-раздел со всем содержимым + маленький **FAT (1 МиБ)** с
  загрузчиком **UEFI:NTFS** (`EFI:NTFS`-loaders + драйвер `EFI/Rufus/ntfs_x64.efi`),
  который учит прошивку UEFI читать NTFS. В GPT контент — Basic Data, загрузчик —
  ESP; в MBR контент — 0x07, настоящий ESP — 0xEF. Образы, помещающиеся в FAT32
  (24H2, install.esd 3.77 ГБ), по-прежнему идут в единый FAT32-том.
- BIOS + крупный Windows → NTFS без UEFI:NTFS, с предупреждением (загрузка BIOS
  из NTFS не гарантируется). 7z-распаковка UDF теперь **жёстко падает** при
  ошибке — иначе записывался пустой ISO9660-корень и рапортовался успех.
- Реализация: `PlannedPartition::rawImage`, ветка планировщика по флагу
  `windowsInstallExceeds4GiB` (`WriteJob`, JSON), запись `uefi-ntfs.img` из qrc
  байтами по смещению раздела (`IsoWriter`), MBR-ESP 0xEF в `buildTables`,
  чтение номера сборки из `sources/idwbinfo.txt` (25H2/26H2 без ei.cfg).
- Вендоринг: `src/resources/uefi/uefi-ntfs.img` (sha256 `72683fa1…`, из Rufus,
  GPLv3) + запись в `lufus.qrc`; в `default.nix` и AppImage добавлены
  `dosfstools`/`ntfs3g`/`exfatprogs` (mkfs.*, ntfs-3g). Тесты `tst_isomode`,
  `tst_windowsinfo` дополнены. `ctest` 15/15, `nix build` зелёный.

### 6.6 FAT32 + `install.wim` > 4 ГиБ: сплит ДО распаковки (2026-10-13)
- Симптом: запись 25H2 в режиме FAT32 падала с
  `Cannot extract the UDF image (7z failed): ERROR: E_FAIL`.
- Причина: 7z пытался извлечь `sources/install.wim` (6.12 ГиБ) **прямо в
  FAT32**-раздел, а FAT32 не принимает файл больше 4 ГиБ. Прежний «сплит после
  распаковки» до этого шага просто не доходил (а до правки планировщика падал
  ещё раньше — на `wimlib-imagex split: No space left on device` из-за
  маленького раздела).
- Решение — резать WIM **во время** распаковки (как Rufus, режим split WIM):
  - `IsoExtractor::extract()` получил параметр `FileSystemKind`;
  - при `Fat32` и пустом префиксе через `WindowsImage::inspectIso()` находится
    крупный установочный образ (`install.wim|esd` > 4 ГиБ);
  - он исключается из основной распаковки (`7z -x!<путь>`, `bsdtar --exclude`,
    фильтр записей в libarchive);
  - отдельно извлекается во временный каталог (staging-каталог выбирается по
    свободному месту — см. §6.7), там `wimlib-imagex split … 4000` режет его на
    части, и готовые
    `install.swm`/`install2.swm` кладутся в `sources/` носителя
    (`performWimSplit`). Временный каталог удаляется сам.
  - `extractWithTransforms()` больше не сплитит сам, а передаёт `fileSystem` в
    `extract()`; оба no-transform и transform пути в `IsoWriter` его передают.
- Планировщик: `windowsFat32OneVolume = windowsIso && mainFs == Fat32` — при
  **явном** FAT32 (и UEFI, и BIOS) один FAT32-том на весь диск; `windowsNtfs` —
  только когда ФС не FAT32. Схема NTFS + UEFI:NTFS остаётся для авто/не-FAT32.
- Проверено без устройства (harness на реальном `Win11_25H2.iso`): извлечены все
  файлы кроме `install.wim`, получены `install.swm` 3.89 ГиБ + `install2.swm`
  2.20 ГиБ (обе < 4 ГиБ). `ctest` 15/15, `nix build` зелёный.
- **Проверено на железе (2026-10-16, владелец):** запись **26H2** в режиме
  **GPT + UEFI + FAT32 явно** проходит штатно (сплит `install.wim` → `.swm`),
  образ загружается и устанавливается.
- `nix run .#lufus` работает **без** `nix develop`: wrapper несёт PATH с
  `7z`/`wimlib-imagex`/`reged`/`mkfs.*`. GUI проверен запуском.
- Заодно: в `IsoWriter` `sync -f` ждёт до 30 мин (не убивается по 120 с), а
  размонтирование — неленивое с откатом на lazy (лечит «грязный» NTFS-том,
  `$MFTMirr does not match $MFT`).
- Строки `.ts` переведены: `lufus_ru.ts` — 0 непереведённых (519 сообщений);
  `lufus_en.ts` — 519 сообщений, переводы пустые (английский — исходный язык).
  **Закоммичено** (c9aad34, «подготовка к версии 1.0.1»).

### 6.7 Промежуточный каталог для сплита WIM: выбор по свободному месту (2026-10-13)
- Симптом: запись Windows 11 25H2/26H2 (FAT32, `install.wim` > 4 ГиБ) падала с
  `Failed to extract sources/install.wim … errno=28` (нет места) при запуске из
  AppImage.
- Причина: `performWimSplit` извлекал полный install.wim (6–8 ГиБ) в
  `QTemporaryDir` по умолчанию, т.е. `QDir::tempPath()` = `/tmp`. На большинстве
  дистрибутивов `/tmp` — tmpfs размером ~половина RAM, куда многогигабайтный
  образ не влезает. Воркер под `pkexec` получает только `PATH` (`RootAuthority`),
  `TMPDIR` не пробрасывается — стадия всегда шла в `/tmp` системы.
- Фикс: `selectStagingParent()` (`IsoExtractor.cpp`) выбирает каталог по
  фактически свободному месту через `QStorageInfo::bytesAvailable`: каталог
  исходного ISO → `/var/tmp` → `$TMPDIR` → `$HOME`; FAT32/vfat-кандидаты
  отбрасываются (файл >4 ГиБ туда не записать). Нужно `installImageSize` + запас
  512 МиБ; при нехватке — понятная ошибка с объёмом (вместо сырого `errno=28`).
  Размер WIM проброшен из `WindowsImage::inspectIso` (`extract()` →
  `performWimSplit`). Заодно `.ts` догнан до кода (см. §6.6). `ctest` 15/15.
  **Закоммичено** (c9aad34).

### 6.8 Полировка UI: вынос настроек в отдельную кнопку (2026-10-13)
- Убрана маленькая кнопка-стрелка («Other boot options») справа от
  ISO/DD-переключателя: её пункты `m_actBootIso`/`m_actBootDd` дублировали сам
  комбобокс, а остальное меню (тема/язык/журнал) было спрятано неочевидно.
- Тема, язык, «Clear log» и «Show full log...» перенесены в отдельную кнопку
  **«Настройки»/«Settings»** с иконкой-шестерёнкой в нижней строке, рядом с
  About. Созданы `src/resources/icons/gear.svg` (16×16, запись в `lufus.qrc`) и
  член `m_settingsButton` (замена `m_alternativesButton`); в `MainWindow.h`
  удалены `m_actBootIso`/`m_actBootDd`.
- `lupdate -no-obsolete` по обоим `.ts`: строка «Other boot options» стала
  obsolete и удалена, добавлены «Settings» и «Theme, language and log settings»
  (+16 сообщений фазы 6.6, которые в `.ts` ещё не были). `lufus_ru.ts` — 519,
  0 непереведённых; `lufus_en.ts` — 519, пустые. `ctest` 15/15.
  **Закоммичено** (c9aad34).

### 6.9 Дубль проверки битых блоков и паритет AppImage по утилитам (2026-10-13)
- Убрано дублирование «проверить носитель на битые блоки»: осталась кнопка-щит
  **над** списком устройств (`DeviceSelector::m_badBlocksButton`); пункт
  `m_actBadBlocks` в нижнем меню «Additional actions» (`MainWindow.cpp`) удалён
  вместе с разделителем и `connect`. В меню остался только «Show internal
  disks».
- `lupdate -no-obsolete`: строка «Check device for bad blocks...» (с многоточием,
  в меню) стала obsolete и удалена. Кнопка-щит и диалог используют «Check device
  for bad blocks» (без многоточия) — сохранились. Итог: **518** сообщений в обоих
  `.ts` (ru — 0 непереведённых, en — пустые). `ctest` 15/15.
- **AppImage: паритет с nix-сборкой по внешним утилитам.** Раньше в AppDir
  тащились только `wimlib-imagex`, `reged`, `mkntfs`, `ntfs-3g`; на обычных
  дистрибутивах не работали распаковка UDF, форматирование ФС и BIOS-загрузка
  Linux Live. Теперь:
  - `Dockerfile.appimage` — добавлены `p7zip-full` (7z), `libarchive-tools`
    (bsdtar), `dosfstools` (mkfs.vfat), `e2fsprogs` (mkfs.ext4/ext2),
    `exfatprogs` (mkfs.exfat), `syslinux` + `syslinux-common`, `mtools`,
    `grub-common` + `grub-pc-bin`.
  - `scripts/build-appimage.sh` — `bundle_tool` вызывается для `7z`, `bsdtar`,
    `mkfs.vfat/ntfs/mkntfs/ext4/ext2/exfat`, `ntfs-3g`, `syslinux`, `mcopy`,
    `mattrib`, `mmove`; предупреждение об отсутствии утилиты обобщено (было
    только про Windows).
  - Модули syslinux (`*.c32`) копируются в `usr/share/syslinux` (SyslinuxTool
    ищет их в `<bindir>/../share/syslinux`; проверяет наличие `ldlinux.c32`).
    Ubuntu-`syslinux` — **mtools-вариант**: ldlinux.sys/ldlinux.c32 вкомпонованы
    в бинарь, но он сам вызывает `mcopy`/`mattrib`/`mmove`, поэтому mtools обязателен
    в AppImage (на NixOS используют нативный вариант, mtools не нужен).
  - GRUB BIOS: модули `i386-pc` → `usr/share/lufus/grub/i386-pc` (под `usr/share`,
    т.к. `usr/lib` linuxdeploy обходит рекурсивно и принял бы `.mod` за
    библиотеки). Ubuntu-обёртка `grub-install` (2.06) — **скомпилированный ELF**,
    модули берёт из `--directory` (проверено по исходникам 2.06: `--directory`/`-d`
    переопределяет `grub_install_source_directory`; mkimage/bios-setup вкомпонованы
    в бинарь, внешних exec нет). Поэтому настоящий бинарь кладётся в
    `usr/bin/grub-install.real` (linuxdeploy проставит ему RPATH `$ORIGIN/../lib`),
    а `usr/bin/grub-install` — обёртка `exec .../grub-install.real
    --directory=<AppDir>/usr/share/lufus/grub/i386-pc "$@"`. Дополнительно
    бандлится `grub-mkimage` (нужен `GrubTool::isAvailable`).
- linuxdeploy обрабатывает **все** ELF в `usr/bin` (RPATH `$ORIGIN/../lib`) и
  рекурсивно в `usr/lib` — так `bundle_tool`-утилиты и `grub-install.real`
  получают корректный RPATH без правок `GrubTool`.
- Проверить сборкой (у агента нет доступа к docker): `scripts/build-appimage.sh
  --docker`, затем запуск AppImage на Ubuntu 22.04 с проверкой 7z/bsdtar/mkfs.*/
  syslinux/grub. **Закоммичено** (c9aad34).
- **mtools обязателен для Ubuntu-`syslinux`.** Разбор исходников показал, что
  Ubuntu-сборка `syslinux` — это **mtools-вариант** (`mtools/syslinux.c`):
  `ldlinux.sys`/`ldlinux.c32` вкомпонованы в бинарь, но установщик вызывает
  внешние `mcopy`/`mattrib`/`mmove` (через `/bin/sh -c`), а ФС разбирает через
  libfat. На NixOS — нативный вариант, mtools не нужен. Поэтому в Dockerfile
  добавлен `mtools`, а `build-appimage.sh` бандлит `mcopy`/`mattrib`/`mmove`
  (три симлинка на мультиколл-бинарь `mtools`, диспетчеризация по `argv[0]`).
  `move_file` вызывается, т.к. SyslinuxTool всегда передаёт `--directory`;
  целевой каталог (`boot/syslinux`) к этому моменту уже создан
  `installModules` (mkpath в `stage()` идёт до `installBootSector`).

### 6.10 Переключатель «показать системные диски» в строку выбора устройства (2026-10-13)
- Кнопка-переключатель «показать системные диски» перенесена из нижнего меню
  «Additional actions» (`m_extendedButton`/`m_actInternal`) наверх — в строку
  выбора носителя, рядом с комбобоксом. Меню «Additional actions» стало пустым и
  **удалено целиком** (`m_extendedButton`, `extendedMenu`, `m_actInternal`).
- Новая кнопка — `DeviceSelector::m_internalButton` (checkable `QToolButton`,
  иконка `icons/hard-drive.svg`, tooltip «Show internal disks»), стоит после
  кнопки «Show all disks» (`m_menuButton`) и перед щитом проверки битых блоков.
  `DeviceSelector` получил `includeInternal()`/`setIncludeInternal(bool)` и сигнал
  `includeInternalToggled(bool)`; `MainWindow` подписан на него (ставит
  `m_includeInternal` и перезапрашивает список).
- Иконка `hard-drive.svg` (16×16, серая) добавлена в `lufus.qrc`; в QSS (обе
  темы) добавлено `QToolButton:checked` (подсветка активного состояния).
- `lupdate -no-obsolete`: удалены 3 obsolete-строки («Additional actions», старая
  MainWindow-версия «Show internal disks» и её длинная подсказка), добавлена
  строка «Show internal disks» в контексте `lufsus::DeviceSelector` (перевод ru
  подхватился эвристикой). Итог: **516** сообщений в обоих `.ts` (ru — 0
  непереведённых, en — пустые). `ctest` 15/15. **Закоммичено** (c9aad34).

### 6.11 Кнопка-меню «Show all disks» заменена кнопкой «Refresh list» (2026-10-13)
- Кнопка `m_menuButton` (стрелка вниз, «Show all disks») дублировала выпадающий
  список устройств: она открывала меню с тем же перечнем дисков плюс «Refresh
  list». Удалена целиком вместе с `rebuildMenu()`.
- Вместо неё — отдельная заметная `DeviceSelector::m_refreshButton` (иконка
  `icons/refresh.svg`, tooltip «Refresh list»), эмитит `refreshRequested()`
  (тот же сигнал, что раньше приходил из пункта меню). Порядок в строке:
  `[Device:] [комбобокс] [refresh] [внутренние диски] [щит битых блоков]`.
- Новая иконка `refresh.svg` (16×16, круговая стрелка) в `lufus.qrc`; в
  `DeviceSelector.cpp` убраны ставшие ненужными `#include <QAction>`/`<QMenu>`.
- `lupdate -no-obsolete`: удалены 3 obsolete-строки («Show all disks», «Write
  image to this device», «Writing to this device is forbidden: %1»), новых нет —
  «Refresh list» уже была в контексте `DeviceSelector` (ru «Обновить список»).
  Итог: **513** сообщений в обоих `.ts` (ru — 0 непереведённых, en — пустые).
  `ctest` 15/15, `nix build .#lufus` зелёный. **Закоммичено** (c9aad34).

### 6.12 Иконки не отображались: не хватало SVG-плагина образа Qt (2026-10-13)
- Симптом: кнопки рядом со списком накопителей «будто без иконок» — на деле
  **все** SVG-иконки приложения (`gear`, `refresh`, `hard-drive`, `shield-check`,
  `usb-drive`, стрелки) рисовались пустыми.
- Причина: `QIcon(":/icons/*.svg")` требует imageformat-плагин Qt
  `imageformats/libqsvg.so`, а он лежит в модуле **qtsvg**, которого нигде не
  было: `default.nix` — только `qt6.qtbase`; devShell — `qt6.qtbase`/`qt6.qttools`;
  образ AppImage (`packaging/docker/Dockerfile.appimage`) ставил `qt6-base-dev`
  без `libqt6svg6`. Каталог плагинов qtbase (`qmake6 -query
  QT_INSTALL_PLUGINS`) содержит только gif/ico/jpeg — без svg. Qt резолвит
  imageformat-плагины из `QT_PLUGIN_PATH` (в nix-обёртке `.lufus-wrapped_` там
  были только пути qtbase, не qtsvg), поэтому иконки молча не грузились.
- Диагностика (пробы в devShell, Qt6-линковка): `QImageReader::
  supportedImageFormats()` без svg (`rc=1`); с `QT_PLUGIN_PATH=<qtsvg>/lib/
  qt-6/plugins` — svg есть (`rc=0`). `QIcon(...).pixmap(16,16)` даёт 16×16
  при devshell-окружении и пустой `QPixmap` при пустом `QT_PLUGIN_PATH`.
- Фикс: `qt6.qtsvg` добавлен в `buildInputs` `default.nix` (wrapQtAppsHook
  сам дописывает `<qtsvg>/lib/qt-6/plugins` в `QT_PLUGIN_PATH` обёртки) и в
  devShell `flake.nix` (+ `export QT_PLUGIN_PATH=...` в `shellHook`, т.к. devShell
  не оборачивается wrapQtAppsHook). В Dockerfile — `libqt6svg6` (Ubuntu jammy
  кладёт туда `imageformats/libqsvg.so` и `iconengines/libqsvgicon.so`),
  linuxdeploy-plugin-qt упакует плагин в AppImage (`AppRun` уже задаёт
  `QT_PLUGIN_PATH=usr/plugins`). Линковать `Qt6::Svg` не нужно — плагин
  подхватывается в рантайме.
- Проверено: `nix build .#lufus` — в `QT_PLUGIN_PATH` появился
  `<qtsvg>/lib/qt-6/plugins`, qtsvg в замыкании; проба иконки зелёная (16×16);
  `ctest` 15/15. **Закоммичено** (c9aad34).

### 6.13 Linux Live BIOS/MBR: «isolinux.bin missing or corrupt» (2026-10-13)
- Симптом: после записи Linux Mint (MBR + BIOS) виртуалка не находит загрузочный
  раздел, BIOS печатает `isolinux.bin missing or corrupt`.
- Причина: `IsoWriter::buildTables` для BIOS копировала **гибридный MBR образа**
  (первые 440 байт ISO — `isohdpfx.bin`). Это код isolinux, рассчитанный на
  ISO9660-раскладку: он ищет `isolinux.bin` по «boot info table» (LBA+контрольная
  сумма, вписанные mkisofs). После распаковки на FAT32 таблица указывает в пустоту
  → именно эта строка (проверено `strings isohdpfx.bin`). Раньше проверка BIOS
  Syslinux на железе не проводилась — баг жил с самого начала (исправлен и
  проверен, см. §6.14).
- Решение: для BIOS-цели в LBA0 пишется **цепной MBR из поставки syslinux** —
  `mbr.bin` (схема MBR) или `gptmbr.bin` (GPT). Он передаёт управление VBR
  активного раздела, который ставит `syslinux --install`. Гибридный MBR образа
  используется только как fallback (не-Linux / Syslinux недоступен).
- Код: `SyslinuxTool::mbrBootstrap(bool gpt)` (читает `mbr.bin`/`gptmbr.bin` из
  share-каталога syslinux, 440 байт); `IsoWriter::buildTables(..., bool
  syslinuxBios = false)`; в `run()` флаг = `target==Bios && isLive && bootloader
  ∈ {syslinux, isolinux}`. `#include "core/SyslinuxTool.h"` в `IsoWriter.cpp`.
- AppImage: `build-appimage.sh` дополнительно копирует `mbr.bin`/`gptmbr.bin` в
  `usr/share/syslinux` (на Ubuntu они в `modules/bios`).
- Тест `tst_isomode::biosLinuxLiveWritesSyslinuxChainMbr` (MBR и GPT): LBA0 ==
  `mbrBootstrap()`, 0x55AA, активный раздел, и гибридный MBR туда **не** попадает.
- Проверено: `ctest` 15/15, `nix build .#lufus` зелёный. **Не закоммичено.**
- Замечание: цветной GRUB-only Live (Fedora) в BIOS по-прежнему не проверен —
  для него цепной MBR syslinux не пишется (bootloader `grub`), MBR ставит сам
  `grub-install`. См. §9.

### 6.14 Linux Live BIOS: «No configuration file found» (2026-10-13)
- Симптом (после фикса §6.13): цепной MBR грузится, Syslinux стартует, но печатает
  `syslinux: No configuration file found` и не показывает меню.
- Причина: `syslinux --install` устанавливает **SYSLINUX**, а он ищет конфиг под
  именем `syslinux.cfg` (в EFI-режимах — `syslx64.cfg`/`syslia32.cfg`; на
  syslinux 4.00+ ещё `extlinux.conf`). Имя `isolinux.cfg` принадлежит **ISOLINUX**
  и SYSLINUX его не читает. Mint кладёт `isolinux/isolinux.cfg` → конфиг «теряется».
  (Подтверждено в сгенерированном `ldlinux.sys`: внутри сидят каталог установки
  `/isolinux` и суффикс `.cfg`; вики Syslinux: «SYSLINUX defaults to searching for
  the configuration file in the installed directory».)
- Решение: `SyslinuxTool::ensureConfig(mountPoint, directory, log)` — если
  `<dir>/syslinux.cfg` нет, а `<dir>/isolinux.cfg` есть, копирует последний в
  `syslinux.cfg`. Существующий `syslinux.cfg` не трогает; при отсутствии обоих —
  не ошибка (журнал-предупреждение). Вызывается из `BootloaderInstaller::stage()`
  сразу после `installModules()`, т.е. при **смонтированном** разделе и **после**
  `BootConfigPatcher` — копия наследует пропатченную метку/persistence.
- Тест `tst_isomode::syslinuxConfigDerivedFromIsolinux`: создание копии,
  идемпотентность (готовый `syslinux.cfg` не перезаписывается), пустой каталог,
  отказ на небезопасном пути. Не требует бинаря syslinux.
- Проверено: `ctest` 15/15, `nix build .#lufus` зелёный. **Не закоммичено.**
- **Проверено на железе:** владелец записал Linux Mint в ISO-режиме (MBR + BIOS) —
  загрузочное меню Syslinux появляется (2026-10-13).
- Переводы: 3 новых сообщения `lufsus::SyslinuxTool` («No syslinux/isolinux config
  found…», «Created syslinux.cfg…», «Failed to create syslinux.cfg…») в `.ts` ещё
  не внесены — English fallback (как и в прошлых правках). `.ts` = 513 сообщений.

### 6.15 Отказ от AppImage в пользу `.deb` (2026-10-14)
- Решение владельца: `.deb` проверен на железе и работает, канал распространения
  переключён с AppImage на `.deb`.
- Удалено: `scripts/build-appimage.sh`, `scripts/build-appimage-portable.sh`,
  `packaging/appimage/` (AppRun + устаревший `org.lufus.Lufus.policy`),
  `docs/appimage.md`, `docs/appimage_en.md`.
- `CMakeLists.txt`: убрана опция `LUFUS_INSTALL_APPRUN` и install-блок AppRun;
  комментарий у `LUFUS_APP_NAME` почищен от упоминания AppRun.
- `packaging/desktop/lufus.desktop.in`: убрана строка `X-AppImage-Version`.
- `src/core/RootAuthority.cpp`: удалена AppImage-ветка (`APPIMAGE` /
  `APPIMAGE_EXTRACT_AND_RUN` / обход FUSE) — воркер всегда запускается через
  `applicationPath()`, что совпадает с `exec.path` polkit-политики.
- `.gitignore`: убраны `build-appimage/` и `*.AppImage` (две группы).
  `.dockerignore`: переписан под deb-сборщик (исключены `build-deb/`, `*.deb`).
- Документация (ru+en): README, `docs/usage`, `docs/architecture` — секция
  AppImage заменена на сборку `.deb` (`scripts/build-deb.sh`); обновлена
  структура репозитория и таблица troubleshooting.
- `packaging/docker/Dockerfile.appimage` **сохранён** (на случай возврата), но
  больше нигде не используется.
- Проверка: `ctest` 15/15, `nix build .#lufus` зелёный. **Не закоммичено.**

### 6.16 Встроенная загрузка Windows- и UEFI Shell-образов (2026-10-15)
- Решение владельца: добавить загрузку ISO прямо в приложение (аналог кнопки
  Download в Rufus, механизм — как у Fido). Охват: **Windows 11/10** (официальные
  ISO Microsoft) + **UEFI Shell 2.2/2.0** (с GitHub `pbatard/UEFI-Shell`).
  Linux-дистрибутивы НЕ качаются (Rufus их тоже не качает).
- Точка входа — отдельная **текстовая кнопка «Загрузить»/«Download»** рядом с
  `SELECT` (`MainWindow::m_downloadButton`, `QPushButton` с иконкой
  `icons/download.svg` и подписью), доступна только в ISO-режиме. После загрузки
  образ **автоматически подставляется** в окно (`applySelectedImage`).
- Правка 2026-10-15: сначала кнопка была иконкой-`QToolButton` (16×16, stroke
  `#4a4a4a`, без рамки) — визуально терялась на тёмном фоне рядом с ярким `SELECT`,
  владелец «не видел» её. Заменена на `QPushButton` с текстом (рамка темы QSS
  делает её явной). lupdate: 545 сообщений (ru — 0 unfinished, en — source).
- Новый модуль `src/core/download/`:
  - `WindowsIsoCatalog` — зашитый каталог (as Fido v1.71): Win11 `26H2`
    Home/Pro/Edu `[3813,3816]` (+ China-варианты `[3814,3817]/[3815,3818]`),
    Win10 `22H2 v1` `2618` (+ China `2378`); UEFI Shell 2.2/2.0. Строит URL
    цепочки, парсит SKU/ссылки/ov-df/архитектуры.
  - `WindowsIsoService` — async-цепочка: locale-check → `vlscppe` tags →
    `ov-df/mdt.js` (w, rticks) → `ov-df` ответ → `getskuinformationbyproductedition`
    → `GetProductDownloadLinksBySku` (Referer на страницу Windows). Отдельная
    сессия/guid на каждый productEditionId, языки сливаются. UEFI Shell — без
    сессий (языки локальны, ссылка из `Version.xml`).
  - `HttpClient` (абстракция) + `QNetworkHttpClient` (реальная сеть на `QNetworkAccessManager`).
  - `FileDownloader` — скачивание с прогрессом/отменой, `.part` + rename.
- UI: `DownloadDialog` — мастер Версия→Выпуск→Издание→Язык→Архитектура→Download,
  прогресс-бар, save-диалог.
- CMake: `Qt6::Network` (компонент уже в `qtbase`, новых пакетов не нужно) и новые
  исходники. `lufus.qrc` — добавлена `icons/download.svg`.
- Тест `tests/tst_windowsisodownload.cpp` (фейковый `HttpClient`): каталог, URL,
  парсеры SKU/ссылок/ov-df/UEFI-архитектур, обнаружение бана (`Errors[0].Type==9`
  → `715-123130`), end-to-end Windows- и UEFI Shell-цепочки. Итог: **16/16** наборов.
- **Проверено на железе (2026-10-16):** загрузка Windows ISO работает (владелец).
  UEFI Shell 2.0 — тоже (скачан, ~1.8 МБ).
- i18n: `lupdate -no-obsolete` — 545 сообщений; `lufus_ru.ts` переведён (0
  unfinished, +31 новых строк), `lufus_en.ts` — пустые (source-язык).
- Документация (ru+en): README, `docs/usage`, `docs/architecture` — раздел
  «Загрузка образов из интернета».
- Проверка: `ctest` 16/16, `nix build .#lufus` зелёный. **Не закоммичено.**
- Риски: Microsoft может изменить API/забанить IP по IP; каталог ID требует
  ручного обновления при новых релизах; проверки User-Agent.

### 6.17 Режим «Non bootable» (форматирование без образа) (2026-10-16)
- План: `docs/plans/non-bootable.md` (согласован 2026-10-15, закоммичен в
  `27ce4d5`; там же — итог реализации).
- Третий пункт комбо «Boot selection» рядом с ISO/DD — форматирование носителя
  без образа и загрузчика (как Rufus Non bootable).
- **Ядро:** `WriteMode::Format` (`Types.h`), `writeModeName` → «Non bootable»
  (`Types.cpp`). JSON-ключ `"format"` (`Job.cpp`); `fromJson` для `Format` не
  требует `imagePath` (при заданном imageSize/трансформациях — по-прежнему
  ошибки). Сообщения о недопустимости transforms/persistence обобщены на
  «only supported in ISO mode» (было «not supported in DD mode»).
- **Раскладка:** новый `IsoLayoutPlanner::planFormat(scheme, mainFs,
  clusterSize, diskBytes, volumeLabel)` — один раздел на весь диск (выравнивание
  1 МиБ; GPT минус `kBackupSectors`), без ESP. `target` жёстко **UEFI**, чтобы
  `buildTables` не вписал гибридный/цепной MBR. Метка режется по
  `fileSystemOption(kind).maxLabelLength` (FAT32 11, NTFS/exFAT 32 — не хардкод 11).
- **Запись:** `IsoWriter::runFormat(job, progress, cancel)` — unmount →
  `wipeDiskStart` → `buildTables(layout, /*imagePath=*/QString(), …, false)` →
  запись primary/backup → `rereadPartitionTable` → `FilesystemFormatter::run`.
  MBR пишется без boot-code и без активного раздела; ext4 отклоняется с понятным
  сообщением. Проценты держатся в analysing/unmounting/partition_table/filesystem,
  чтобы UI не рисовал этапы копирования.
- **FAT32 64 КБ (Nintendo Switch):** верхняя граница кластера поднята с 32 КБ до
  64 КБ (`FilesystemFormatter::maxClusterSize`, тест `formatCommandsMatchFileSystem`
  → `mkfs.vfat -F 32 -s 128`). Если носитель так мал, что при выбранном кластере
  выходит <65525 кластеров, `runFormat` пишет понятное предупреждение (строка
  `lufsus::IsoWriter`) вместо сырого отказа mkfs. ISO-кламп FAT32 до 4096
  (`IsoWriter.cpp`, путь распаковки) не трогали — он не влияет на Non bootable.
- **Воркер:** `main.cpp` — в ревалидации `needsImage = mode != Format`;
  format-ветка рядом с ISO использует общий прогресс-эмиттер. **Ветку в
  `WriteWorker` не добавляли** — это мёртвый код (нигде не инстанцируется).
- **UI:** `BootMode::Format`; третий пункт в `buildUi`/`retranslateUi`;
  `currentMode()`; `onBootModeChanged` (лог, подпись «Format only», download и
  SELECT off, `setActive(formatMode || !imagePath.isEmpty())`, чтобы разметка/ФС/метка
  были активны без образа); `applyStartButtonState` (START без образа);
  `onStartClicked` (лог «Starting formatting of %1», без Windows-диалога);
  `currentJob` (`persistenceBytes=0`); `updatePersistenceSupport` (сообщение для
  формата); `reportCompatibility` только для ISO. В `ImageOptionsPanel` —
  `setFormatMode`: target выключен, из списка ФС убран ext4 (при уходе из режима
  возвращается).
- **Тесты:** `tst_core` (`writeModeName`, `formatJobRoundTrip`,
  `formatJobSerializesModeKey`); `tst_isomode` (`planFormatOnePartitionWholeDisk`,
  `planFormatLabelRespectsFileSystem`, `formatTablesHaveNoBootCode`). Итог:
  **16/16** наборов, `nix build .#lufus` зелёный.
- i18n: `lupdate -no-obsolete` — **560** сообщений (ru — 0 unfinished, +17 новых;
  en — пустые). Документация (ru+en): README, `docs/usage`, `docs/architecture`,
  план. **Не закоммичено.**
- Ограничения: на железе не проверялось; exFAT-метка в проекте ограничена 32
  символами (`fileSystemOption`), хотя в FAT32 — 11 (не трогали).

### 6.18 Контрольные суммы образа и верификация после ISO-записи (2026-10-16)
- Владелец выбрал первые быстрые победы паритета (§8.1): **#1 контрольные суммы**
  и **#6 verify после ISO-записи**; плюс — таблица статуса функций в README.
- **#1 ядро:** `src/core/ImageChecksum.{h,cpp}` — `enum class ChecksumAlgorithm
  {Md5,Sha1,Sha256}`; `compute(path, ProgressFn, CancelFn)` читает файл блоками
  4 МиБ за **один проход**, считая три `QCryptographicHash` одновременно
  (память не растёт, поддерживается отмена). `Result{ok,cancelled,error,bytes,
  md5,sha1,sha256}`; хелперы `digest`, `algorithmName`, `algorithmForHexLength`
  (32→Md5, 40→Sha1, 64→Sha256 — для авто-сверки с эталоном).
- **#1 UI:** `src/ui/ChecksumDialog.{h,cpp}` — `QFutureWatcher` +
  `QtConcurrent::run`, прогресс через `QMetaObject::invokeMethod`; поля MD5/SHA-1/
  SHA-256 с кнопками Copy и поле «Эталон» (подбор алгоритма по длине, статус
  «%1 совпадает/не совпадает»). Кнопка `MainWindow::m_checksumButton` (иконка
  `:/icons/checksum.svg`) в строке выбора образа рядом с `SELECT`, активна только
  при выбранном образе и не в Non bootable; слот `showChecksums()`.
  Ресурс `src/resources/icons/checksum.svg` добавлен в `src/resources/lufus.qrc`.
- **#6 ядро:** `src/core/WriteVerifier.{h,cpp}` — `Region{offset,data,label}`,
  `FilesystemProbe{offset,kind,label}`, `Result{ok,cancelled,mismatch,
  bytesVerified,error}`; `verify()` перечитывает записанное и сравнивает;
  `matchesFilesystemSignature()` проверяет сигнатуры ФС: FAT32 — `mid(0x52,5)`,
  NTFS — `mid(3,4)`, exFAT — `mid(3,5)`, ext4 — магия `0x53EF` по `0x438`
  (поэтому `kProbeBytes = 2048`, а не 512).
- **#6 интеграция:** `IsoWriter::Result` получил `bool verified` и
  `quint64 bytesVerified`. В `IsoWriter.cpp` — helper `verifyWritten()` (анонимный
  namespace), сбор `verifyRegions`/`verifyProbes` в `run()` (таблицы разделов,
  backup GPT, образ UEFI:NTFS, пробы ФС разделов) и `runFormat()` (таблицы +
  проба раздела), вызов перед `step(100)`. В ISO-режиме байтовое сравнение
  контента невозможно (он распаковывается) — поэтому verify = обратное чтение
  **собственных raw-регионов** + проверка сигнатур ФС разделов. В DD — по-прежнему
  `RawWriter` (полная побайтовая сверка).
- **Прогресс:** verify занимает 97–99% (`97 + done*2/total`), стадия
  «Verifying written data…», финал «Verification passed: %1 bytes».
- **Тесты:** `tests/tst_checksum.cpp` (эталонные векторы пустой/«abc», отсутствующий
  файл, отмена, прогресс, хелперы); `tst_isomode` — `verifyRegionsDetectMismatch`,
  `verifyFilesystemSignatureProbe`. Новые цели/исходники в `CMakeLists.txt` и
  `tests/CMakeLists.txt` (`WriteVerifier.cpp` в `LUFUS_CORE_SOURCES`, target
  `tst_checksum`). Итог: **17/17** наборов, `nix build .#lufus` зелёный.
- i18n: `lupdate -no-obsolete` — **591** сообщение (+31 новых);
  `lufus_ru.ts` заполнен (0 unfinished; скрипт `/tmp/opencode/fill_ts.py`),
  `lufus_en.ts` пустые (source).
- Документация (ru+en): README (раздел **Статус возможностей»/«Feature Status»**
  с легендой ✅/🟡/—), `docs/usage` (разделы «Контрольные суммы образа» и
  «Проверка после записи»), `docs/architecture` (модули `ImageChecksum`,
  `WriteVerifier`, `ChecksumDialog`, тест `tst_checksum`).
- Тесты: `ctest` **17/17**. **Не закоммичено.**
- **Проверено на железе (2026-10-16, владелец):** контрольные суммы считаются
  (счёт MD5/SHA-1/SHA-256 в GUI работает).
- **Фикс видимости verify (2026-10-16):** результат проверки после записи не
  попадал в журнал. Причина: `IsoWriter::Result::log` (строка «Verification
  passed: N bytes») нигде не выводился, а в ISO-ветке `src/main.cpp` флаг
  `verified` был захардкожен `false` (поле в UI не используется, поэтому
  заметно не было). Исправлено: `main.cpp` шлёт каждую строку `result.log`
  отдельным `log`-событием (`RootAuthority` уже транслирует его в `logMessage`
  → журнал GUI), а `verified` пробрасывается как `result.verified`.
- **Проверено на железе (2026-10-16, владелец):** в журнале после записи
  появляется строка `INFO Verification passed: 38400 bytes` (обратное чтение
  собственных регионов + сигнатуры ФС прошло). Ряд «Верификация после ISO-записи»
  переведён в ✅ в README (ru/en).
- Ограничения: verify в ISO-режиме не побайтовый (см. выше);
  `ChecksumDialog` считает суммы выбранного образа, не содержимого записанного
  носителя.

## 7. Linux Live (single-volume, Syslinux BIOS, persistence)

Статус: **завершено по коду**, тесты зелёные; Mint в ISO-режиме проверен на
железе (в т.ч. загрузка **BIOS + MBR**: Syslinux MBR + `syslinux.cfg`, 2026-10-13).
Для GRUB-only Live (Fedora) BIOS-загрузка через GRUB **реализована**
(`grub-install --target=i386-pc`, модули `boot/grub2/i386-pc`,
`GrubTool::installBios`), но **на железе не проверялась** — для таких образов
надёжнее DD (решение владельца).

- **Single-volume:** для Linux Live в UEFI создаётся **один FAT32-том**
  (`isEsp=true`, `wholeContent=true`), весь контент (EFI/ + LiveOS/ + squashfs +
  casper/) на одном разделе; тип GPT — Basic Data, ФС принудительно FAT32.
  Иначе GRUB/isolinux не находили LiveOS на другом разделе (dracut emergency).
  `IsoImage::detectLive()`, `IsoLayoutPlanner::plan(..., linuxIso)`.
- **BIOS-загрузка (Syslinux):** `IsoImage::detectLive()` →
  `LiveImageInfo{isLive, distroId, bootloader}`; `SyslinuxTool`
  (`syslinux --install --force --directory`, модули `.c32` из
  `share/syslinux` nixpkgs 6.04); `BootloaderInstaller` (staging в корень,
  `installBootSector` после демонтирования); токен `CDLABEL` патчится только при
  несовпадении меток; без `syslinux` в PATH — предупреждение, запись продолжается.
  Тест `tst_syslinux` (в `nix build` нет `mkfs.vfat` → QSKIP, в devShell полный).
- **Persistence (Ubuntu/Debian/Mint):** `Persistence::createStore()` — файл
  `casper-rw` (ext4, fallback ext2) в корне FAT32; предел FAT32 — 4 ГиБ минус
  64 МиБ; `Job::persistenceBytes` (+JSON, запрет в DD); `BootConfigPatcher::patch`
  дописывает `persistent` перед хвостовым `---` (идемпотентно); `IsoLayoutPlanner`
  резервирует место; `IsoWriter` создаёт/чистит файл; `PersistencePanel` (1…4032
  МиБ, шаг 256, только для casper, отключён в DD). `default.nix` — `e2fsprogs`.
  Тест `tst_persistence`.
- **GRUB BIOS:** `grub-install --target=i386-pc` (см. риски — `installBios`
  передаёт путь раздела, возможно нужен весь диск; на железе не проверено).

## 8. Осталось проверить / доработать

- [x] Журнал ошибок и crash dump (`ErrorLog`, `LogDock`, `--log-dir`,
  `lufus-*.log`, `lufus-worker-*.log`, `lufus-crash-*.log`, backtrace).
- [x] `--help` (`buildHelpText`) и man-страница (`docs/lufus.1.in`).
- [x] Полный перевод `.ts` (513 сообщений, включая Windows-контексты).
- [x] Уборка мёртвого кода (2026-10-10): удалены неиспользуемые объявления
  (`MainWindow::buildThemeMenu`/`startWrite`, `WimTool::extractAll`, `struct
  WindowsEdition`) и поля (`SysfsProbe::rotational`, `Options::procRoot`,
  `BlockChecker::Options::maxReportedBlocks`, `BootloaderInstaller::Input::persistence`,
  `ProgressPanel::m_finishedSuccess`, `Persistence::Result::filePath`,
  `IsoImageInfo::{systemId,publisher,applicationId,creationDate}`,
  `LiveImageInfo::syslinuxVersion`), `IsoImage::detectLinuxLive`,
  `parseSyslinuxVersion`. `IsoLayout::describe()` оставлен (используется в
  `tst_isomode.cpp`). 15 файлов, −119 строк; `ctest` 15/15, `nix build` зелёный.
  **Закоммичено** (c9aad34).
- [x] Пустой носитель → корректная разметка MBR/GPT (2026-10-08).
- [x] Windows: установка, аппаратные проверки, локальная учётка (2026-10-08).
- [x] Legacy BIOS boot **Syslinux** (Mint, MBR + BIOS) — проверено владельцем
  2026-10-13. GRUB BIOS (Fedora) — всё ещё не проверен.
- [x] DD-режим: `.img`/`.dd` + побайтовая верификация (**проверено владельцем,
  2026-10-10**).
- [x] Проверка битых блоков — прогон на исправном носителе (2026-10-16,
  владелец): битых секторов не найдено. Заведомо «убитая» флешка — не проверялась.
- [ ] Разные ФС (FAT32/NTFS/exFAT/ext4) запись+чтение; размеры кластеров
  (авто/ручной) → корректность mkfs.
- [ ] Реальный persistence-сеанс (Ubuntu/Debian/Mint) на железе.
- [ ] Режим «Non bootable»: форматирование FAT32/NTFS/exFAT, чтение носителя
  Windows/Linux (на железе не проверялось).
- [x] `.deb`: сборка в контейнере Ubuntu 22.04 (`scripts/build-deb.sh`) —
  проверен владельцем на железе (**2026-10-14**). AppImage снят с поддержки
  (2026-10-13, см. §6.15). Категории `.desktop` — `System;Filesystem;`.
- [ ] Автообновление (проверка версии на GitLab).

### 8.1 Кандидаты функций Rufus (обсуждается, 2026-10-16)

Инвентаризация паритета с Rufus и список переносимого. Статус — **не
согласовано**, только как задел; по коду ничего не проверялось.

Уже паритет: ISO/DD/Non-bootable, MBR/GPT, BIOS/UEFI, FAT32/NTFS/exFAT (+64 КБ),
кластер/метка, проверка битых блоков (разрушающая), verify в DD, Windows
UX/unattend, UEFI:NTFS для >4 ГиБ, Linux persistence (casper), загрузка
Windows/UEFI Shell, журнал + Save log, темы/i18n, `.deb`/nix.

Отсутствует в коде (проверено grep’ом): FreeDOS, Windows To
Go, autorun-иконки, полное форматирование, автообновление, persistence кроме
casper. **Реализовано** (см. §6.18): контрольные суммы (#1), verify в ISO-режиме
(#6).

**Низкая сложность (быстрые победы).** Рекомендуемый порядок: 2 → 3 → 4.
1. ~~Контрольные суммы образа (MD5/SHA-1/SHA-256)~~ — **сделано (§6.18).**
2. Автопроверка обновлений — запрос к GitLab releases API, ненавязчивое
   уведомление (уже висит в §8).
3. Расширенная метка + иконка тома (`autorun.inf` + `.ico`) — аналог Rufus
   «Create extended label and icon files».
4. Быстрое vs полное форматирование в Non bootable — тумблер; полное =
   обнуление раздела через `RawWriter`.
5. Кнопка «Save log» из главного окна (сейчас только внутри диалога журнала).

Средняя сложность:
6. ~~Verify после ISO-записи (обратное чтение)~~ — **сделано (§6.18)** через
   `WriteVerifier` (в DD — по-прежнему побайтово `RawWriter`).
7. FreeDOS / MS-DOS загрузочный носитель — вендорить файлы FreeDOS + Syslinux;
   Rufus/Fido дополнительно скачивает FreeDOS.
8. Persistence для большего числа дистрибутивов (Fedora Live overlay,
   Debian live `persistence.conf`); сейчас только casper.
9. Безопасное стирание носителя (нули/случайные данные).

Высокая сложность:
10. Windows To Go — apply WIM + `bcdboot` + отдельные разделы.
11. Advanced format (логический сектор 512e/4Kn) — нишевое.

Осознанно НЕ делаем (решения владельца): выбор редакции и ESD→WIM, удаление
OneDrive/Outlook, меню QoL, AppImage.

Рекомендуемый порядок следующих шагов: #2 (автообновление) → #3 (метка/иконка
тома) → #4 (быстрое/полное форматирование) → #5 (Save log в окне).

Подробный бэклог по отсутствующим функциям (задел «на подумать», не
согласован) вынесен в план: `docs/plans/rufus-parity-backlog.md`. Там же §9 —
отложенный фикс определения номера сборки Windows: на 26H2 журнал пишет
«Windows 10» (в `sources/idwbinfo.txt` нет `BuildNumber`; номер сборки есть в
PE-версии `sources/setup.exe`). Косметика: `build` влияет только на
`WindowsImage::describe()`.

## 9. Известные риски и ограничения

1. **Загрузка BIOS в ISO-режиме.** Для Linux Live Syslinux пишется цепной MBR из
   поставки syslinux (`mbr.bin`/`gptmbr.bin`) + копия `isolinux.cfg` в
   `syslinux.cfg` — проверено на железе (Mint, MBR + BIOS). Гибридный MBR образа
   (`isohdpfx`/`isohdppx`) используется только как fallback (не-Linux или syslinux
   недоступен) — при отсутствии гибридных данных запись продолжается с
   предупреждением. GRUB BIOS (Fedora) по-прежнему не проверен на железе (см. §9.6).
2. **Комбинации ФС и загрузчика** — NTFS/ext4 не читаются Windows для legacy;
   предупреждения, без жёстких запретов.
3. **Переносимость `.deb` = glibc базы сборки** (Ubuntu 22.04, glibc 2.35):
   пакет совместим с Ubuntu 22.04+ и Debian 12+. Nix-сборка (~2.42) на старых
   дистрибутивах не стартует. Сборочный образ — `packaging/docker/Dockerfile.deb`
   (`dpkg-buildpackage` + `debhelper`), запускается `scripts/build-deb.sh`.
   AppImage снят с поддержки (2026-10-13).
4. **Windows-модификации зависят от `wimlib-imagex` и `reged`** — без них панель
   отключается с пояснением (`WindowsApplier::missingReason()`).
5. **Обход учётки Microsoft не гарантирован** — Microsoft меняет поведение OOBE;
   ограничение документируется, не скрывается.
6. **Fedora Live (GRUB-only) в BIOS/ISO-режиме** — GRUB BIOS реализован
   (`grub-install --target=i386-pc`), но на железе не проверен; для таких образов
   надёжнее DD. Отдельного предупреждения в UI нет.

## 10. Правила работы с репозиторием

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
