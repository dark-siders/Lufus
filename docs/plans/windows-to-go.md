# План реализации: Windows To Go

Дата: 2026-10-21. Статус: **режим реализован (Ф0–Ф6, 2026-10-22) и проверен на
железе: Windows 10 и Windows 11 (2026-11-06); Ф7 — документация**.

Нативный аналог Rufus для Linux: запись ISO/IMG на USB, схема MBR/GPT, BIOS/UEFI,
ФС FAT32/NTFS/ext4/exFAT, проверка на битые блоки. Компоновка Rufus 1:1, но
иконка/лого/название свои (проект не связан с Rufus/Aibo, чужие товарные знаки не
используются).

**Windows To Go** — перенос установленной Windows 10/11 на USB-носитель: носитель
загружается как полноценная система, с которой можно работать на любом железе.
В Rufus это отдельный режим; в lufus он реализован (см. §9.35–§9.47 в
`AGENTS.md`).

---

## 1. Границы MVP

### Входит

- Отдельный режим записи `Windows To Go` рядом с `ISO` / `DD-RAW` / `Non bootable` /
  `Безопасное стирание`.
- Только **GPT + UEFI**. Схема/цель фиксированы, выбор в UI отключается.
- Источник: ISO с установочным носителем Windows (`sources/install.wim` или
  `sources/install.esd`). Дополнительно — файл `.wim`/`.esd`, выбранный напрямую.
- Выбор редакции Windows (индекс образа в WIM) через комбобокс в UI.
- Разметка: раздел 1 — ESP (FAT32, 300 МиБ), раздел 2 — NTFS на остаток носителя.
- Применение WIM **на несмонтированный** NTFS-раздел (`wimlib-imagex apply`).
- Файлы загрузчика: `EFI/Microsoft/Boot/` (bootmgfw.efi, шрифты, `BCD`),
  `EFI/BOOT/bootx64.efi`.
- Собственный BCD, собираемый утилитой `hivexsh` из вендоренного шаблона.
- Обязательные предупреждения: носитель будет стёрт, требуется ≥ 32 ГиБ,
  режим работает только с установочным носителем Windows.

### Не входит

- BIOS/MBR для Windows To Go.
- Windows To Go поверх существующей установки (только чистый носитель).
- Драйверы, `san`-политика, привязка к конкретной версии Windows.
- Recovery-раздел WinRE, `memtest`, полный набор объектов BCD из BCD-SYS.
- Полный паритет с Rufus по WTG (в Rufus есть выбор редакции, шифрование и пр.).
- Полное покрытие аппаратными прогонами в CI (невозможно физически).

---

## 2. Зафиксированные решения

| Вопрос | Решение |
|---|---|
| Стек | C++17 + Qt 6 Widgets, без QML (как и весь проект) |
| BCD | `hivexsh` + вендоренный бинарный шаблон `BCD-NEW`; Perl (`hivexregedit`) и bash не используются |
| Apply WIM | `wimlib-imagex apply` на **несмонтированный** NTFS-раздел |
| Редакция Windows | комбобокс в UI, список из `WimTool::listImages` |
| Размер ESP | фиксированно 300 МиБ |
| Привилегии | `pkexec` + polkit-action, задание — JSON через stdin (как у остальных режимов) |
| Оболочка | только `QProcess` со списком аргументов, никакого `sh -c` |
| Отмена | `CancelFn` + убийство дочерних процессов, как в ISO/DD/Erase |
| Зависимости | `hivex` (утилита `hivexsh`): nixpkgs `hivex`, Debian `libhivex-bin` |
| Имя редакции в BCD | `WimImageInfo::displayName` (при пустом — `displayDescription`) |
| Язык загрузчика в BCD | из WIM (`<LANGUAGES>`/`<DEFAULT_LANGUAGE>`), проверка по каталогам `Windows\Boot\EFI\<locale>`, fallback `en-US` |
| Объект resume | создаётся, как в эталоне BCD-SYS (на чистом WTG `hiberfil.sys` нет — запись не используется) |
| Минимальный носитель | 32 ГиБ |
| Запас места | `contentSize + 300 МиБ (ESP) + 512 МиБ` |

---

## 3. Что выяснено при исследовании

### 3.1 BCD-SYS — устройство BCD

Источник: <https://github.com/jpz4085/BCD-SYS> (GPL-3.0), проверенный на железе
референс. Полный BCD собирается **одним скриптом `hivexsh`** — Perl-утилита
`hivexregedit` и слияние `.reg` не обязательны:

```sh
hivexsh -w <hive> -f <script>     # запись в hive, -f — выполнить скрипт
```

Поддерживаемые команды скрипта: `cd`, `add`, `setval`, `del`, `lsval`, `commit`,
`unload`. Форматы значений: `hex:3:…` (3 байта), `hex:7:…` (7 байт),
`dword:0x…`, `string:…`.

Состав BCD для Windows To Go (объекты и элементы):

| Объект | GUID | Назначение |
|---|---|---|
| Windows Boot Manager | `{9dea862c-5cdd-4e70-acc1-f32b344d4795}` | Точка входа, список загрузчиков |
| Windows Boot Loader | генерируемый | Собственно Windows |
| Windows Resume Application | генерируемый | Загрузка гибернации (опционально) |
| Windows Memory Diagnostic | `{b2721d73-1db4-4c62-bf78-c548a880142d}` | В шаблоне BCD-NEW, в MVP не трогаем |

Ключевые элементы загрузчика Windows: `11000001` (device), `12000002`
(`\Windows\system32\winload.efi`), `12000004` (имя), `12000005` (язык),
`14000006` (display order), `21000001` (**osdevice** — device-элемент того же
формата, что `11000001`), `22000002` (systemroot — строка `\Windows`),
`23000003` (resume object), `16000060`, `17000077`, `25000020`, `250000c2`.

### 3.2 Device-element (элементы `11000001` / `21000001`)

Формат BCD-SYS (`Linux/update_device.sh`) для физического GPT-устройства —
ровно **92 байта**:

```
смещение  длина  содержимое
   0        16   нули
  16         8   06 00 00 00 00 00 00 00
  24         8   48 00 00 00 00 00 00 00
  32        16   GUID раздела (mixed-endian, как в GPT)
  48         4   нули
  52         4   байт схемы: 00 = GPT, затем три нулевых байта
  56        16   GUID диска (mixed-endian, как в GPT)
  72        20   нули
```

Порядок байт GUID в BCD совпадает с порядком хранения в GPT: первые три
32-битных поля — little-endian, последние два — big-endian. Значит, в BCD
подставляются **те же GUID**, что lufus пишет в таблицу разделов, — ничего
читать с носителя не нужно.

### 3.3 Apply WIM: почему нельзя «в смонтированный каталог»

`wimlib-imagex apply <wim> <index> <dest>` умеет писать прямо в raw-устройство
NTFS (wimlib ≥ 1.13, libntfs-3g). При применении в смонтированный каталог теряются
ACL и junctions, из-за чего установка Windows уходит в бесконечный цикл OOBE —
это подтверждено референсом <https://github.com/langstsr-web/wintogo-creator>
(проверен на железе) и в самом BCD-SYS. Поэтому: раздел **не монтируется** на
этапе apply.

### 3.4 Файлы загрузчика

Из применённого WIM (`\Windows\Boot\`) на ESP копируются:

```
Windows\Boot\EFI\*   →  EFI\Microsoft\Boot\        (bootmgfw.efi и др.)
Windows\Boot\Fonts\  →  EFI\Microsoft\Boot\Fonts\
bootmgfw.efi         →  EFI\BOOT\bootx64.efi       (fallback removable media)
```

Собственный BCD: `EFI\Microsoft\Boot\BCD`.

### 3.5 Доступность зависимости

`hivex` есть в закреплённых nixpkgs репозитория (`hivex-1.3.24`). В Debian
это пакет `libhivex-bin` (только `hivexsh`; Perl-инструмент `hivexregedit`
живёт в отдельном пакете `libwin-hivex-perl` и нам не нужен).

### 3.6 Эмпирическая проверка: что внутри шаблона и как работает `hivexsh`

Проверено на реальном бинарнике `hivex-1.3.24` (сборка из закреплённого nixpkgs)
на файле `Templates/BCD-NEW` из BCD-SYS.

**Шаблон `BCD-NEW` (8192 Б) почти пуст.** Разбор через `hivexml`:

```
NewStoreRoot (root)
├── Description
│   └── KeyName = "BCD00000001"   (строка)
└── Objects                      (пусто)
```

То есть объектов BCD в шаблоне **нет** — они появляются после слияния
`Templates/winload.reg` утилитой `hivexregedit --merge --prefix BCD00000001`.
Справедливости ради: имя корня остаётся `NewStoreRoot` (префикс reg-файла
сопоставляется с корнем hive), и такой BCD-BCD-SYS использует в production —
Windows такой корень принимает.

**Вывод для lufus:** объекты BCD создаёт **наш** скрипт, а не reg-merge.
Значит, в шаблон скрипта переносится содержимое `winload.reg` целиком — как
минимум объекты WBM и загрузчика Windows (см. §3.1), а для полного паритета
также memory tester и firmware-объекты.

**Флаги `hivexsh`:** `hivexsh [-dfwu] [hivefile]`

| Флаг | Смысл |
|---|---|
| `-w` | Разрешить запись (иначе `commit` не работает) |
| `-f file` | Читать команды из файла, а не из stdin |
| `-d` | Отладочный вывод |
| `-u` | Терпеть повреждения hive (не нужен) |

Эталонный вызов BCD-SYS: `hivexsh -w <hive> -f <script>`.

**Семантика команд (из man page `hivexsh(1)`):**

- `add name` — создать подключ; **если подключ уже существует — команда
  падает**. Для замены: `cd name`, затем `del`.
- `cd path` — путь в стиле Windows через `\`, `\` — корень hive, `cd ..` —
  родитель, имена узлов регистронезависимы, `cd \` имеет особенность readline
  (лучше не использовать, а писать абсолютные пути).
- `setval nrvals` — **заменяет все** значения узла, читает `2 * nrvals` строк
  (имя значения, затем значение).
- `del` — удалить текущий узел и перейти на уровень вверх.
- `commit [newfile]` — записать изменения (только с `-w`).
- Форматы значений: `string:…` (тип 1, только 7-битный ASCII), `expandstring:…`,
  `dword:0x…` (тип 4), `qword:0x…`, `hex:<тип>:<байты>` — универсальный
  способ; тип 7 = `REG_MULTI_SZ`.

**Структура эталонного BCD после reg-merge** (разбор `hivexml`):

| Объект | `Description/Type` | Элементы |
|---|---|---|
| `{9dea862c-5cdd-4e70-acc1-f32b344d4795}` — Windows Boot Manager | `0x10100002` | 11000001, 12000004, 12000005, 14000006, 23000003, 23000006, 24000001, 24000010, 25000004 |
| `{b2721d73-1db4-4c62-bf78-c548a880142d}` — Windows Memory Diagnostic | `0x10200005` | 11000001, 12000002, 12000004, 12000005, 14000006, 1600000b |
| `{0ce4991b-e6b3-4b16-b23c-5e0d9250e5d9}` | `0x20100000` | 16000020 |
| `{1afa9c49-16ab-4a5c-901b-212802da9460}` | `0x20200004` | 14000006 |
| `{4636856e-540f-4170-a130-a84776f4c654}` | `0x20100000` | 15000011 |
| `{5189b25c-5558-4bf2-bca4-289b11bd29e2}` | `0x20100000` | — |
| `{6efb52bf-1766-41db-a6b3-0ee5eff72bd7}` | `0x20200003` | 14000006 |
| `{7ea2e1ac-2e61-4728-aaa3-896d9d0a9f0e}` | `0x20100000` | 14000006 |
| `{7ff607e0-4395-11db-b0de-0800200c9a66}` | `0x20200003` | 250000f3, 250000f4, 250000f5 |

Для MVP (только UEFI) обязательны **WBM** и **Windows Boot Loader**; объект
Windows Resume Application создаётся по эталону BCD-SYS, а остальные
(firmware-объекты для BIOS и других платформ) в MVP не нужны.

**Значения-особенности:**

- `14000006` (display order) и `24000010` — `REG_MULTI_SZ` (тип 7) со списком
  GUID в фигурных скобках в UTF-16LE; переносятся из BCD-SYS побайтно.
- `24000001` (порядок загрузчиков в WBM) — `REG_MULTI_SZ` с GUID загрузчика
  Windows; формируется нами: `{<guid>}` в UTF-16LE + `00` (конец строки) +
  `00 00` (конец списка) — 80 байт, как в эталоне BCD-SYS.
- `25000004` (таймаут меню загрузки) — двоичное `1e,00,00,00,00,00,00,00`
  (30 секунд).
- `23000003` / `23000006` — GUID загрузчика и объекта resume в фигурных скобках
  (строки).

**Идемпотентность:** `add` падает на существующем ключе, поэтому скрипт
рассчитан на свежую копию шаблона (мы всегда делаем `cp BCD-NEW` в
временный файл перед правкой) и не требует повторного применения.

---

## 4. Архитектура

### 4.1 Поток

```
GUI: выбор образа (ISO) → режим «Windows To Go»
  └─ фоновая задача: найти sources/install.wim|esd
     → извлечь файл в staging → wimlib-imagex info --xml
     → комбобокс «Редакция» (index + DISPLAYNAME/DISPLAYDESCRIPTION)
  └─ START → подтверждения (стереть носитель, ≥32 ГиБ) → job JSON → pkexec

Worker (root):
  1. ревалидация: SystemDiskFilter, S_ISBLK, сверка rdev, размер ≥ 32 ГиБ,
     размер ≥ contentSize + ESP + запас
  2. WIM: stagedWimPath валиден → используем, иначе извлекаем сами
  3. wimlib-imagex info → проверяем, что выбранный индекс существует
     (иначе стоп ДО записи на носитель)
  4. GPT: ESP (FAT32, 300 Миб, ESP-GUID) + NTFS (Basic Data)
  5. mkfs.vfat + mkfs.ntfs
  6. wimlib-imagex apply <wim> <index> /dev/sdX2   (без монтирования)
  7. монтируем NTFS → копируем Windows\Boot\EFI и Fonts на ESP
  8. BCD: BcdBuilder → hivexsh → EFI\Microsoft\Boot\BCD
  9. лёгкая проверка: перечитывание GPT + наличие BCD и bootmgfw.efi на ESP
```

### 4.2 Что переиспользуем из существующего кода

| Что | Откуда |
|---|---|
| Запись в блочное устройство с `S_ISBLK`/`O_NOFOLLOW`/сверкой rdev | `IsoWriter::writeAt` (public static) |
| Сборка GPT и резервной копии | `PartitionTable::buildGpt` / `buildGptBackup`, type-GUID через `gptTypeGuidFor` |
| Форматирование (FAT32, NTFS) | `FilesystemFormatter::run` |
| Монтирование/размонтирование | `MountGuard` |
| Список образов WIM | `WimTool::listImages` (`info --xml`) |
| Распаковка образа | `IsoExtractor` (libarchive, fallback 7z для UDF) |
| Отмена записи с очисткой | `IsoWriter::cleanupCancelledWrite` (public static) |
| Защита носителей | `SystemDiskFilter` |
| Поток и привилегии | `RootAuthority` + `main.cpp --worker-path` |

`IsoWriter` при этом **не расширяется** — вся новая логика в отдельном модуле.

### 4.3 Контракт задания (`WriteJob`)

Новые поля:

| Поле | Тип | Смысл |
|---|---|---|
| `wimIndex` | `int` | Номер редакции в WIM (1-based), 0 — не выбрано |
| `stagedWimPath` | `QString` | Путь к уже извлечённому WIM/ESD (может быть пустым) |

JSON-ключи режима: канонический `"writeMode": "wtg"`; рядом в задании пишется
прежний `"mode"` с тем же значением, а при разборе `"writeMode"` приоритетнее
(задания без него читаются по `"mode"`).

Проверки в `WriteJob::fromJson` для WTG:

- `scheme == Gpt`, `target == Uefi` — иначе задание отклоняется;
- `imagePath` непустой, `wimIndex >= 1`;
- `stagedWimPath`, если задан: абсолютный путь, без `..`.

### 4.4 Модель безопасности (fail-closed)

- Режим доступен только для установочного носителя Windows: worker сам проверяет
  образ через `WindowsImage::inspectIso` (нужны `install.wim`/`install.esd`).
- `stagedWimPath` из GUI не принимается на веру: worker проверяет, что это обычный
  файл, его размер совпадает с `installImageSize` из ISO, а каталог принадлежит
  пользователю из `PKEXEC_UID` (pkexec выставляет его). При любом несовпадении
  worker извлекает WIM сам.
- Все открытия устройств — с проверкой `S_ISBLK`, `O_NOFOLLOW` и сверкой
  `st_rdev` с `job.deviceRdev` (защита от TOCTOU-подмены узла).
- Носитель из `SystemDiskFilter` (системный диск, LVM/RAID/LUKS, активный swap) —
  жёсткий отказ, без исключений.
- Никакого shell: `QProcess` со списком аргументов, путь к утилите ищется в PATH,
  который передаётся в воркер явно.

---

## 5. Фазы реализации

### Ф0. Ресурсы BCD

Статус: **выполнено 2026-10-22** (см. §9 и `src/resources/windows/bcd/README`).

- `src/resources/windows/bcd/BCD-NEW` — бинарный шаблон (8192 Б) из BCD-SYS
  (sha256 `887169c357cef4741dbbaacf0d49456cd9c4f449067aa57fa5afea6f23ecabbf`,
  сигнатура `regf`).
- `src/resources/windows/bcd/winload.hivex` — текстовый шаблон скрипта `hivexsh`:
  порт `Linux/winload.sh` + `Templates/winload.reg` из BCD-SYS. **Скрипт сам
  создаёт все объекты** (в шаблоне их нет — см. §3.6), reg-merge не нужен.
- `src/resources/windows/bcd/README` — источник, лицензия (GPL-3.0), что изменено
  при портировании. Аналогично вендорингу `uefi-ntfs.img` из Rufus.
- Плейсхолдеры шаблона: `%LOADER_GUID%`, `%RESUME_GUID%`, `%DEVICE%` (раздел
  Windows), `%DEVICE_ESP%` (ESP), `%LOCALE%`, `%PRODUCT%`, `%DISPLAY_ORDER%`.

Порядок работы скрипта (для каждого объекта: `add` → `cd` → `add Description` →
`setval 1 / Type / dword:…` → `cd ..` → `add Elements` → элементы):

| Объект | `Description/Type` | Элементы и значения |
|---|---|---|
| WBM `{9dea862c-5cdd-4e70-acc1-f32b344d4795}` | `dword:0x10100002` | `11000001` = `%DEVICE_ESP%`; `12000002` = `string:\EFI\Microsoft\Boot\bootmgfw.efi`; `12000004` = `string:Windows Boot Manager`; `12000005` = `string:%LOCALE%`; `14000006` = блоб из BCD-SYS; `23000003` = `string:{%LOADER_GUID%}`; `23000006` = `string:{%RESUME_GUID%}`; `24000001` = `hex:7:` + `%DISPLAY_ORDER%`; `24000010` = блоб из BCD-SYS; `25000004` = `hex:3:1e,00,00,00,00,00,00,00` |
| Windows Boot Loader `{%LOADER_GUID%}` | `dword:0x10200003` | `11000001` = `%DEVICE%`; `12000002` = `string:\Windows\system32\winload.efi`; `12000004` = `string:%PRODUCT%`; `12000005` = `string:%LOCALE%`; `14000006` = блоб из BCD-SYS; `16000060` = `hex:3:01`; `17000077` = `hex:3:75,00,00,15,00,00,00,00`; `21000001` = `%DEVICE%`; `22000002` = `string:\Windows`; `23000003` = `string:{%RESUME_GUID%}`; `25000020` = `hex:3:00,00,00,00,00,00,00,00`; `250000c2` = `hex:3:01,00,00,00,00,00,00,00` |
| Windows Resume Application `{%RESUME_GUID%}` | `dword:0x10200004` | `11000001` = `%DEVICE%`; `12000002` = `string:\Windows\system32\winresume.efi`; `12000004` = `string:Windows Resume Application`; `12000005` = `string:%LOCALE%`; `14000006` = блоб из BCD-SYS; `16000060` = `hex:3:01`; `17000077` = `hex:3:75,00,00,15,00,00,00,00`; `21000001` = `%DEVICE%`; `22000002` = `string:\hiberfil.sys`; `25000008` = `hex:3:01,00,00,00,00,00,00,00` |

В конце скрипта — `commit`, затем выход. Скрипт выполняется как
`hivexsh -w <hive> -f <script>`; при ошибке — код возврата != 0, запись
прерывается.

### Ф1. Модель и контракт — выполнено 2026-10-22

- `src/core/Types.h` / `Types.cpp`: `WriteMode::WindowsToGo` — **в конец** enum
  (иначе поедут сохранённые `QSettings["writeMode"]` и порядок `BootMode` в
  `MainWindow`), `writeModeName()` → `"Windows To Go"`.
- `src/core/Job.h` / `Job.cpp`: поля `wimIndex` (1-based, 0 — не выбрано) и
  `stagedWimPath` (пусто — воркер извлечёт образ сам); ключ режима —
  канонический `"writeMode"` (рядом пишется прежний `"mode"`; при разборе
  `"writeMode"` приоритетнее); проверки `fromJson` для WTG: GPT, UEFI,
  `wimIndex >= 1`, `stagedWimPath` — абсолютный путь без компонента «..».
  Прочие опции (трансформы, persistence, extended label, полное
  форматирование, random data) в WTG отклоняются существующими проверками.
- Тесты: `tests/tst_core.cpp` — round-trip, канонический ключ + fallback на
  `"mode"`, отказы (MBR, BIOS, редакция не выбрана, относительный путь, «..»).

### Ф2. Ядро WTG — выполнено 2026-10-22

- Новый `src/core/windows/WindowsToGoWriter.{h,cpp}` — оркестратор по образцу
  `IsoWriter::run`: стадии, `Progress`, `LogFn`, `CancelFn`, отмена с очисткой.
  Проверка доверия `stagedWimPath` (`PKEXEC_UID` + размер + владелец каталога),
  подстановка «Windows» при не-ASCII `DISPLAYNAME`.
- Новый `src/core/windows/BcdBuilder.{h,cpp}` — сборка скрипта, device-element,
  запуск `hivexsh -w -f`, проверка кода возврата. `isValidProductName()`.
- `src/core/windows/WimTool.{h,cpp}`: `apply()` и `buildApplyCommand()`
  (команда собирается отдельно — тестируется без утилиты).
- `src/core/IsoExtractor.{h,cpp}`: `extractSingleFile()` — точечное извлечение
  `sources/install.wim|esd` (libarchive + 7z для UDF).

### Ф3. Worker — выполнено 2026-10-22

- `src/main.cpp`: ветка `WriteMode::WindowsToGo` — ревалидация (требуется
  `imagePath`), запуск `WindowsToGoWriter`, отмена, прогресс, журнал, `finished`.
  JSON-протокол совпадает с остальными ветками воркера.

### Ф4. UI — выполнено 2026-10-22

- `src/ui/MainWindow.{h,cpp}`: пункт «Windows To Go» в комбобоксе режимов,
  перевод в `retranslateUi()`, требование ≥ 32 ГиБ, предупреждение об
  уничтожении содержимого, отключение ISO-only опций (Windows-модификации,
  persistence, extended label, выбор ФС, кластера, схемы и цели), блокировка
  `START` до выбора редакции и проверки размера носителя.
- `src/ui/ImageOptionsPanel.{h,cpp}`: комбобокс редакций + фоновая задача чтения
  списка образов (с прогрессом и отменой) + состояние «готово/читаем/ошибка»,
  `scanWindowsEditions`/`cancelWindowsEditionScan`, извлечение WIM во временный
  каталог на непоределённой ФС.

### Ф5. Тесты (без железа) — выполнено 2026-10-22

`tests/tst_wtg.cpp`:

1. device-element: макет 92 байта и смещения (GUID смешанного порядка);
2. порядок байт GUID (mixed-endian), `normalizeGuid`;
3. `hexValue`, `displayOrder`, подстановка плейсхолдеров и валидация скрипта;
4. `isValidProductName`, защита от не-ASCII и плейсхолдеров;
5. планировщик разметки: размеры ESP/NTFS, type-GUID, отказ при нехватке места;
6. `WriteJob::toJson/fromJson` для WTG и отказы при неверной схеме/цели/индексе
   (в `tests/tst_core.cpp`);
7. `WimTool::buildApplyCommand()` — аргументы `apply <wim> <index> <dest>`;
8. интеграционный тест: собрать BCD через `hivexsh` из шаблона и проверить
   `KeyName = BCD00000000`, имя редакции и `\Windows\system32\winload.efi`
   (`hivexsh`, skip если недоступен);
9. `WindowsToGoWriter::isTrustedStagedWim` — доверие только при совпадении размера,
   владельца каталога и `PKEXEC_UID`.

`tests/tst_core.cpp`: 4 теста контракта WTG.

### Ф6. Сборка и зависимости — выполнено 2026-10-22

- `hivex` в `default.nix` (runtime + `wrapProgram PATH`), `flake.nix` (devShell + пакет),
  `debian/control` (`libhivex-bin`), `packaging/docker/Dockerfile.deb` (`libhivex-bin`).
- `CMakeLists.txt`: новые исходники и ресурсы; `tests/CMakeLists.txt`: новый тест.
- `debian/copyright` — атрибуция вендоренного `BCD-NEW`, `winload.hivex` (BCD-SYS),
  `uefi-ntfs.img` (UEFI:NTFS).

### Ф7. Документация

- `README.md` / `README_en.md`: Windows To Go — 🟡, требования, ограничения.
- `docs/usage.md` / `docs/usage_en.md`: раздел «Windows To Go`.
- `docs/plans/rufus-parity-backlog.md`: пункт WTG.
- `docs/testing.md`: запись ручного прогона.
- `AGENTS.md`: журнал реализации.

### Ф8. Правки по отчёту о пустом синем экране — 2026-11-03

Отчёт владельца после прогона на железе: загрузка WTG заканчивается пустым
синим экраном без кода и без «:(», то есть `winload.efi` падает раньше, чем
поднимается UI ошибок. Разбор дал три независимые причины.

1. **osdevice в патче BCD.** `winload.efi` ищет `\Windows\System32\config\SYSTEM`
   по элементу `21000001` (**osdevice**), а он в шаблоне `BCD-RUFUS` указывает на
   раздел чужой машины. Патч `winload-patch-rufus.hivex` правил только
   `11000001`, а `21000001` оставлял шаблонным (в отчёте номера были перепутаны:
   `22000002` — это systemroot, строка `\Windows`, а не device). Теперь
   `21000001` перезаписывается тем же `%DEVICE%`, что и `11000001`.
   Заодно переписаны все остальные device-элементы шаблона: resume-объект и
   Windows Memory Diagnostic — ни один не должен ссылаться на чужой носитель.
2. **`commit` в скриптах `hivexsh`.** В `winload-patch-rufus.hivex` и
   `winload-patch.hivex` не было `commit`/`unload`. По man-странице `hivexsh`
   даже с `-w` на диск ничего не пишется без `commit`: скрипт «отрабатывал» с
   кодом 0, а BCD оставался шаблонным. Именно поэтому пункт 1 не проявлялся
   как ошибка — правки просто не доезжали до hive.
3. **Локаль загрузчика.** `bcdboot`-путь жёстко ставил `/l ru-RU`, шаблонный —
   `en-US`. Язык берётся из WIM (`<LANGUAGES>`/`<DEFAULT_LANGUAGE>`) и
   проверяется по каталогам `Windows\Boot\EFI\<locale>` применённого образа
   (`WindowsToGoWriter::bootLocaleFor`), fallback — `en-US`. Формат — языковой
   тег Windows (`xx-YY`), не имя локали glibc: `hivexsh string:` пишет только
   7-bit ASCII.
4. **Правки реестра WTG.** После `wimlib-imagex apply` и монтирования NTFS
   правится `Windows\System32\config\SYSTEM` (`RegistryHive::applyDwords`):
   `\ControlSet001\Services\partmgr\Parameters\SanPolicy = 4` и
   `\ControlSet001\Control\PortableOperatingSystem = 1`. Без них Windows на
   внешнем носителе падает с `INACCESSIBLE_BOOT_DEVICE` (0x7B) до OOBE.
   Нет `reged` — запись прерывается понятной ошибкой (fail-closed).

Тесты: `tst_wimtool` — разбор `<LANGUAGES>` (+1 функция); `tst_wtg` — сборка
BCD из `BCD-RUFUS` с проверкой osdevice/systemroot/locale и отсутствия чужих
GUID (+1), выбор локали (+1). Переводы: 39 строк WTG-модулей переведены
(`lufus_ru.ts`, `lrelease` без незавершённых). На железе не проверялось.

### Ф9. «The applied image has no SYSTEM hive»: автомонтирование и ntfs3 — 2026-11-03

Второй прогон на железе (Windows 10, 4.72 ГБ, USB 2.0) дошёл до конца apply и
упал на проверке hive:

```
11:53:29  INFO  Creating NTFS: mkfs.ntfs -Q -f -c 1024 -L Windows /dev/sda2
11:53:29  INFO  Creating NTFS volume structures. mkntfs completed successfully.
11:53:29  devmon: udisksctl mount -b /dev/sda2 -o noexec,nosuid,nodev,noatime
11:53:29  kernel: ntfs3(sda2): Mark volume as dirty due to NTFS errors
11:53:30  devmon: Mounted /dev/sda2 at /run/media/darkside/Windows
...
13:22:02  INFO  Mounted: /dev/sda2 -> /tmp/lufus-wtg-ntfs0-247c8283 (ntfs)
13:22:02  INFO  The applied image has no SYSTEM hive at .../Windows/System32/config/SYSTEM
```

Причина не в apply и не в BCD: **`devmon` примонтировал свежесозданный раздел
через секунду после `mkfs.ntfs`**, и он висел все 88 минут, пока
`wimlib-imagex` писал в этот же раздел сырым способом. Драйвер в ядре на этом
хосте один — `ntfs3` (`/proc/filesystems`); `ntfs-3g` в PATH воркера есть, но
`mount` без `-t` его не использует. Пока том смонтирован, `ntfs3` держит в
памяти свою (пустую) метадату, помечает том dirty из-за «NTFS errors», а наш
следующий `mount` переиспользует **тот же суперблок** (ядро кэширует sb по
устройству) и показывает пустой корень.

Данные при этом записались полностью: `ntfsls -f -p /Windows/System32/config`
показывает `SYSTEM` (9.7 МБ) и `SOFTWARE` (71 МБ). То есть проверка hive дала
**ложный отказ**, а том остался с dirty-флагом («Volume is scheduled for check»).

Правки:

1. **Unmount перед сырой записью.** После форматирования разделов и перед
   `wimlib-imagex apply` вызывается `MountGuard::unmountAll(device, log, true)`
   с понятной ошибкой, если чужое монтирование снять не удалось. Отдельный
   unmount — ещё раз перед нашим собственным `mount` (окно между apply и
   монтированием тоже уязвимо).
2. **Самолечение перемонтированием.** Если `SYSTEM` всё же не виден после
   `mount`, разделы снимаются и монтируются заново один раз, и только потом
   проверка повторяется. Дополнительно в журнал выводится содержимое корня
   применённого NTFS-раздела — чтобы по логу было видно, пустой он или нет.
3. **Кластер 4 КиБ.** `WindowsToGoWriter::clusterSizeFor` возвращал 1024 для
   секторов ≤ 1024 — `mkfs.ntfs -c 1024`. Для NTFS это заведомо мелкий кластер
   (у `mkntfs` по умолчанию 4096 на таких томах) и одна из причин, почему apply
   шёл 88 минут. Теперь минимум — `kFormatClusterBytes` (4 КиБ), больше — только
   если логический сектор больше (4Kn).

Тест `tst_wtg::formatClusterForWtg` обновлён под новый минимум. Сборка чистая,
`ctest` 20/20.

### Ф10. Пустой синий экран: висячие ссылки на объекты BCD — 2026-11-03

Главная причина незагрузки WTG — не device-элементы, а **несовпадение GUID
ссылок с GUID объектов** в шаблоне.

`WindowsToGoWriter::run` в fallback-ветке генерировал случайные GUID:

```cpp
bcdOptions.loaderGuid = QUuid::createUuid().toString(QUuid::WithoutBraces);
bcdOptions.resumeGuid = QUuid::createUuid().toString(QUuid::WithoutBraces);
```

Но в `BCD-RUFUS` объекты уже созданы `bcdboot`, и у них фиксированные GUID:

| Объект | GUID в шаблоне |
|---|---|
| Windows Boot Manager | `{9dea862c-5cdd-4e70-acc1-f32b344d4795}` |
| Windows Boot Loader | `{f6839bc7-d455-11f1-a52b-e884a56b72d0}` |
| Windows Resume Application | `{f6839bc6-d455-11f1-a52b-e884a56b72d0}` |

`winload-patch-rufus.hivex` подставляет `%LOADER_GUID%`/`%RESUME_GUID%`
**только в ссылки**: WBM `23000003` (default), `23000006` (resume),
`24000001` (displayorder) и загрузчик `23000003` (resumeobject). Сами объекты
скрипт не создаёт и не переименовывает. Со случайными GUID WBM ссылался на
несуществующий загрузчик, `bootmgr.efi` не находил его и падал **до**
`winload.efi` — отсюда пустой синий экран без кода и без «:(».

Правки:

1. **Константы шаблона.** `BcdBuilder::kTemplateLoaderGuid` /
   `kTemplateResumeGuid` (`f6839bc7-…` / `f6839bc6-…`), fallback-ветка
   использует их вместо `QUuid::createUuid()`. Значения сверены с
   `src/resources/windows/bcd/BCD-RUFUS`.
2. **Fail-closed проверка.** После `hivexsh` `BcdBuilder::build` проверяет
   `hiveContainsObject()` для обоих GUID и при отсутствии объекта удаляет
   результат с ошибкой «The boot configuration references a missing BCD object».
   Это ловит и будущее расхождение констант с шаблоном.
3. **Тесты.** `tst_wtg::bcdRufusPatchWritesOsdevice` теперь собирает BCD с
   константами шаблона и дополнительно проверяет ссылки WBM/загрузчика и
   существование объектов; новый `bcdBuildRejectsDanglingGuid` подтверждает,
   что сборка со случайными GUID отклоняется.

Замечание по пути `bcdboot`: `wine` не входит в зависимости пакета
(`default.nix`/`flake.nix`), поэтому `BcdBcdboot::isWineAvailable()` на обычной
установке ложно, и **основной путь записи — именно fallback** с
`BCD-RUFUS`. Ошибки в нём видны только на железе, поэтому проверка ссылок
обязательна.

Сборка чистая, `ctest` 20/20, `lrelease` — 876/876 без незавершённых.

### Ф11. devmon/ntfs3 монтирует раздел во время apply — ro-резерв и force — 2026-11-03

Прогон 16:04–17:10 (Windows 10, 4.72 ГБ, USB 2.0, кластер 4 КиБ) прошёл
разметку, форматирование (`mkfs.ntfs -Q -f -c 4096`, `mkfs.vfat -F 32 -s 8`) и
apply (65 мин), но упал на монтировании:

```
ntfs3(sda2): volume is dirty and "force" flag is not set!
mount: /tmp/lufus-wtg-ntfs0-…: wrong fs type, bad option, bad superblock on /dev/sda2
```

Причина — та же, что в Ф9, но теперь видно её целиком: `devmon` (udisks2)
монтирует `/dev/sda2` через секунду после `mkfs.ntfs` и держит том **rw** всё
время сырой записи `wimlib-imagex`. ntfs3 копит метадату в памяти, помечает
том dirty, и следующий `mount` отказывается его открывать.

Прежняя правка (Ф9) снимала чужие монтирования **до** apply, но между
`unmountAll` и стартом apply оставалось окно в секунды, и devmon успевал
смонтировать раздел заново.

Правки:

1. **`MountGuard::Access {ReadWrite, ReadOnly}`** и параметр `force` у
   `MountGuard::mount`. ReadOnly даёт `-o ro`, force добавляет `force` (только
   для NTFS: ntfs3 понимает эту опцию, vfat/ext4 — нет).
2. **Резерв разделов read-only.** `WindowsToGoWriter::run` создаёт каталоги
   монтирования до apply и сразу после `unmountAll` монтирует оба раздела
   **ro** (цикл до 6 попыток: `unmountAll` + 300 мс пауза). udisks не монтирует
   уже смонтированное устройство (`AlreadyMounted`), а ro-режим ничего не
   пишет в ФС — том остаётся чистым. После apply резерв снимается и разделы
   монтируются rw для копирования загрузчика, BCD и правки реестра.
3. **`force` для NTFS.** Если том всё же получил dirty (например, после
   прерванного прогона), rw-монтирование идёт с `force` — и в основном пути, и
   в самолечении «SYSTEM hive is not visible».

Новые строки перевода: «Reserving the Windows and EFI partitions...»,
«Cannot reserve the partitions: the device is mounted by another program»;
`lrelease` — 878/878 без незавершённых. Сборка чистая, `ctest` 20/20.
**На железе не проверялось.**

### Ф12. Ссылки BCD: проверка содержимого элементов, а не только объектов — 2026-11-05

Разбор отчёта «на флешке после записи WBM 23000003 = `{c15ef05d-…}`,
23000006 = `{443c8791-…}`, а объекты `{f6839bc7-…}`/`{f6839bc6-…}` на месте»
показал: подстановка `%LOADER_GUID%`/`%RESUME_GUID%` и `commit` работают.
Ошибка была не в `hivexsh`, а в том, **какие** GUID передавал код до правки
Ф10: случайные `QUuid` попадали в ссылки, объекты оставались шаблонными.
Прогон 14:54 шёл со сборкой до Ф10, поэтому в BCD и оказались чужие GUID,
которых нет в `\Objects`.

При этом у проверки Ф10 было слабое место: `hiveContainsObject()` проверяет
только существование объектов. Шаблон `BCD-RUFUS` уже содержит правильные
ссылки, поэтому патч, который «забыл» переписать `23000003`/`23000006` или не
выполнил `commit` (hivexsh молча возвращает 0 и ничего не пишет), проходил
проверку и отдавал заведомо незагружаемый BCD.

Правки:

1. **Чтение значений.** `BcdBuilder::hiveElementValue()` читает
   `\Objects\{guid}\Elements\<id>` через `lsval` и разбирает тип и значение
   (`REG_SZ` — строка, `hex(N)` — байты). Отсутствие ключа/значения — ошибка,
   а не пустая строка.
2. **Проверка ссылок.** `BcdBuilder::verifyBootReferences()` после сборки
   сверяет: WBM `23000003` → GUID загрузчика, WBM `23000006` → GUID resume,
   загрузчик `23000003` → GUID resume, WBM `24000001` (`REG_MULTI_SZ`) →
   побайтно `displayOrder(loaderGuid)`. При расхождении `BcdBuilder::build`
   удаляет результат и завершается ошибкой
   «The boot configuration has inconsistent references».
3. **Журнал.** В лог пишутся GUID загрузчика/resume и строка
   «BCD references verified (loader, resume, boot order)» — при разборе
   следующего «синего экрана» видно, что именно попало в BCD.
4. **Тесты.** Новые `bcdBuildFixesCorruptedReferences` (испорченный шаблон +
   нормальный патч → ссылки и порядок загрузки восстановлены),
   `bcdBuildRejectsStaleReferences` (патч без переписывания ссылок при живых
   объектах → отказ) и `bcdBuildRejectsMissingCommit` (скрипт без `commit` →
   отказ). Старые тесты и путь `wine`+`bcdboot` не менялись.

Сборка чистая, `tst_wtg` 29/29. **На железе не проверялось.**

### Ф13. Пустой синий экран: device-элемент BCD 92 байта вместо 88 — 2026-11-05

Причина незагрузки найдена и доказана дифференциально в QEMU на реальной
флешке (Windows 10, GPT + UEFI, NTFS 4 КиБ). Симптом: однотонный экран
`#2067B2`, ни одного не-фонового пикселя, гость уходит в S5 через ~60–70 с,
с NTFS прочитано 41 984 байта за весь прогон (то есть `bootmgr.efi` даже не
дошёл до чтения образа).

**Причина.** `BcdBuilder::deviceElement()` собирал элемент по раскладке BCD-SYS
(`Linux/update_device.sh`) — **92 байта**. `bcdboot` и Rufus пишут **88 байт**:
первые 88 байт совпадают побайтно, дальше идут 4 лишних нуля. Windows-парсер
BCD отвергает device-элемент неэталонной длины, и `bootmgr.efi` падает
**до** `winload.efi` и до отрисовки текста ошибки — поэтому на экране нет ни
кода, ни «:(», только фон.

**Бисекция.** Одна и та же флешка, менялся только BCD на ESP; I/O считался по
одному событию `blk_co_preadv`:

| вариант | чтения NTFS | вердикт |
|---|---|---|
| device-элементы 88 байт | 2102 МиБ (49 935 чтений) | грузится: 82 841 не-фоновых пикселя, анимированный спиннер 36×39 px |
| `\Description\FirmwareModified = 1` | 24 576 байт | синий экран |
| `250000f3/f4/f5` → REG_DWORD 4 байта | 24 576 байт | синий экран |
| эталон `BCD-RUFUS` + GUID флешки | 790 МиБ | грузится |

Отсюда: остальные расхождения с эталоном на загрузку не влияют, GUID и пути
тоже были в порядке. Версия «виноват кластер 4 КиБ» опровергнута — флешка с
тем же форматированием грузится после правки длины BCD.

**Правки:**

1. `BcdBuilder::kDeviceElementSize = 88` — именованная константа с описанием
   последствий; `deviceElement()` пишет ровно столько.
2. `verifyBootReferences()` дополнительно читает device-элементы WBM
   `11000001`, загрузчика `11000001` и `21000001` и требует **строго 88 байт**
   плюс побайтное совпадение с ожидаемым значением. Длина проверяется
   константой, а не сравнением с `deviceElement()`: иначе регресс, в котором
   обе стороны вырастут вместе (как и случилось), прошёл бы молча.
   При расхождении `build()` удаляет результат и возвращает ошибку.
3. **Удалены мёртвые ресурсы** `src/resources/windows/bcd/BCD-BCD`,
   `BCD-BCD-FALLBACK` и `winload-patch.hivex`: ссылок в коде нет, а
   device-элементы внутри 92-байтовые — то есть неиспользуемый файл оставался
   готовой ловушкой. Записи убраны из `src/resources/lufus.qrc`. Рабочий путь
   один: `BCD-RUFUS` + `winload-patch-rufus.hivex`; `BCD-NEW` + `winload.hivex`
   остаётся для сборки с нуля в тестах.

**Тесты.** `deviceElementLayout()` теперь ожидает 88 байт и 16 хвостовых нулей;
новый `deviceElementMatchesRufusReference()` — golden-тест: читает `11000001`
из `:/windows/bcd/BCD-RUFUS` через `hiveElementValue()`, подставляет GUID
раздела и диска и сравнивает с `deviceElement()` побайтно; в
`bcdRufusPatchWritesOsdevice()` добавлена проверка длины всех трёх
device-элементов после патча.

**Урок.** Любая бинарная структура, которую разбирает загрузчик Windows,
должна совпадать с эталоном `bcdboot` не «по смыслу», а побайтно, включая
длину. Ошибка в 4 нулевых байта стоит полностью незагружаемого носителя и
диагностируется только дифференциальным прогоном.

Сборка чистая, `ctest` 20/20. **На железе владельцем ещё не проверялось** —
флешка оставлена с рабочим 88-байтовым BCD.

---

### Ф14. Падение OOBE 0x8007001F: Windows RE и dirty-флаг — 2026-11-05

После §9.43 носитель грузится (`bootmgr.efi`/`winload.efi` отрабатывают),
specиализация проходит, но в проходе **oobeSystem** `setup.exe` падает за
4–7 секунд с `exit 0x1f` → `0x8007001F`. Windows показывает диалог «Компьютер
неожиданно перезагрузился или возникла непредвиденная ошибка. Невозможно
продолжить установку Windows».

**Что проверено на носителе.** Все hive'ы читаются `hivexsh`; `Winre.wim`
(478 МБ) на месте, `ReAgent.xml` — `InstallState=0`, `ScheduledOperation=4`;
`WER/ReportArchive|ReportQueue|Temp` пусты; `oobe/Setup.exe` (294 256 Б),
`Sysprep/sysprep.exe` (1 376 768 Б), `ntoskrnl.exe` присутствуют. В
`UnattendGC/setupact.log` от `Setup.exe` нет ни строки — падение происходит
раньше, чем он начинает писать. Живой `SYSTEM`: `SanPolicy=4` на месте,
`PortableOperatingSystem=0` (код пишет 1 — Windows перезаписал),
`SysprepStatus` — только `GeneralizationState=4`.

**Причина.** `WinRE-RecoveryAgent` в проходе oobeSystem пытается развернуть
`Winre.wim` на съёмный носитель без раздела восстановления. Гайд Microsoft
«Deploy Windows To Go» закрывает это двумя способами: `bcdedit /set {default}
recoveryenabled no` (так делает Rufus) и ответный файл
`Windows\System32\Sysprep\unattend.xml` с
`Microsoft-Windows-WinRE-RecoveryAgent/UninstallWindowsRE=true`. Первый у нас
уже был в шаблоне `BCD-RUFUS` (у загрузчика `16000009 = hex(3):00`), второго
не было — компонент читает именно `unattend.xml`.

**Правки (`WindowsToGoWriter`):**

1. `sysprepUnattendXml()` — `pass="oobeSystem"`, компонент
   `Microsoft-Windows-WinRE-RecoveryAgent` для `x86` и `amd64`,
   `UninstallWindowsRE=true`. Пишется в `Windows\System32\Sysprep\unattend.xml`
   (шаг 89, «Disabling the Windows Recovery Environment...»). Устаревший
   `Windows\Panther\unattend.xml` удаляется: setup читает
   `%SystemRoot%\Panther` первым, и старый файл перебил бы наш.
2. `clearDirtyFlag()` — `ntfsfix -d` между apply и монтированием. devmon/
   udisks может смонтировать раздел во время сырой записи, ntfs3 помечает том
   dirty, и Windows запускает autochk — лишний шанс упасть до OOBE. Ошибка
   фатальна; отмена проверяется между срезами ожидания; `ntfsfix` входит в
   `ntfs3g` (есть в PATH воркера).
3. После монтирования проверяются 4 критичных файла (`ntoskrnl.exe`,
   `oobe/Setup.exe`, `Sysprep/sysprep.exe`, `config/SYSTEM`) — fail-closed,
   чтобы неполная распаковка не доезжала до владельца.
4. `resolvePathInsensitive()` — `QDir::mkpath` на NTFS создаёт второй каталог
   при несовпадении регистра (`sysprep` vs `Sysprep`), поэтому все обращения
   к каталогам образа идут по реальному регистру.

**Тесты.** `tst_wtg::sysprepUnattendDisablesWinRe` разбирает XML
`QXmlStreamReader`: `pass="oobeSystem"`, ровно два компонента (`x86`, `amd64`),
`UninstallWindowsRE=true`, байты только 7-bit ASCII (иначе `setup.exe` и
`hivexsh` не прочитают). Сборка чистая, `ctest` 20/20, `lufus_ru.ts` 903/903.

**Методика прошлого прогона была загрязнена.** OOBE шёл в QEMU (`boot.py`
подключает физический `/dev/sda`), `devmon` держал разделы смонтированными rw,
том dirty `0x0201`, `ntfsresize --info` падал на MFT-записи 106462 (нулевая).
Владелец при этом видел тот же экран на реальном ноутбуке — значит, артефакт
методики не единственная причина.

**Открытый вопрос.** Кто сбрасывает `PortableOperatingSystem` в 0 (Rufus это
значение не пишет вовсе). На поведение загрузки не влияет, но при следующем
прогоне стоит сверить.

**Чек-лист проверки на железе (после перезаписи флешки):**

- [ ] перед прогоном убедиться, что `devmon` не смонтировал `sda1`/`sda2`
      (`grep sda /proc/mounts`);
- [ ] записать WTG и убедиться, что в журнале есть «Clearing the NTFS dirty
      flag...», «Applied image check passed (4 critical files present)» и
      «Windows RE disabled for Windows To Go»;
- [ ] на носителе проверить `Windows\System32\Sysprep\unattend.xml` и
      отсутствие `Windows\Panther\unattend.xml`;
- [ ] загрузиться на ноутбуке и пройти OOBE до рабочего стола.

---

### Ф15. OOBESETTINGS после создания пользователя: обход OOBE в ответном файле — 2026-11-05

После §9.44 носитель грузится, проходят драйверы и OOBE, пользователь
создаётся, но первый вход падает с `OOBESETTINGS`. В ISO-режиме этот же шаг
закрывает `autounattend.xml` (`Microsoft-Windows-Shell-Setup` /
`LocalAccounts` / `OOBE`), а в WTG ответный файл содержал только
`WinRE-RecoveryAgent` — учётная запись создавалась «вручную» через OOBE, и на
съёмном носителе Windows 10 не доводит этот проход до конца.

**Решение владельца.** Не хардкодить имя учётки, а показывать в WTG тот же
диалог, что и в ISO (`WindowsOptionsPanel`), с включённым по умолчанию обходом
создания учётной записи. WinRE-фикс сохраняется.

**Состав ответного файла** (`WindowsToGoWriter::sysprepUnattendXml()`),
единственный путь — `Windows\System32\Sysprep\unattend.xml` (устаревший
`Windows\Panther\unattend.xml` по-прежнему удаляется):

1. `pass="oobeSystem"`, компонент `Microsoft-Windows-WinRE-RecoveryAgent`
   для `x86` и `amd64`, `UninstallWindowsRE=true` — без изменений (§9.44).
2. При `bypassOnlineAccount`: компонент `Microsoft-Windows-Shell-Setup`
   (`amd64`) с `UserAccounts/LocalAccounts/LocalAccount`
   (`wcm:action="add"`, `Group=Administrators`, пароль в открытом виде через
   `Password/Value` + `PlainText=true`) и `OOBE`
   (`HideOnlineAccountScreens`, `HideWirelessSetupInOOBE`, при
   `disableTelemetry` — `ProtectYourPC=3`).
3. XML собирается `QXmlStreamWriter` (имя учётки приходит из диалога и должно
   экранироваться), декларация — вручную в нижнем регистре, как у Rufus.
4. `WindowsUnattend::generate()` не переиспользуется: он добавляет проходы
   `windowsPE` и `specialize` с `RunSynchronousCommand`, а `windowsPE` в
   применённом образе не выполняется вовсе, `specialize` с командами ронял
   установку на 24H2 (§9.5).

**Контракт задания.** `WriteJob::unattendOptions` (`UnattendOptions`)
сериализуется только в `WriteMode::WindowsToGo` (ключ `"unattend"`: четыре поля —
`bypassOnlineAccount`, `localUsername`, `localPassword`, `disableTelemetry`).
В других режимах наличие ключа — ошибка `fromJson`; при включённом обходе
root-воркер дополнительно прогоняет `WindowsUnattend::validate()` (fail-closed).
Пароль в QSettings не пишется, но едет в JSON задания по stdin.

**UI (`MainWindow::prepareWindowsCustomization`).** Для WTG открывается
`WindowsOptionsPanel(options, parent, /*windowsToGo=*/true)`: заголовок
«Windows To Go: first start», скрыты группы «Remove requirements» (LabConfig) и
«SkuSiPolicy» — они относятся к Windows Setup, а не к применённому образу.
`bypassOnlineAccount` включён, `bypassHardwareChecks`/`applySkuSiPolicy`
принудительно выключены, пароль из ISO-диалога не переносится. Запоминается
только имя пользователя, флаги ISO-режима не меняются. В журнал пишется
«Windows To Go: the local account «%1» will be created at first start» либо
«… OOBE account creation is not bypassed».

**Тесты.** `tst_core`: `wtgUnattendRoundTrip`, `wtgUnattendOnlyInWindowsToGo`,
`wtgUnattendRejectsBadUsername`. `tst_wtg::sysprepUnattendBypassesOobeAccount` —
полный разбор XML (`QXmlStreamReader`), экранирование пароля `p&ss<1`,
отсутствие `LocalAccounts` при выключенном обходе, 7-bit ASCII. Сборка чистая,
`ctest` 20/20.

**Чек-лист проверки на железе (после перезаписи флешки):**

- [x] в журнале есть «Preparing the Windows first-run answer file...» и строка
      про созданную учётную запись;
- [x] на носителе в `Sysprep\unattend.xml` есть `LocalAccounts` и `OOBE`;
- [x] загрузиться, дождаться первого входа — `OOBESETTINGS` не появляется.

Подтверждено прогоном Windows 10 на железе.

---

### Ф16. Windows 11 подтверждена, эталон BCD и фикстура — 2026-11-06

**Прогон на железе.** Windows To Go с Windows 11 x64 загружается в UEFI и
доходит до рабочего стола. Вместе с Windows 10 режим считается проверенным на
обеих целевых версиях. Журнал — `docs/testing.md` (2026-11-06).

**Эталон Rufus.** С флешки, записанной Rufus 4.15 (Windows 11 26H2,
build 26300; GPT + UEFI, ESP 260 МиБ + MSR 128 МиБ + NTFS), снят эталонный
BCD.

**Вывод:** отдельный шаблон под Windows 11 **не нужен**. BCD от `bcdboot`
структурно совпадает с `BCD-RUFUS`; различия — только GUID объектов, раздела и
диска, байты device-элементов и подпись `12000004` («Windows 10» →
«Windows 11»). Всё остальное идентично, включая `16000009=00`,
`250000f3/f4/f5` как `REG_BINARY`, `FirmwareModified=1` и device-элементы
**88 байт**. Rufus берёт обычные загрузчики из `Windows\Boot\EFI`, а не
`EFI_EX` (MS2023) — lufus делает так же.

**Фикстура и тест.** `tests/data/wtg/BCD-win11.bin` (20 480 Б, sha256
`acd04ed5…`) — снятый эталон. Тест `tst_wtg::bcdTemplateMatchesWindows11Reference`
канонизирует `hivexml` шаблона и эталона: вычищаются `mtime`/`byte_runs`,
GUID заменяются на `{GUID}`, device-элементы — на `device:88` (длина
сохраняется: 92 байта валили загрузку, §9.43), `12000004\Windows N` →
`<edition>`. Отдельно фиксируется хеш эталона (защита от «починки» теста
правкой фикстуры) и невырожденность результата: 5 device-элементов,
`11000001`, путь `winload.efi`, размер > 4 КБ. Путь к данным —
`LUFUS_TEST_DATA_DIR` (`tests/CMakeLists.txt`).

**Предпроверка локального ISO** (Windows 11 25H2, build 26200): 6 редакций,
язык `ru-RU`, `install.wim` 6,2 ГБ, Pro — 23 137 553 407 Б, каталог
`Windows\Boot\EFI\ru-RU` есть (локаль загрузчика `ru-RU` валидна), критичные
файлы на месте. У Home/Education `DISPLAYNAME` — кириллица, поэтому имя
редакции в BCD упадёт в фоллбэк «Windows» (косметика); у Pro —
«Windows 11 Pro» (ASCII).

---

## 6. Файлы

### Новые

```
src/core/windows/WindowsToGoWriter.h
src/core/windows/WindowsToGoWriter.cpp
src/core/windows/BcdBuilder.h
src/core/windows/BcdBuilder.cpp
src/resources/windows/bcd/BCD-NEW
src/resources/windows/bcd/winload.hivex
src/resources/windows/bcd/BCD-RUFUS
src/resources/windows/bcd/winload-patch-rufus.hivex
src/resources/windows/bcd/README
tests/tst_wtg.cpp
tests/data/wtg/BCD-win11.bin
docs/plans/windows-to-go.md
```

### Изменяемые

```
src/core/Types.h, src/core/Types.cpp        — WriteMode::WindowsToGo
src/core/Job.h, src/core/Job.cpp            — поля, JSON, проверки
src/core/windows/WimTool.h/.cpp             — apply()
src/core/IsoExtractor.h/.cpp                 — extractSingleFile()
src/main.cpp                                 — ветка worker
src/ui/MainWindow.h/.cpp                     — режим, гейты, предупреждения
src/ui/ImageOptionsPanel.h/.cpp              — комбобокс редакций
src/resources/lufus.qrc                      — новые ресурсы
CMakeLists.txt, tests/CMakeLists.txt
default.nix, flake.nix, debian/control, packaging/docker/Dockerfile.deb
README.md, README_en.md, docs/usage*.md, docs/testing.md, AGENTS.md
src/resources/translations/lufus_ru.ts (+ .qm)
```

---

## 7. Риски и ограничения

1. **Проверка только на железе.** Полный apply и загрузка с USB требуют
   физического носителя ≥ 32 ГиБ — в CI невозможно. Проверено вручную на
   Windows 10 и Windows 11 (2026-11-06); включённый Secure Boot, ARM-образы и
   корпоративные LTSC — не проверялись.
2. **Вендорится GPL-3.0.** `BCD-NEW` и портированный скрипт — из BCD-SYS
   (GPL-3.0). Обязательна атрибуция (README в каталоге ресурса + заголовок
   исходника), как при вендоринге `uefi-ntfs.img` из Rufus.
3. **Новая зависимость.** `hivex`/`libhivex-bin` в пакетах; без неё режим WTG
   отключается с понятным пояснением (как сейчас у Windows-модификаций).
4. **Версия wimlib.** Нужен wimlib ≥ 1.13 (raw NTFS в `apply`). Проверяется в
   devShell.
5. **Мульти-редакционные ISO.** Читаются все редакции; применяется выбранная.
   Индекс сверяется повторно в worker — до записи на носитель.
6. **Secure Boot.** Не проверялось; WTG обычно требует отключения Secure Boot
   (как и в Rufus) — упоминается в документации.
7. **Версия Windows.** Ожидается Windows 10/11 x64; поведение ARM-образов и
   корпоративных LTSC не проверялось.

---

## 8. Чек-лист ручного прогона (владелец)

- [x] USB-носитель ≥ 32 ГиБ, GPT-разметка.
- [x] Образ Windows 10/11 (ISO) с `sources/install.wim`.
- [x] Режим «Windows To Go»: выбор образа → список редакций → выбор.
- [x] START → подтверждения → запись (стадии: разметка, ФС, apply, копирование
      загрузчика, BCD, проверка).
- [x] Носитель в UEFI-режиме загружает Windows (проверка в меню загрузки).
- [x] В Windows работает: сеть, звук, USB-порты, «Завершение работы»,
      перезагрузка без вынимания носителя.
- [x] Журнал прогона — в `docs/testing.md`.

Выполнено на Windows 10 и Windows 11 (2026-11-05/06).

---

## 9. Журнал проверок (2026-10-21)

Что проверено эмпирически, на реальных бинарниках и файлах:

| Проверка | Результат |
|---|---|
| `hivex` в закреплённых nixpkgs | есть, `hivex-1.3.24`; собран из кэша, `hivexsh`/`hivexml` работают |
| Флаги `hivexsh` | `hivexsh [-dfwu] [hivefile]`: `-w` — запись, `-f` — скрипт из файла, `-d` — отладка, `-u` — терпеть повреждения (man page) |
| Команды `hivexsh` | `add` (падает на существующем ключе), `cd` (абсолютные пути через `\`), `setval` (заменяет все значения, читает 2×n строк), `del`, `commit`; форматы `string:`, `dword:0x…`, `hex:<тип>:<байты>` |
| Шаблон `BCD-NEW` | 8192 Б, sha256 `887169c3…`, сигнатура `regf`; корень `NewStoreRoot`, `Description/KeyName = BCD00000001`, `Objects` **пуст** |
| Reg-merge BCD-SYS | `hivexregedit --merge --prefix BCD00000001` отрабатывает без ошибок; корень остаётся `NewStoreRoot`; объектная структура — в §3.6 |
| Значения BCD | `14000006`/`24000010` — `REG_MULTI_SZ` (тип 7) с GUID в фигурных скобках; `25000004` — `1e,00,…` (30 с); `23000003`/`23000006` — строки с GUID |
| Device-element | раскладка 92 байта — из исходника BCD-SYS (`update_device.sh`), порядок байт GUID совпадает с GPT |
| Порядок GUID в GPT | первые три поля — little-endian, последние два — big-endian (совпадает с `guid_bytes` в BCD-SYS) |

### 9.1 Журнал проверок фазы Ф0 (2026-10-22)

| Проверка | Результат |
|---|---|
| Сборка BCD из шаблона | `cp BCD-NEW` + подстановка плейсхолдеров + `hivexsh -w -f` → код возврата 0, без вывода |
| Совпадение с эталоном | все три объекта (WBM, Windows Boot Loader, Windows Resume Application) — **побайтно** совпадают с эталонным BCD BCD-SYS; корневой `Description`: `KeyName = BCD00000000`, `System = 1` |
| Ресурсы в qrc | `:/windows/bcd/BCD-NEW` и `:/windows/bcd/winload.hivex` извлекаются из бинаря байт-в-байт (sha256 совпадает с файлами) |
| Сборка и тесты | `cmake --build build` — чисто; `ctest` — 19/19 |
| Особенности `hivexsh` (уточнение §3.6) | `setval N` читает ровно 2×N следующих строк — пустые строки и комментарии между именем и значением ломают значение; `string:` — только 7-битный ASCII; `hex:` игнорирует не-hex символы (запятые допустимы) |

Уточнения к §3.6 и таблице Ф0 (найдены при сверке с эталоном):

- `22000002` загрузчика — `string:\Windows` (в плане было `Windows` без обратного
  слэша; в эталоне BCD-SYS — с ним);
- `%DISPLAY_ORDER%` — 80 байт: UTF-16LE строки «{guid}» + `00` (конец строки)
  + `00 00` (конец списка) — ровно как в эталоне;
- корневой `Description` (`KeyName = BCD00000000`, `System = 1`) тоже
  создаётся нашим скриптом — в BCD-SYS это делает `Linux/winload.sh`, а не
  reg-файл.

Что **не** проверено и требует прогона на железе:

- байт-в-байт совпадение нашего device-element с эталонным BCD, снятым с
  рабочего Windows To Go;
- приёмлемость собранного BCD загрузчиком Windows (загрузка по USB);
- поведение загрузчика с «висящими» ссылками: `14000006` (WBM → firmware-объект
  `{7ea2e1ac…}`, загрузчик → `{6efb52bf…}`, resume → `{1afa9c49…}`) и `24000010`
  (→ объект Windows Memory Diagnostic `{b2721d73…}`) ссылаются на объекты, не
  создаваемые в MVP; значения перенесены из эталона без изменений. **Решение
  владельца (2026-10-22): оставить как в эталоне**, проверить загрузку на железе;
- поведение apply на разделе NTFS, созданном `mkfs.ntfs` (нужен wimlib ≥ 1.13);
- перенос `hiberfil.sys`/объекта resume в практическом сценарии.

### 9.2 Журнал проверок фазы Ф1 (2026-10-22)

| Проверка | Результат |
|---|---|
| Сборка | `cmake --build build` — чисто |
| Тесты | `ctest` — 19/19; в `tst_core` +4 функции WTG (39 passed) |
| Переводы | `lufus_ru.ts` +5 строк (ошибки проверок WTG), `lrelease` — 705/705 finished |
| Порядок enum | `WindowsToGo` добавлен в конец `WriteMode` — сохранённые `QSettings["writeMode"]` (int) не смещаются |
| На железе | не проверялось (модельная фаза) |

---

## 10. Принятые решения по спорным местам

| Место | Решение | Почему |
|---|---|---|
| `%PRODUCT%` — имя редакции (элемент `12000004` загрузчика) | `WimImageInfo::displayName`, при пустом — `displayDescription` | Не требует разбора SOFTWARE-hive; в WIM лежит то же название («Windows 11 Pro»), что показывает Проводник |
| `%LOCALE%` — язык загрузчика (элемент `12000005`) | язык из WIM (`<LANGUAGES>`/`<DEFAULT_LANGUAGE>`), подтверждённый каталогом `Windows\Boot\EFI\<locale>`; fallback `en-US` | winload грузит `*.mui` именно по этой локали: при несовпадении с языком образа экран ошибки остаётся пустым |
| Объект Windows Resume Application | оставляем, как в эталоне | На «чистом» WTG `hiberfil.sys` нет — запись просто не используется; лишних пунктов в меню не создаёт |
| Минимальный носитель | 32 ГиБ | Порог владельца для WTG; меньше — нехватка места под Windows |
| Запас места | `contentSize + 300 МиБ (ESP) + 512 МиБ` | `contentSize` — суммарный объём файлов образа; запас на метаданные NTFS и разметку |
| Порядок загрузчиков `24000001` | список из одного GUID — загрузчик Windows | Для MVP единственный загрузчик |
| Версия wimlib | проверяется в devShell | `apply` на устройство требует wimlib ≥ 1.13 |

### 10.1. Уточнения по месту реализации

1. Байт-в-байт совпадение device-element с эталонным BCD, снятым с рабочего
   Windows To Go (в эталоне BCD-SYS разобран только исходник скрипта).
2. Поведение `wimlib-imagex apply` на разделе, созданном `mkfs.ntfs` (а не
   форматированном самой Windows).
3. Перенос `hiberfil.sys` и объекта resume в практическом сценарии: создаётся ли
   файл на носителе, нужен ли `hiberfil.sys` в корне раздела Windows.
4. Уточнение констант (32 ГиБ, 512 МиБ запаса) по факту первых прогонов.

---

## 11. Атрибуция

- **BCD-SYS** — Joseph P. Zeller, GPL-3.0: <https://github.com/jpz4085/BCD-SYS>
  (шаблон `Templates/BCD-NEW`, скрипты `Linux/winload.sh`,
  `Linux/update_device.sh`, `Templates/winload.reg`).
- **wintogo-creator** — langstsr-web, MIT: <https://github.com/langstsr-web/wintogo-creator>
  (референс по apply на несмонтированный раздел и по раскладке ESP/NTFS).
- **wimlib** — GNU LGPL, `wimlib-imagex apply`.
- **hivex** — LGPL, `hivexsh` (проверялась версия 1.3.24).
