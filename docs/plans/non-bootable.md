# План: режим «Non bootable» (форматирование без образа)

Дата: 2026-10-15. Статус: **реализовано** (код + тесты), проверено на железе (2026-10-16).

## Реализация (итог)

- `WriteMode::Format`, ключ JSON `"format"`, `writeModeName` → «Non bootable».
- `IsoLayoutPlanner::planFormat()` — один раздел на весь диск, target жёстко UEFI
  (чтобы `buildTables` не вписал гибридный MBR); метка режется по пределу ФС из
  `fileSystemOption()`.
- FAT32: верхняя граница кластера поднята с 32 КБ до **64 КБ**
  (`FilesystemFormatter::maxClusterSize`), `mkfs.vfat -F 32 -s 128` — как в Rufus,
  нужно Nintendo Switch. Если при выбранном кластере выходит <65525 кластеров
  (слишком маленький носитель), `runFormat` выдаёт понятное предупреждение вместо
  сырого отказа mkfs.
- `IsoWriter::runFormat()` — unmount → затирание начала → `buildTables` (пустой
  путь образа, без активного раздела/кода) → `rereadPartitionTable` → mkfs.
- `main.cpp`: проверка образа пропускается для `Format`; ветка
  `runFormat` рядом с ISO (общий прогресс-эмиттер).
- UI: третий пункт комбо, `setFormatMode()` (target выключен, ФС без ext4),
  START без образа, `currentJob` без image/persistence.
- **Deviation:** ветка в `WriteWorker` не добавлялась — это мёртвый код (нигде не
  инстанцируется); вся логика в `IsoWriter::runFormat` + `main.cpp`.
- Тесты: `tst_core` (имя, round-trip без образа), `tst_isomode`
  (`planFormatOnePartitionWholeDisk`, `planFormatLabelRespectsFileSystem`,
  `formatTablesHaveNoBootCode`). Итог: 16/16 наборов, `nix build` зелёный.


## Мотивация (Rufus)

В Rufus «Non bootable» — пункт списка **Boot selection**. Он восстанавливает флешку
в обычный носитель для файлов: создаёт таблицу разделов (MBR/GPT), один
«Main Data Partition» на весь диск, форматирует в выбранную ФС и пишет
**обнулённый MBR** (без загрузочного кода, раздел не помечен активным),
загрузчик не ставится. Образ при этом не нужен.

## Решения владельца

- UI: третий пункт в комбо «Boot selection» рядом с ISO и DD.
- В режиме активны: схема разделов (MBR/GPT) + ФС / размер кластера / метка.
  «Target system» выключается (неактуален).
- ФС: только читаемые Windows — **FAT32, NTFS, exFAT** (ext4 исключить).

## Изменения по файлам

### Ядро

- `src/core/Types.h` / `Types.cpp`: `enum class WriteMode { Iso, DdRaw, Format }`;
  `writeModeName(Format)` → «Non bootable» (ru «Незагрузочный»).
- `src/core/Job.h` / `Job.cpp`: JSON-ключ `"format"` в `writeModeKey` /
  `writeModeFromKey`; в `fromJson` для `Format` **не требовать** `imagePath`;
  запретить `transforms` и `persistenceBytes` (аналогично DD, понятное сообщение).
- Новый путь записи (в `IsoWriter` как `runFormat()` либо отдельный
  `FormatWriter`):
  1. `MountGuard::unmountAll(device)`;
  2. затирание начала диска (`wipeDiskStart`);
  3. `buildTables(layout, /*imagePath=*/QString(), …)` — MBR/GPT, раздел не
     активен, без гибридного/цепного MBR;
  4. запись таблицы + `rereadPartitionTable`;
  5. `FilesystemFormatter::run` по выбранной ФС и метке;
  6. результат / `bytesWritten`.
  - Разметка: один раздел на весь диск (выравнивание 1 МиБ; GPT — минус
    backup-секторы). Без ESP.
  - Переиспользуются существующие хелперы `IsoWriter.cpp` (`buildTables`,
    `wipeDiskStart`, `partitionPath`, `waitForPartitionNode`,
    `rereadPartitionTable`).

### Воркер и границы доверия

- `src/core/WriteWorker.cpp`: ветка `runFormat()` (этапы: Analysing → Unmounting →
  WritingPartitionTable → WritingFilesystem → Done).
- `src/main.cpp`: в ревалидации **пропустить проверку существования образа** для
  `Format` (проверки устройства, `/dev/`, системного диска — как есть); добавить
  format-ветку рядом с DD-веткой.
- JSON-контракт `RootAuthority` структурно не меняется.

### UI

- `src/ui/MainWindow.cpp`:
  - `BootMode` + `Format`; третий пункт комбо «Non bootable» (в `buildUi` и
    `retranslateUi`).
  - `currentMode()` → `Format` для этого пункта.
  - `onBootModeChanged`: в `Format` — `m_selectButton` / `m_downloadButton`
    disabled; `m_options->setFormatMode(true)` (target выключен, ФС ограничена
    FAT32/NTFS/exFAT); persistence off; лог-строка.
  - `applyStartButtonState`: для `Format` образ не требуется — `START` доступен
    при выбранном носителе.
  - `onStartClicked`: допускать пустой `imagePath` в `Format`;
    `prepareWindowsCustomization` для `Format` пропускать.
  - `currentJob`: `mode=Format`, `imagePath` пусто, `imageSize=0`.
  - `updatePersistenceSupport` / `reportCompatibility`: пропуск для `Format`.
  - `QSettings`: сохранять/восстанавливать третий режим.
- `src/ui/ImageOptionsPanel.{h,cpp}`: добавить `setFormatMode(bool)` — включить
  схему / ФС / кластер / метку, выключить «Target system»; ограничить список ФС
  (FAT32/NTFS/exFAT); `compatibilityWarning()` в этом режиме не выдаёт
  предупреждений о загрузке.

### Тесты

- `tests/tst_isomode.cpp`: формат-план → один раздел на весь диск, нет ESP и
  загрузчика, MBR без активного раздела (0x80 не выставлен), boot-code обнулён.
- `tests/tst_core.cpp`: `writeModeName(Format)`, round-trip `WriteMode` в JSON,
  `fromJson` без `imagePath` для `Format` (успех) и с `transforms` / `persistence`
  (ошибка).
- Прогон: `ctest` (ожидается 16/16+) и `nix build .#lufus`.

### i18n / документация

- `lupdate -no-obsolete`, перевод ru («Незагрузочный» и сопутствующие строки),
  en — source-язык.
- README / `docs/usage` / `docs/architecture` (ru+en): раздел про незагрузочное
  форматирование.
- `AGENTS.md`: запись в журнал фаз (новая подсекция 9.15).

## Открытые нюансы

- MBR: писать нулевой boot-code (как Rufus), раздел **не** активный.
- GPT: тип раздела — Basic Data; backup-заголовок — стандартно.
- Диск-скрипты и metainfo: без изменений.
- Проверка на железе: форматирование FAT32/NTFS/exFAT, чтение носителя
  Windows/Linux.
