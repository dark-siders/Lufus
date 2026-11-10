<?xml version="1.0" encoding="utf-8"?>
<!DOCTYPE TS>
<TS version="2.1" language="ru_RU">
<context>
    <name>DeviceSelector</name>
    <message>
        <location filename="../../ui/DeviceSelector.cpp" line="24"/>
        <source>confirmation required: %1</source>
        <translation>нужно подтверждение: %1</translation>
    </message>
</context>
<context>
    <name>Job</name>
    <message>
        <location filename="../../core/Job.cpp" line="208"/>
        <source>Job contains an unknown transformation type</source>
        <translation>Задание содержит неизвестный тип преобразования</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="226"/>
        <source>Job contains malformed transformation content</source>
        <translation>Задание содержит испорченное содержимое преобразования</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="238"/>
        <source>Job contains a registry value without a name</source>
        <translation>Задание содержит значение реестра без имени</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="251"/>
        <source>Job contains an unsafe transformation path</source>
        <translation>Задание содержит небезопасный путь преобразования</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="374"/>
        <source>Malformed job JSON: %1</source>
        <translation>Некорректный JSON задания: %1</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="408"/>
        <source>Job contains a malformed transformation</source>
        <translation>Задание содержит испорченное преобразование</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="428"/>
        <source>Windows unattend options are only supported in Windows To Go mode</source>
        <translation>Ответный файл Windows поддерживается только в режиме Windows To Go</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="432"/>
        <source>Job contains malformed Windows unattend options</source>
        <translation>Задание содержит испорченные параметры ответного файла Windows</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="447"/>
        <source>Job contains an unknown value</source>
        <translation>Задание содержит неизвестное значение</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="450"/>
        <source>Job contains an invalid device path</source>
        <translation>Задание содержит некорректный путь носителя</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="453"/>
        <source>Job does not specify an image path</source>
        <translation>Задание не задаёт путь образа</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="458"/>
        <source>Image transformations are only supported in ISO mode</source>
        <translation>Модификации образа поддерживаются только в режиме ISO</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="463"/>
        <source>Persistence is only supported in ISO mode</source>
        <translation>Persistence поддерживается только в режиме ISO</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="468"/>
        <source>Extended label is only supported in ISO and Non bootable modes</source>
        <translation>Расширенная метка поддерживается только в режимах ISO и Non bootable</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="473"/>
        <source>Random data option is only supported in erase mode</source>
        <translation>Случайные данные доступны только в режиме стирания</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="478"/>
        <source>Full format is only supported in ISO and Non bootable modes</source>
        <translation>Полное форматирование доступно только в режимах ISO и «Незагрузочный»</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="486"/>
        <source>Windows To Go requires GPT partitioning</source>
        <translation>Windows To Go требует разметки GPT</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="490"/>
        <source>Windows To Go requires UEFI target</source>
        <translation>Windows To Go требует цели UEFI</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="494"/>
        <source>Windows To Go requires a selected Windows edition</source>
        <translation>Windows To Go требует выбранной редакции Windows</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="508"/>
        <source>Windows To Go requires an absolute path to the staged Windows image</source>
        <translation>Windows To Go требует абсолютного пути к извлечённому образу Windows</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="512"/>
        <source>Windows To Go staged image path must not contain &apos;..&apos;</source>
        <translation>Путь к извлечённому образу Windows To Go не должен содержать «..»</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="520"/>
        <source>Unsupported logical sector size: %1</source>
        <translation>Неподдерживаемый размер логического сектора: %1</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="524"/>
        <source>Job reserves space for transformations but has none</source>
        <translation>Задание резервирует место под преобразования, но их не содержит</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="554"/>
        <source>Transformations are only supported for Windows images</source>
        <translation>Модификации поддерживаются только для образов Windows</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="565"/>
        <location filename="../../core/Job.cpp" line="570"/>
        <source>Transformation path is outside the allowed locations: %1</source>
        <translation>Путь модификации вне разрешённых расположений: %1</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="579"/>
        <source>Registry transformation must target sources/boot.wim: %1</source>
        <translation>Правка реестра возможна только в sources/boot.wim: %1</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="583"/>
        <source>Unsupported registry hive path: %1</source>
        <translation>Неподдерживаемый путь к файлу реестра: %1</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="586"/>
        <source>Unsupported registry key prefix: %1</source>
        <translation>Неподдерживаемый префикс ключа реестра: %1</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="589"/>
        <source>Unsupported registry key: %1</source>
        <translation>Неподдерживаемый ключ реестра: %1</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="592"/>
        <location filename="../../core/Job.cpp" line="611"/>
        <source>Transformation has fields that do not match its type: %1</source>
        <translation>У модификации есть поля, не соответствующие её типу: %1</translation>
    </message>
    <message>
        <location filename="../../core/Job.cpp" line="597"/>
        <source>Transformation has an invalid registry value name</source>
        <translation>У модификации недопустимое имя значения реестра</translation>
    </message>
</context>
<context>
    <name>SystemDiskFilter</name>
    <message>
        <location filename="../../core/SystemDiskFilter.cpp" line="57"/>
        <source>%1 and %2 more</source>
        <translation>%1 и ещё %2</translation>
    </message>
</context>
<context>
    <name>lufus</name>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="106"/>
        <source>bsdtar not found: install libarchive-tools</source>
        <translation>bsdtar не найден: установите libarchive-tools</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="138"/>
        <source>Failed to launch bsdtar: %1</source>
        <translation>Не удалось запустить bsdtar: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="145"/>
        <source>bsdtar did not finish within 30 minutes</source>
        <translation>bsdtar не завершился за 30 минут</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="151"/>
        <source>bsdtar exited with code %1: %2</source>
        <translation>bsdtar завершился с кодом %1: %2</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="186"/>
        <location filename="../../core/IsoExtractor.cpp" line="587"/>
        <location filename="../../core/IsoExtractor.cpp" line="1103"/>
        <source>7z is not installed</source>
        <translation>7z не установлен</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="211"/>
        <location filename="../../core/IsoExtractor.cpp" line="632"/>
        <location filename="../../core/IsoExtractor.cpp" line="1121"/>
        <source>Failed to launch 7z: %1</source>
        <translation>Не удалось запустить 7z: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="218"/>
        <location filename="../../core/IsoExtractor.cpp" line="645"/>
        <location filename="../../core/IsoExtractor.cpp" line="1129"/>
        <source>7z did not finish within 30 minutes</source>
        <translation>7z не завершился за 30 минут</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="229"/>
        <source>7z exited with code %1</source>
        <translation>7z завершился с кодом %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="262"/>
        <source>Failed to create the libarchive object</source>
        <translation>Не удалось создать объект libarchive</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="274"/>
        <source>libarchive could not open the image: %1</source>
        <translation>libarchive не открыл образ: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="282"/>
        <source>Failed to create the libarchive destination</source>
        <translation>Не удалось создать приёмник libarchive</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="320"/>
        <source>Skipped unsafe path in image: %1</source>
        <translation>Пропущен небезопасный путь в образе: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="339"/>
        <source>Skipped hard link %1 (target %2 is missing)</source>
        <translation>Пропущена жёсткая ссылка %1 (цель %2 отсутствует)</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="349"/>
        <location filename="../../core/IsoExtractor.cpp" line="362"/>
        <source>Failed to copy hard link %1</source>
        <translation>Не удалось скопировать жёсткую ссылку %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="386"/>
        <source>Files extracted: %1</source>
        <translation>Извлечено файлов: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="399"/>
        <source>Skipped symbolic link %1: %2</source>
        <translation>Пропущена символическая ссылка %1: %2</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="406"/>
        <source>Failed to create %1: %2</source>
        <translation>Не удалось создать %1: %2</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="424"/>
        <source>Write error for %1: %2</source>
        <translation>Ошибка записи %1: %2</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="442"/>
        <source>Failed to finalise write for %1: %2</source>
        <translation>Не удалось завершить запись %1: %2</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="453"/>
        <source>Skipped %1 symbolic link(s): the destination file system does not support them</source>
        <translation>Пропущено символических ссылок: %1 — файловая система носителя их не поддерживает</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="459"/>
        <source>Reading the image was interrupted: %1</source>
        <translation>Чтение образа прервано: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="591"/>
        <source>wimlib-imagex not found: install wimlib (required for WIM splitting on FAT32)</source>
        <translation>wimlib-imagex не найден: установите wimlib (нужен для разбиения WIM на FAT32)</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="600"/>
        <location filename="../../core/IsoExtractor.cpp" line="619"/>
        <source>Failed to create a temporary directory for WIM splitting</source>
        <translation>Не удалось создать временный каталог для разбиения WIM</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="607"/>
        <source>Not enough free space to split %1: about %2 MiB is required, but only %3 MiB is available in %4</source>
        <translation>Недостаточно свободного места для разбиения %1: нужно около %2 МБ, а в %4 доступно только %3 МБ</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="625"/>
        <source>Extracting %1 for splitting...</source>
        <translation>Извлечение %1 для разбиения…</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="649"/>
        <location filename="../../core/IsoExtractor.cpp" line="1136"/>
        <source>Failed to extract %1: %2</source>
        <translation>Не удалось извлечь %1: %2</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="656"/>
        <source>The extracted %1 was not found</source>
        <translation>Извлечённый %1 не найден</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="662"/>
        <source>Splitting %1 (%2 MiB) into parts...</source>
        <translation>Разбиение %1 (%2 МБ) на части…</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="667"/>
        <source>Failed to create the sources directory on the device</source>
        <translation>Не удалось создать каталог sources на носителе</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="685"/>
        <source>Failed to launch wimlib-imagex: %1</source>
        <translation>Не удалось запустить wimlib-imagex: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="697"/>
        <source>WIM splitting cancelled</source>
        <translation>Разбиение WIM отменено</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="700"/>
        <source>wimlib-imagex split did not finish within 60 minutes</source>
        <translation>wimlib-imagex split не завершился за 60 минут</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="704"/>
        <source>wimlib-imagex split failed: %1</source>
        <translation>Сбой wimlib-imagex split: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="714"/>
        <source>  %1 (%2 MiB)</source>
        <translation>  %1 (%2 МБ)</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="764"/>
        <location filename="../../core/IsoExtractor.cpp" line="969"/>
        <source>Failed to create destination directory: %1</source>
        <translation>Не удалось создать каталог назначения: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="786"/>
        <source>%1 is larger than 4 GiB; it will be split into .swm parts for FAT32</source>
        <translation>%1 больше 4 ГБ; он будет разбит на части .swm для FAT32</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="794"/>
        <source>Failed to change directory to %1</source>
        <translation>Не удалось перейти в каталог %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="842"/>
        <source>Cannot extract the UDF image (7z failed): %1</source>
        <translation>Не удалось распаковать UDF-образ (сбой 7z): %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="872"/>
        <source>libarchive extracted 0 files (prefix %1), trying bsdtar</source>
        <translation>libarchive извлёк 0 файлов (префикс %1), пробую bsdtar</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="885"/>
        <source>libarchive failed (%1), trying bsdtar</source>
        <translation>libarchive не справился (%1), пробую bsdtar</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="899"/>
        <source>bsdtar extracted 0 files for prefix %1, trying p7zip</source>
        <translation>bsdtar извлёк 0 файлов для префикса %1, пробую p7zip</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="963"/>
        <source>Invalid path inside the image: %1</source>
        <translation>Недопустимый путь внутри образа: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="1019"/>
        <source>Failed to create %1</source>
        <translation>Не удалось создать %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="1039"/>
        <source>libarchive: %1</source>
        <translation>libarchive: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="1045"/>
        <source>Failed to write %1</source>
        <translation>Не удалось записать %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="1080"/>
        <source>libarchive did not find %1, trying 7z</source>
        <translation>libarchive не нашёл %1, пробуем 7z</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="1084"/>
        <source>libarchive failed (%1), trying 7z</source>
        <translation>libarchive завершился с ошибкой (%1), пробуем 7z</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="1089"/>
        <source>libarchive could not open the image, trying 7z</source>
        <translation>libarchive не смог открыть образ, пробуем 7z</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="1111"/>
        <source>Failed to create a temporary directory for %1</source>
        <translation>Не удалось создать временный каталог для %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="1149"/>
        <source>7z did not extract %1</source>
        <translation>7z не извлёк %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="1157"/>
        <source>Failed to move %1 to %2</source>
        <translation>Не удалось переместить %1 в %2</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="1169"/>
        <source>Extracted %1 (%2 bytes) with 7z</source>
        <translation>Извлечено %1 (%2 байт) с помощью 7z</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="242"/>
        <source>Contents extracted with 7z</source>
        <translation>Содержимое извлечено с помощью 7z</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="914"/>
        <source>Extraction failed. libarchive: %1. bsdtar: %2. 7z: %3</source>
        <translation>Извлечение не удалось. libarchive: %1. bsdtar: %2. 7z: %3</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="912"/>
        <source>Extraction failed: %1</source>
        <translation>Извлечение не удалось: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="90"/>
        <location filename="../../core/IsoExtractor.cpp" line="298"/>
        <location filename="../../core/IsoExtractor.cpp" line="357"/>
        <location filename="../../core/IsoExtractor.cpp" line="420"/>
        <location filename="../../core/IsoExtractor.cpp" line="642"/>
        <location filename="../../core/IsoExtractor.cpp" line="1031"/>
        <source>Extraction cancelled</source>
        <translation>Распаковка отменена</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="921"/>
        <source>Contents extracted with bsdtar</source>
        <translation>Содержимое извлечено через bsdtar</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="923"/>
        <source>Contents extracted with bsdtar (prefix %1)</source>
        <translation>Содержимое распаковано через bsdtar (префикс %1)</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="934"/>
        <source>Files extracted: %1, size: %2 bytes, method: %3</source>
        <translation>Извлечено файлов: %1, размер: %2 байт, метод: %3</translation>
    </message>
    <message>
        <location filename="../../core/MountGuard.cpp" line="25"/>
        <source>Utility %1 not found</source>
        <translation>Утилита %1 не найдена</translation>
    </message>
    <message>
        <location filename="../../core/MountGuard.cpp" line="34"/>
        <source>Failed to launch %1: %2</source>
        <translation>Не удалось запустить %1: %2</translation>
    </message>
    <message>
        <location filename="../../core/MountGuard.cpp" line="42"/>
        <source>%1 did not finish</source>
        <translation>%1 не завершился</translation>
    </message>
    <message>
        <location filename="../../core/MountGuard.cpp" line="48"/>
        <source>%1: %2</source>
        <translation>%1: %2</translation>
    </message>
    <message>
        <location filename="../../core/MountGuard.cpp" line="113"/>
        <source>Unmounted: %1</source>
        <translation>Размонтировано: %1</translation>
    </message>
    <message>
        <location filename="../../core/MountGuard.cpp" line="125"/>
        <source>Device is busy: %1</source>
        <translation>Носитель занят: %1</translation>
    </message>
    <message>
        <location filename="../../core/MountGuard.cpp" line="130"/>
        <source>Mount point %1 is a system mount, refusing to unmount</source>
        <translation>Точка монтирования %1 является системной, отмонтирование запрещено</translation>
    </message>
    <message>
        <location filename="../../core/MountGuard.cpp" line="162"/>
        <source>Failed to create directory %1</source>
        <translation>Не удалось создать каталог %1</translation>
    </message>
    <message>
        <location filename="../../core/MountGuard.cpp" line="186"/>
        <source>Failed to mount %1</source>
        <translation>Не удалось смонтировать %1</translation>
    </message>
    <message>
        <location filename="../../core/MountGuard.cpp" line="191"/>
        <source>Mounted: %1 -&gt; %2 (%3)</source>
        <translation>Смонтировано: %1 -&gt; %2 (%3)</translation>
    </message>
    <message>
        <location filename="../../core/MountGuard.cpp" line="203"/>
        <source>Device is still mounted: %1</source>
        <translation>Носитель всё ещё смонтирован: %1</translation>
    </message>
    <message>
        <location filename="../../core/MountGuard.cpp" line="233"/>
        <source>Failed to create a temporary mount directory under %1</source>
        <translation>Не удалось создать временный каталог монтирования в %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="57"/>
        <source>device returned 0 bytes</source>
        <translation>устройство вернуло 0 байт</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="107"/>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="185"/>
        <source>partition did not appear in the system: %1</source>
        <translation>раздел не появился в системе: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="404"/>
        <source>Invalid partition index: %1</source>
        <translation>Некорректный индекс раздела: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="164"/>
        <location filename="../../core/IsoWriter.cpp" line="214"/>
        <location filename="../../core/IsoWriter.cpp" line="256"/>
        <location filename="../../core/IsoWriter.cpp" line="428"/>
        <source>Failed to open device for writing: %1</source>
        <translation>Не удалось открыть носитель для записи: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="445"/>
        <location filename="../../core/RawWriter.cpp" line="301"/>
        <location filename="../../core/RawWriter.cpp" line="347"/>
        <location filename="../../core/SecureErase.cpp" line="145"/>
        <location filename="../../core/SecureErase.cpp" line="177"/>
        <location filename="../../core/WriteVerifier.cpp" line="64"/>
        <source>Device identity mismatch: %1</source>
        <translation>Идентичность устройства не совпадает: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="600"/>
        <source>Failed to build the partition table</source>
        <translation>Не удалось собрать таблицу разделов</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="612"/>
        <source>Job is not in ISO mode</source>
        <translation>Задание не в режиме ISO</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="951"/>
        <location filename="../../core/IsoWriter.cpp" line="616"/>
        <source>Image not found: %1</source>
        <translation>Образ не найден: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="622"/>
        <source>Device not found: %1</source>
        <translation>Носитель не найден: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="627"/>
        <location filename="../../core/IsoWriter.cpp" line="1351"/>
        <source>Failed to determine device size: %1</source>
        <translation>Не удалось определить размер носителя: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="645"/>
        <source>Device is too small: about %1 MB needed, %2 MB available</source>
        <translation>Носитель слишком мал: нужно около %1 МБ, доступно %2 МБ</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="680"/>
        <location filename="../../core/IsoWriter.cpp" line="1321"/>
        <location filename="../../core/windows/BcdBcdboot.cpp" line="204"/>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="236"/>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="942"/>
        <source>Write cancelled</source>
        <translation>Запись отменена</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="693"/>
        <source>Reading image: %1</source>
        <translation>Чтение образа: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="710"/>
        <source>ISO9660 image: label «%1», size %2 bytes, bootable: %3</source>
        <translation>Образ ISO9660: метка «%1», размер %2 байт, загрузочный: %3</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="711"/>
        <source>no label</source>
        <translation>без метки</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="713"/>
        <source>yes</source>
        <translation>да</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="713"/>
        <source>no</source>
        <translation>нет</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="723"/>
        <source>Failed to determine device size</source>
        <translation>Не удалось определить размер носителя</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="742"/>
        <location filename="../../core/IsoWriter.cpp" line="1362"/>
        <source>Warning: %1</source>
        <translation>Предупреждение: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="753"/>
        <location filename="../../core/IsoWriter.cpp" line="1383"/>
        <source>Unmounting device %1</source>
        <translation>Размонтирование носителя %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="805"/>
        <source>Partition table written (%1, %2 bytes)</source>
        <translation>Таблица разделов записана (%1, %2 байт)</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="806"/>
        <source>GPT</source>
        <translation>GPT</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="806"/>
        <source>MBR</source>
        <translation>MBR</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1233"/>
        <source>Warning: failed to flush partition data to the device</source>
        <translation>Предупреждение: не удалось сбросить данные раздела на носитель</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1271"/>
        <source>Partition %1 ready: %2</source>
        <translation>Раздел %1 готов: %2</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1274"/>
        <source>Image has no EFI directory: UEFI boot may not work</source>
        <translation>В образе нет каталога EFI: загрузка UEFI может не работать</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1275"/>
        <source>Warning: image has no EFI directory, UEFI boot may not work</source>
        <translation>Предупреждение: в образе нет каталога EFI, загрузка UEFI может не работать</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1280"/>
        <location filename="../../core/IsoWriter.cpp" line="1539"/>
        <source>Flushing device buffers</source>
        <translation>Сброс буферов носителя</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1287"/>
        <source>Done: %1 partitions, %2 bytes written</source>
        <translation>Готово: разделов %1, записано %2 байт</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1418"/>
        <source>Partition table created</source>
        <translation>Таблица разделов создана</translation>
    </message>
    <message>
        <location filename="../../core/BootConfigPatcher.cpp" line="238"/>
        <source>Patched boot config: %1</source>
        <translation>Загрузочный конфиг исправлен: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="518"/>
        <source>Cancelled</source>
        <translation>Отменено</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="527"/>
        <source>Failed to create directory: %1</source>
        <translation>Не удалось создать каталог: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="535"/>
        <source>Failed to copy %1 to %2</source>
        <translation>Не удалось скопировать %1 в %2</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="992"/>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1785"/>
        <source>Unmounting the device...</source>
        <translation>Размонтирование носителя...</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1046"/>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1066"/>
        <source>Extracting %1 from the image...</source>
        <translation>Извлечение %1 из образа...</translation>
    </message>
</context>
<context>
    <name>lufus::AboutDialog</name>
    <message>
        <location filename="../../ui/AboutDialog.cpp" line="15"/>
        <source>About</source>
        <translation>О программе</translation>
    </message>
    <message>
        <location filename="../../ui/AboutDialog.cpp" line="26"/>
        <source>Native Linux utility: writes ISO and IMG images to USB drives, lets you pick an MBR or GPT partition scheme, a BIOS or UEFI target system, a FAT32, NTFS, ext4 or exFAT filesystem, and can also check a drive for bad blocks.</source>
        <translation>Нативная утилита для Linux: записывает образы ISO и IMG на USB-накопители, позволяет выбрать схему разделов MBR или GPT, целевую систему BIOS или UEFI, файловую систему FAT32, NTFS, ext4 или exFAT, а также проверять накопитель на битые блоки.</translation>
    </message>
    <message>
        <location filename="../../ui/AboutDialog.cpp" line="30"/>
        <source>Details</source>
        <translation>Подробности</translation>
    </message>
    <message>
        <location filename="../../ui/AboutDialog.cpp" line="33"/>
        <source>Version: %1</source>
        <translation>Версия: %1</translation>
    </message>
    <message>
        <location filename="../../ui/AboutDialog.cpp" line="34"/>
        <source>Build: Qt %1</source>
        <translation>Сборка: Qt %1</translation>
    </message>
    <message>
        <location filename="../../ui/AboutDialog.cpp" line="35"/>
        <source>License: GPL-3.0-or-later</source>
        <translation>Лицензия: GPL-3.0-or-later</translation>
    </message>
    <message>
        <location filename="../../ui/AboutDialog.cpp" line="39"/>
        <source>UI layout matches Rufus, but project is not affiliated with Rufus, logo and name are original.</source>
        <translation>Компоновка интерфейса повторяет Rufus, но проект не связан с Rufus, логотип и название собственные.</translation>
    </message>
</context>
<context>
    <name>lufus::AutorunFiles</name>
    <message>
        <location filename="../../core/AutorunFiles.cpp" line="54"/>
        <source>icon resource is missing</source>
        <translation>ресурс иконки отсутствует</translation>
    </message>
</context>
<context>
    <name>lufus::BcdBcdboot</name>
    <message>
        <location filename="../../core/windows/BcdBcdboot.cpp" line="31"/>
        <location filename="../../core/windows/BcdBcdboot.cpp" line="94"/>
        <source>WIM path is empty</source>
        <translation>Путь к WIM не задан</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBcdboot.cpp" line="35"/>
        <source>Invalid WIM image index</source>
        <translation>Неверный номер образа WIM</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBcdboot.cpp" line="39"/>
        <source>Destination directory is empty</source>
        <translation>Каталог назначения не задан</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBcdboot.cpp" line="44"/>
        <source>Failed to create directory</source>
        <translation>Не удалось создать каталог</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBcdboot.cpp" line="54"/>
        <source>Failed to extract bcdboot.exe from WIM: %1</source>
        <translation>Не удалось извлечь bcdboot.exe из WIM: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBcdboot.cpp" line="68"/>
        <source>Failed to prepare bcdboot.exe</source>
        <translation>Не удалось подготовить bcdboot.exe</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBcdboot.cpp" line="79"/>
        <source>bcdboot.exe was not extracted</source>
        <translation>bcdboot.exe не был извлечён</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBcdboot.cpp" line="98"/>
        <source>Windows and ESP mount points are required</source>
        <translation>Нужны точки монтирования Windows и ESP</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBcdboot.cpp" line="103"/>
        <source>Windows mount point does not exist</source>
        <translation>Точка монтирования Windows не существует</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBcdboot.cpp" line="108"/>
        <source>ESP mount point does not exist</source>
        <translation>Точка монтирования ESP не существует</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBcdboot.cpp" line="115"/>
        <source>wine is not installed (required to run bcdboot.exe)</source>
        <translation>wine не установлен (нужен для запуска bcdboot.exe)</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBcdboot.cpp" line="123"/>
        <source>Failed to create temporary directory</source>
        <translation>Не удалось создать временный каталог</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBcdboot.cpp" line="153"/>
        <source>Extracted bcdboot.exe from WIM</source>
        <translation>bcdboot.exe извлечён из WIM</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBcdboot.cpp" line="171"/>
        <source>Mapped Windows to C: and ESP to S: for bcdboot</source>
        <translation>Windows смонтирован как C:, ESP как S: для bcdboot</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBcdboot.cpp" line="184"/>
        <source>Running bcdboot...</source>
        <translation>Запуск bcdboot...</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBcdboot.cpp" line="196"/>
        <source>Failed to start wine/bcdboot</source>
        <translation>Не удалось запустить wine/bcdboot</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBcdboot.cpp" line="218"/>
        <source>bcdboot failed with exit code %1: %2</source>
        <translation>bcdboot завершился с кодом %1: %2</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBcdboot.cpp" line="225"/>
        <source>bcdboot completed successfully</source>
        <translation>bcdboot выполнен успешно</translation>
    </message>
</context>
<context>
    <name>lufus::BcdBuilder</name>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="169"/>
        <source>The value is empty</source>
        <translation>Значение пусто</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="173"/>
        <source>Only 7-bit ASCII without control characters is supported: %1</source>
        <translation>Поддерживается только 7-битный ASCII без управляющих символов: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="179"/>
        <source>The value must not contain placeholders: %1</source>
        <translation>Значение не должно содержать плейсхолдеры: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="202"/>
        <source>hivexsh not found: Windows To Go boot configuration is unavailable</source>
        <translation>hivexsh не найден: настройка загрузки Windows To Go недоступна</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="414"/>
        <location filename="../../core/windows/BcdBuilder.cpp" line="467"/>
        <source>The device element requires 16-byte partition and disk GUIDs</source>
        <translation>Для device-element нужны 16-байтовые GUID раздела и диска</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="315"/>
        <location filename="../../core/windows/BcdBuilder.cpp" line="496"/>
        <location filename="../../core/windows/BcdBuilder.cpp" line="526"/>
        <source>Invalid loader GUID: %1</source>
        <translation>Некорректный GUID загрузчика: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="516"/>
        <source>Failed to read the BCD script template: %1</source>
        <translation>Не удалось прочитать шаблон скрипта BCD: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="320"/>
        <location filename="../../core/windows/BcdBuilder.cpp" line="530"/>
        <source>Invalid resume GUID: %1</source>
        <translation>Некорректный GUID resume: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="79"/>
        <source>hivexsh terminated abnormally</source>
        <translation>hivexsh завершился аварийно</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="243"/>
        <source>The BCD element name is empty</source>
        <translation>Имя элемента BCD пустое</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="256"/>
        <source>BCD element %1\%2 is missing</source>
        <translation>Элемент BCD %1\%2 отсутствует</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="304"/>
        <source>BCD element %1\%2 has no value</source>
        <translation>Элемент BCD %1\%2 не имеет значения</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="349"/>
        <location filename="../../core/windows/BcdBuilder.cpp" line="423"/>
        <source>The BCD element %1 is missing: %2</source>
        <translation>Элемент BCD %1 отсутствует: %2</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="357"/>
        <source>The BCD element %1 points to %2 instead of %3</source>
        <translation>Элемент BCD %1 указывает на %2 вместо %3</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="373"/>
        <source>The BCD element Windows Boot Manager/24000001 is missing: %1</source>
        <translation>Элемент BCD Windows Boot Manager/24000001 отсутствует: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="384"/>
        <source>The BCD element Windows Boot Manager/24000001 does not list the boot loader object</source>
        <translation>Элемент BCD Windows Boot Manager/24000001 не содержит объект загрузчика</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="429"/>
        <source>The BCD element %1 has %2 bytes instead of %3</source>
        <translation>Элемент BCD %1 занимает %2 байт вместо %3</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="437"/>
        <source>The BCD element %1 points to another device</source>
        <translation>Элемент BCD %1 указывает на другое устройство</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="577"/>
        <source>Unresolved placeholder in the BCD script: %1</source>
        <translation>Неподставленный плейсхолдер в скрипте BCD: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="595"/>
        <source>The output hive path is empty</source>
        <translation>Пустой путь к выходному hive</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="607"/>
        <source>Failed to read the BCD template: %1</source>
        <translation>Не удалось прочитать шаблон BCD: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="614"/>
        <source>The BCD template is not a registry hive: %1</source>
        <translation>Шаблон BCD не является registry hive: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="620"/>
        <source>Failed to create the directory for %1</source>
        <translation>Не удалось создать каталог для %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="627"/>
        <location filename="../../core/windows/BcdBuilder.cpp" line="634"/>
        <source>Failed to write the BCD hive: %1</source>
        <translation>Не удалось записать BCD hive: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="650"/>
        <source>Failed to write the BCD script: %1</source>
        <translation>Не удалось записать скрипт BCD: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="658"/>
        <source>Building the BCD with hivexsh...</source>
        <translation>Сборка BCD с помощью hivexsh...</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="66"/>
        <location filename="../../core/windows/BcdBuilder.cpp" line="666"/>
        <source>Failed to launch hivexsh: %1</source>
        <translation>Не удалось запустить hivexsh: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="678"/>
        <source>Cancelled</source>
        <translation>Отменено</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="75"/>
        <location filename="../../core/windows/BcdBuilder.cpp" line="685"/>
        <source>hivexsh did not finish in time</source>
        <translation>hivexsh не завершился вовремя</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="696"/>
        <source>hivexsh exited with code %1</source>
        <translation>hivexsh завершился с кодом %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="700"/>
        <source>BCD build failed: %1</source>
        <translation>Сборка BCD не удалась: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="704"/>
        <source>hivexsh did not produce a BCD hive: %1</source>
        <translation>hivexsh не создал BCD hive: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="732"/>
        <source>The boot configuration has inconsistent references: %1</source>
        <translation>Конфигурация загрузки содержит несогласованные ссылки: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="739"/>
        <source>BCD references verified (loader, resume, boot order)</source>
        <translation>Ссылки BCD проверены (загрузчик, resume, порядок загрузки)</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="744"/>
        <source>BCD built (%1 bytes)</source>
        <translation>BCD собран (%1 байт)</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="211"/>
        <location filename="../../core/windows/BcdBuilder.cpp" line="238"/>
        <source>Invalid BCD object GUID: %1</source>
        <translation>Некорректный GUID объекта BCD: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="224"/>
        <source>BCD object {%1} is missing</source>
        <translation>Объект BCD {%1} отсутствует</translation>
    </message>
    <message>
        <location filename="../../core/windows/BcdBuilder.cpp" line="718"/>
        <source>The boot configuration references a missing BCD object: %1</source>
        <translation>Конфигурация загрузки ссылается на отсутствующий объект BCD: %1</translation>
    </message>
</context>
<context>
    <name>lufus::BlockCheckDialog</name>
    <message>
        <location filename="../../ui/BlockCheckDialog.cpp" line="111"/>
        <source>Check device for bad blocks</source>
        <translation>Проверить носитель на битые блоки</translation>
    </message>
    <message>
        <location filename="../../ui/BlockCheckDialog.cpp" line="114"/>
        <source>Device: —</source>
        <translation>Носитель: —</translation>
    </message>
    <message>
        <location filename="../../ui/BlockCheckDialog.cpp" line="117"/>
        <source>Non-destructive mode (read-only)</source>
        <translation>Неразрушающий режим (только чтение)</translation>
    </message>
    <message>
        <location filename="../../ui/BlockCheckDialog.cpp" line="118"/>
        <source>Without this option blocks are overwritten with a test pattern; the check erases all data on the device</source>
        <translation>Без этой опции блоки перезаписываются тестовым шаблоном; проверка стирает все данные на носителе</translation>
    </message>
    <message>
        <location filename="../../ui/BlockCheckDialog.cpp" line="129"/>
        <source>Ready to check</source>
        <translation>Готово к проверке</translation>
    </message>
    <message>
        <location filename="../../ui/BlockCheckDialog.cpp" line="134"/>
        <source>Check</source>
        <translation>Проверить</translation>
    </message>
    <message>
        <location filename="../../ui/BlockCheckDialog.cpp" line="135"/>
        <source>Stop</source>
        <translation>Остановить</translation>
    </message>
    <message>
        <location filename="../../ui/BlockCheckDialog.cpp" line="187"/>
        <source>Device: %1</source>
        <translation>Носитель: %1</translation>
    </message>
    <message>
        <location filename="../../ui/BlockCheckDialog.cpp" line="187"/>
        <source>—</source>
        <translation>—</translation>
    </message>
    <message>
        <location filename="../../ui/BlockCheckDialog.cpp" line="201"/>
        <source>No device selected</source>
        <translation>Носитель не выбран</translation>
    </message>
    <message>
        <location filename="../../ui/BlockCheckDialog.cpp" line="220"/>
        <source>Destructive check in progress: device will be overwritten</source>
        <translation>Идёт разрушающая проверка: носитель будет перезаписан</translation>
    </message>
    <message>
        <location filename="../../ui/BlockCheckDialog.cpp" line="221"/>
        <source>Read-only check in progress</source>
        <translation>Идёт проверка только на чтение</translation>
    </message>
    <message>
        <location filename="../../ui/BlockCheckDialog.cpp" line="250"/>
        <source>Stopping...</source>
        <translation>Остановка...</translation>
    </message>
    <message>
        <location filename="../../ui/BlockCheckDialog.cpp" line="265"/>
        <source>Check failed: %1</source>
        <translation>Проверка не удалась: %1</translation>
    </message>
    <message>
        <location filename="../../ui/BlockCheckDialog.cpp" line="274"/>
        <source>No bad blocks found: %1 blocks checked</source>
        <translation>Битых блоков нет: проверено блоков — %1</translation>
    </message>
    <message>
        <location filename="../../ui/BlockCheckDialog.cpp" line="276"/>
        <source>Check %1: no bad blocks, %2 blocks checked</source>
        <translation>Проверка %1: битых блоков нет, проверено блоков — %2</translation>
    </message>
    <message>
        <location filename="../../ui/BlockCheckDialog.cpp" line="281"/>
        <source>Bad blocks: %1 of %2, first at offset %3</source>
        <translation>Битых блоков: %1 из %2, первый по смещению %3</translation>
    </message>
    <message>
        <location filename="../../ui/BlockCheckDialog.cpp" line="285"/>
        <source>Check %1: bad blocks %2, first at offset %3 bytes</source>
        <translation>Проверка %1: битых блоков %2, первый по смещению %3 байт</translation>
    </message>
    <message>
        <location filename="../../ui/BlockCheckDialog.cpp" line="291"/>
        <source>Read speed: %1</source>
        <translation>Скорость чтения: %1</translation>
    </message>
</context>
<context>
    <name>lufus::BlockChecker</name>
    <message>
        <location filename="../../core/BlockChecker.cpp" line="58"/>
        <source>No device selected</source>
        <translation>Носитель не выбран</translation>
    </message>
    <message>
        <location filename="../../core/BlockChecker.cpp" line="64"/>
        <source>Failed to determine device size: %1</source>
        <translation>Не удалось определить размер носителя: %1</translation>
    </message>
    <message>
        <location filename="../../core/BlockChecker.cpp" line="70"/>
        <source>Device is smaller than a single block to check</source>
        <translation>Носитель меньше одного проверяемого блока</translation>
    </message>
    <message>
        <location filename="../../core/BlockChecker.cpp" line="101"/>
        <source>Failed to open device: %1</source>
        <translation>Не удалось открыть носитель: %1</translation>
    </message>
</context>
<context>
    <name>lufus::BootloaderInstaller</name>
    <message>
        <location filename="../../core/BootloaderInstaller.cpp" line="25"/>
        <source>BIOS bootloader is only installed for the BIOS target</source>
        <translation>BIOS-загрузчик устанавливается только для целевой системы BIOS</translation>
    </message>
    <message>
        <location filename="../../core/BootloaderInstaller.cpp" line="29"/>
        <source>BIOS bootloader install requires FAT32</source>
        <translation>Для установки BIOS-загрузчика требуется FAT32</translation>
    </message>
    <message>
        <location filename="../../core/BootloaderInstaller.cpp" line="36"/>
        <source>No supported BIOS bootloader found in the image (Syslinux/isolinux/grub)</source>
        <translation>В образе не найден поддерживаемый BIOS-загрузчик (Syslinux/isolinux/grub)</translation>
    </message>
    <message>
        <location filename="../../core/BootloaderInstaller.cpp" line="163"/>
        <source>Bootloader directory not found: skipping bootloader modules</source>
        <translation>Каталог загрузчика не найден: модули загрузчика пропускаются</translation>
    </message>
    <message>
        <location filename="../../core/BootloaderInstaller.cpp" line="148"/>
        <location filename="../../core/BootloaderInstaller.cpp" line="171"/>
        <source>Preparing %1 in %2 for %3</source>
        <translation>Подготовка %1 в %2 для %3</translation>
    </message>
    <message>
        <location filename="../../core/BootloaderInstaller.cpp" line="40"/>
        <source>Unsupported BIOS bootloader: %1</source>
        <translation>Неподдерживаемый BIOS-загрузчик: %1</translation>
    </message>
    <message>
        <location filename="../../core/BootloaderInstaller.cpp" line="140"/>
        <source>GRUB boot directory not found: skipping bootloader</source>
        <translation>Каталог загрузчика GRUB не найден: загрузчик не устанавливается</translation>
    </message>
    <message>
        <location filename="../../core/BootloaderInstaller.cpp" line="179"/>
        <source>Warning: syslinux is not installed: legacy BIOS boot will not be available</source>
        <translation>Предупреждение: syslinux не установлен: загрузка в режиме legacy BIOS будет недоступна</translation>
    </message>
    <message>
        <location filename="../../core/BootloaderInstaller.cpp" line="250"/>
        <source>GRUB directory not found in partition root</source>
        <translation>Каталог GRUB не найден в корне раздела</translation>
    </message>
    <message>
        <location filename="../../core/BootloaderInstaller.cpp" line="278"/>
        <source>Warning: failed to copy GRUB configuration</source>
        <translation>Предупреждение: не удалось скопировать конфигурацию GRUB</translation>
    </message>
    <message>
        <location filename="../../core/BootloaderInstaller.cpp" line="307"/>
        <source>GRUB BIOS boot sector installed on %1</source>
        <translation>Загрузочный сектор GRUB BIOS установлен на %1</translation>
    </message>
    <message>
        <location filename="../../core/BootloaderInstaller.cpp" line="332"/>
        <source>Syslinux boot sector installed on %1</source>
        <translation>Загрузочный сектор Syslinux установлен на %1</translation>
    </message>
</context>
<context>
    <name>lufus::ChecksumDialog</name>
    <message>
        <location filename="../../ui/ChecksumDialog.cpp" line="19"/>
        <source>Checksums</source>
        <translation>Контрольные суммы</translation>
    </message>
    <message>
        <location filename="../../ui/ChecksumDialog.cpp" line="28"/>
        <source>Checksums are calculated locally and can be compared with the value published by the vendor.</source>
        <translation>Контрольные суммы считаются локально; их можно сверить со значением, опубликованным производителем.</translation>
    </message>
    <message>
        <location filename="../../ui/ChecksumDialog.cpp" line="36"/>
        <location filename="../../ui/ChecksumDialog.cpp" line="104"/>
        <source>Calculating...</source>
        <translation>Подсчёт…</translation>
    </message>
    <message>
        <location filename="../../ui/ChecksumDialog.cpp" line="56"/>
        <source>Copy</source>
        <translation>Копировать</translation>
    </message>
    <message>
        <location filename="../../ui/ChecksumDialog.cpp" line="64"/>
        <source>Copy MD5 to the clipboard</source>
        <translation>Скопировать MD5 в буфер обмена</translation>
    </message>
    <message>
        <location filename="../../ui/ChecksumDialog.cpp" line="65"/>
        <source>Copy SHA-1 to clipboard</source>
        <translation>Скопировать SHA-1 в буфер обмена</translation>
    </message>
    <message>
        <location filename="../../ui/ChecksumDialog.cpp" line="66"/>
        <source>Copy SHA-256 to clipboard</source>
        <translation>Скопировать SHA-256 в буфер обмена</translation>
    </message>
    <message>
        <location filename="../../ui/ChecksumDialog.cpp" line="70"/>
        <source>Paste a checksum to compare (optional)</source>
        <translation>Вставьте контрольную сумму для сверки (необязательно)</translation>
    </message>
    <message>
        <location filename="../../ui/ChecksumDialog.cpp" line="71"/>
        <source>Expected:</source>
        <translation>Эталон:</translation>
    </message>
    <message>
        <location filename="../../ui/ChecksumDialog.cpp" line="133"/>
        <source>Cancelled</source>
        <translation>Отменено</translation>
    </message>
    <message>
        <location filename="../../ui/ChecksumDialog.cpp" line="137"/>
        <source>Error: %1</source>
        <translation>Ошибка: %1</translation>
    </message>
    <message>
        <location filename="../../ui/ChecksumDialog.cpp" line="156"/>
        <source>Checksums calculated</source>
        <translation>Контрольные суммы посчитаны</translation>
    </message>
    <message>
        <location filename="../../ui/ChecksumDialog.cpp" line="162"/>
        <source>Unknown checksum length: expected 32, 40 or 64 hex characters</source>
        <translation>Неизвестная длина контрольной суммы: ожидается 32, 40 или 64 шестнадцатеричных символа</translation>
    </message>
    <message>
        <location filename="../../ui/ChecksumDialog.cpp" line="169"/>
        <source>%1 matches</source>
        <translation>%1 совпадает</translation>
    </message>
    <message>
        <location filename="../../ui/ChecksumDialog.cpp" line="171"/>
        <source>%1 does not match</source>
        <translation>%1 не совпадает</translation>
    </message>
</context>
<context>
    <name>lufus::CliOptions</name>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="22"/>
        <source>Image file to write (ISO or IMG).</source>
        <translation>Файл образа для записи (ISO или IMG).</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="26"/>
        <source>Target block device, for example /dev/sdX.</source>
        <translation>Целевой блочный носитель, например /dev/sdX.</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="30"/>
        <source>Write mode: iso, dd, format (non bootable), erase or wtg.</source>
        <translation>Режим записи: iso, dd, format (Non bootable), erase или wtg.</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="34"/>
        <source>Filesystem for ISO and Non bootable modes: fat32, ntfs, ext4 or exfat.</source>
        <translation>Файловая система для режимов ISO и Non bootable: fat32, ntfs, ext4 или exfat.</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="38"/>
        <source>Partition scheme: mbr (default) or gpt.</source>
        <translation>Схема разделов: mbr (по умолчанию) или gpt.</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="42"/>
        <source>Target system: bios (default) or uefi.</source>
        <translation>Целевая система: bios (по умолчанию) или uefi.</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="46"/>
        <source>Cluster size in bytes, or &quot;auto&quot; for the filesystem default.</source>
        <translation>Размер кластера в байтах или &quot;auto&quot; — по умолчанию для ФС.</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="50"/>
        <source>Volume label.</source>
        <translation>Метка тома.</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="54"/>
        <source>Wipe the partition with zeros before creating the filesystem.</source>
        <translation>Затереть раздел нулями перед созданием файловой системы.</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="57"/>
        <source>Persistence size in MiB (Ubuntu/Mint casper, ISO mode only).</source>
        <translation>Размер persistence в МиБ (Ubuntu/Mint casper, только режим iso).</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="61"/>
        <source>Secure erase: overwrite with random data instead of zeros.</source>
        <translation>Безопасное стирание: перезаписать случайными данными вместо нулей.</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="64"/>
        <source>Add autorun.inf and a volume icon to the written volume.</source>
        <translation>Добавить autorun.inf и иконку тома на записанный том.</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="67"/>
        <source>Read the device back after writing (default).</source>
        <translation>Читать носитель после записи (по умолчанию).</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="70"/>
        <source>Do not read the device back after writing.</source>
        <translation>Не читать носитель после записи.</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="73"/>
        <source>Windows To Go: edition index inside install.wim (1-based).</source>
        <translation>Windows To Go: номер редакции в install.wim (нумерация с 1).</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="77"/>
        <source>Windows To Go: local account name created at first start.</source>
        <translation>Windows To Go: имя локальной учётной записи, создаваемой при первом старте.</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="81"/>
        <source>Windows To Go: password for the local account.</source>
        <translation>Windows To Go: пароль для локальной учётной записи.</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="85"/>
        <source>Windows To Go: do not bypass the OOBE account screens.</source>
        <translation>Windows To Go: не обходить экраны учётной записи OOBE.</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="88"/>
        <source>Windows To Go: disable telemetry in the answer file.</source>
        <translation>Windows To Go: отключить телеметрию в ответном файле.</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="91"/>
        <source>Windows: bypass TPM, Secure Boot and RAM checks.</source>
        <translation>Windows: обойти проверки TPM, Secure Boot и объёма RAM.</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="94"/>
        <source>Windows: create a local account (also bypasses the online account screen).</source>
        <translation>Windows: создать локальную учётную запись (обходит и экран онлайн-учётки).</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="98"/>
        <source>Windows: password for the local account.</source>
        <translation>Windows: пароль для локальной учётной записи.</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="102"/>
        <source>Windows: disable telemetry in the answer file.</source>
        <translation>Windows: отключить телеметрию в ответном файле.</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="105"/>
        <source>Windows: apply the SkuSiPolicy.p7b first-logon fix.</source>
        <translation>Windows: применить исправление SkuSiPolicy.p7b при первом входе.</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="108"/>
        <source>Confirm writing to a device that requires confirmation (internal disk, busy partitions); system disks are still refused.</source>
        <translation>Подтвердить запись на устройство, требующее подтверждения (внутренний диск, занятые разделы); системный диск всё равно запрещён.</translation>
    </message>
    <message>
        <source>Allow writing to an internal disk (system disks are still refused).</source>
        <translation type="vanished">Разрешить запись на внутренний диск (системные диски всё равно запрещены).</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="111"/>
        <source>Do not ask for confirmation before writing.</source>
        <translation>Не спрашивать подтверждение перед записью.</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="114"/>
        <source>Print the prepared job and exit without writing.</source>
        <translation>Напечатать подготовленное задание и выйти без записи.</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="117"/>
        <source>Print machine-readable JSON events instead of human text.</source>
        <translation>Печатать машиночитаемые JSON-события вместо текста.</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="120"/>
        <source>Suppress progress and log output.</source>
        <translation>Не печатать прогресс и журнал.</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="123"/>
        <source>List Windows editions in the image and exit.</source>
        <translation>Показать редакции Windows в образе и выйти.</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="301"/>
        <source>Unexpected command-line argument(s): %1. Options must start with -- or -; a space after a line-continuation backslash (\ ) turns the next option into a plain argument</source>
        <translation>Неожиданные аргументы командной строки: %1. Опции должны начинаться с -- или -; пробел после обратного слэша переноса строки (\ ) превращает следующую опцию в обычный аргумент</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="318"/>
        <source>Unknown write mode: %1 (expected iso, dd, format, erase or wtg)</source>
        <translation>Неизвестный режим записи: %1 (ожидается iso, dd, format, erase или wtg)</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="326"/>
        <source>Unknown filesystem: %1 (expected fat32, ntfs, ext4 or exfat)</source>
        <translation>Неизвестная файловая система: %1 (ожидается fat32, ntfs, ext4 или exfat)</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="333"/>
        <source>Unknown partition scheme: %1 (expected mbr or gpt)</source>
        <translation>Неизвестная схема разделов: %1 (ожидается mbr или gpt)</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="340"/>
        <source>Unknown target system: %1 (expected bios or uefi)</source>
        <translation>Неизвестная целевая система: %1 (ожидается bios или uefi)</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="354"/>
        <source>Invalid cluster size: %1 (expected a power of two from 512 to 262144)</source>
        <translation>Неверный размер кластера: %1 (ожидается степень двойки от 512 до 262144)</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="371"/>
        <source>Options --verify and --no-verify cannot be used together</source>
        <translation>Опции --verify и --no-verify нельзя использовать вместе</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="380"/>
        <source>Invalid persistence size (MiB): %1</source>
        <translation>Неверный размер persistence (МиБ): %1</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="390"/>
        <source>Invalid Windows edition index: %1</source>
        <translation>Неверный номер редакции Windows: %1</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="422"/>
        <source>Option --full-format is only supported in iso and format modes</source>
        <translation>Опция --full-format поддерживается только в режимах iso и format</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="427"/>
        <source>Option --persistence is only supported in iso mode</source>
        <translation>Опция --persistence поддерживается только в режиме iso</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="431"/>
        <source>Option --extended-label is only supported in iso and format modes</source>
        <translation>Опция --extended-label поддерживается только в режимах iso и format</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="436"/>
        <source>Option --erase-random is only supported in erase mode</source>
        <translation>Опция --erase-random поддерживается только в режиме erase</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="440"/>
        <source>Windows To Go options require --mode wtg</source>
        <translation>Опции Windows To Go требуют --mode wtg</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="445"/>
        <source>Windows options require --mode iso</source>
        <translation>Опции Windows требуют --mode iso</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="449"/>
        <source>Option --win-password requires --win-user</source>
        <translation>Опция --win-password требует --win-user</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="453"/>
        <source>Option --wtg-no-bypass cannot be combined with --wtg-user</source>
        <translation>Опцию --wtg-no-bypass нельзя сочетать с --wtg-user</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="457"/>
        <source>Option --wtg-no-bypass cannot be combined with --wtg-password</source>
        <translation>Опцию --wtg-no-bypass нельзя сочетать с --wtg-password</translation>
    </message>
    <message>
        <location filename="../../cli/CliOptions.cpp" line="461"/>
        <source>ext4 is not available in format (Non bootable) mode</source>
        <translation>ext4 недоступна в режиме format (Non bootable)</translation>
    </message>
</context>
<context>
    <name>lufus::CliRunner</name>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="111"/>
        <source>Option --list-editions requires --image</source>
        <translation>Опция --list-editions требует --image</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="116"/>
        <location filename="../../cli/CliRunner.cpp" line="233"/>
        <location filename="../../cli/CliRunner.cpp" line="569"/>
        <source>Image not found: %1</source>
        <translation>Образ не найден: %1</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="126"/>
        <location filename="../../cli/CliRunner.cpp" line="455"/>
        <source>The selected image is not a Windows installation image</source>
        <translation>Выбранный образ не является установочным образом Windows</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="140"/>
        <source>No target device: use --device /dev/sdX</source>
        <translation>Не указан целевой носитель: используйте --device /dev/sdX</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="179"/>
        <source>Device probe failed: %1</source>
        <translation>Не удалось опросить устройства: %1</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="193"/>
        <source>Device is not in the system disk list: %1</source>
        <translation>Устройство отсутствует в списке системных дисков: %1</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="202"/>
        <source>Write forbidden: %1</source>
        <translation>Запись запрещена: %1</translation>
    </message>
    <message>
        <source>%1
Pass --allow-internal to write to this device anyway.</source>
        <translation type="vanished">%1
Передайте --allow-internal, чтобы всё равно писать на это устройство.</translation>
    </message>
    <message>
        <source>Writing to an internal device: %1</source>
        <translation type="vanished">Запись на внутреннее устройство: %1</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="206"/>
        <source>Device requires confirmation: %1
Pass --allow-internal to confirm and write anyway.</source>
        <translation>Устройство требует подтверждения: %1
Передайте --allow-internal, чтобы подтвердить и всё равно писать.</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="212"/>
        <source>Writing to a device that requires confirmation: %1</source>
        <translation>Запись на устройство, требующее подтверждения: %1</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="228"/>
        <source>No image: use --image path/to/image.iso</source>
        <translation>Не указан образ: используйте --image path/to/image.iso</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="237"/>
        <source>Image is empty: %1</source>
        <translation>Образ пуст: %1</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="245"/>
        <source>Failed to determine device size: %1</source>
        <translation>Не удалось определить размер устройства: %1</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="267"/>
        <source>The device size is unknown: the image size is not checked against it</source>
        <translation>Размер устройства неизвестен: размер образа с ним не сверяется</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="269"/>
        <source>DD write: %1 (%2) → %3</source>
        <translation>Запись DD: %1 (%2) → %3</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="292"/>
        <source>Cannot plan the partition layout on this device</source>
        <translation>Не удалось спланировать разметку разделов на этом устройстве</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="298"/>
        <source>Non bootable: %1, %2, cluster %3 bytes, label «%4»</source>
        <translation>Non bootable: %1, %2, кластер %3 байт, метка «%4»</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="307"/>
        <source>Secure erase: the whole device %1 will be overwritten with %2</source>
        <translation>Безопасное стирание: всё устройство %1 будет перезаписано: %2</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="309"/>
        <source>random data</source>
        <translation>случайными данными</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="309"/>
        <location filename="../../cli/CliRunner.cpp" line="896"/>
        <source>zeros</source>
        <translation>нулями</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="365"/>
        <source>Windows image detected: %1</source>
        <translation>Обнаружен образ Windows: %1</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="375"/>
        <source>Hardware-check bypass is off: add --win-bypass to install Windows 11 without TPM, Secure Boot and RAM requirements</source>
        <translation>Обход проверок оборудования выключен: добавьте --win-bypass, чтобы установить Windows 11 без требований TPM, Secure Boot и объёма ОЗУ</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="381"/>
        <source>Windows options were not requested: the image will be written as is</source>
        <translation>Опции Windows не запрошены: образ будет записан как есть</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="390"/>
        <source>ISO write: %1 (%2) → %3, %4, %5, %6</source>
        <translation>Запись ISO: %1 (%2) → %3, %4, %5, %6</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="418"/>
        <source>Windows modifications are unavailable: %1</source>
        <translation>Модификации Windows недоступны: %1</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="443"/>
        <source>Windows options produced no modifications: the image will be written as is</source>
        <translation>Опции Windows не дали модификаций: образ будет записан как есть</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="446"/>
        <source>Windows modifications: %1 action(s), about %2 reserved on the device</source>
        <translation>Модификации Windows: действий %1, на устройстве зарезервировано около %2</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="486"/>
        <source>Windows To Go needs a device of at least %1 (available %2)</source>
        <translation>Для Windows To Go нужен носитель не меньше %1 (доступно %2)</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="499"/>
        <source>No Windows edition selected: pass --wim-index (1-%1)</source>
        <translation>Редакция Windows не выбрана: передайте --wim-index (1-%1)</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="521"/>
        <source>No Windows edition with index %1 in the image</source>
        <translation>В образе нет редакции с номером %1</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="527"/>
        <source>Windows To Go: edition %1, ESP %2 + NTFS, GPT + UEFI</source>
        <translation>Windows To Go: редакция %1, ESP %2 + NTFS, GPT + UEFI</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="531"/>
        <source>First start: the local account «%1» will be created</source>
        <translation>Первый старт: будет создана локальная учётная запись «%1»</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="534"/>
        <source>First start: OOBE account creation is not bypassed</source>
        <translation>Первый старт: создание учётной записи в OOBE не обходится</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="558"/>
        <source>The image has no install.wim/install.esd</source>
        <translation>В образе нет install.wim/install.esd</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="583"/>
        <source>Failed to create a temporary directory in %1</source>
        <translation>Не удалось создать временный каталог в %1</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="588"/>
        <source>Extracting %1 for staging (this can take a while)...</source>
        <translation>Извлечение %1 во временный каталог (это может занять время)...</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="602"/>
        <source>Extracting the Windows image</source>
        <translation>Извлечение образа Windows</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="621"/>
        <location filename="../../cli/CliRunner.cpp" line="750"/>
        <source>Write cancelled</source>
        <translation>Запись отменена</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="632"/>
        <source>The extracted Windows image is missing: %1</source>
        <translation>Извлечённый образ Windows отсутствует: %1</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="643"/>
        <source>No Windows editions were found in the image</source>
        <translation>В образе не найдено ни одной редакции Windows</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="681"/>
        <source>No filesystem with enough space for the temporary WIM (%1 needed)</source>
        <translation>Нет файловой системы с достаточным местом для временного WIM (нужно %1)</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="694"/>
        <source>Refusing to write without --yes in a non-interactive session</source>
        <translation>Отказ от записи без --yes в неинтерактивном сеансе</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="698"/>
        <source>All data on %1 will be destroyed permanently</source>
        <translation>Все данные на %1 будут безвозвратно уничтожены</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="700"/>
        <source>Type &quot;yes&quot; to continue: </source>
        <translation>Введите &quot;yes&quot;, чтобы продолжить: </translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="706"/>
        <source>Cancelled</source>
        <translation>Отменено</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="748"/>
        <source>Write completed successfully</source>
        <translation>Запись успешно завершена</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="789"/>
        <source>Cancelling the write...</source>
        <translation>Отмена записи...</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="872"/>
        <source>Mode:      %1</source>
        <translation>Режим:     %1</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="874"/>
        <source>Image:     %1 (%2)</source>
        <translation>Образ:     %1 (%2)</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="876"/>
        <source>Device:    %1 %2 (%3)</source>
        <translation>Носитель:  %1 %2 (%3)</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="878"/>
        <source>Scheme:    %1, target %2</source>
        <translation>Схема:     %1, цель %2</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="880"/>
        <source>Filesystem:%1, cluster %2 bytes</source>
        <translation>ФС:        %1, кластер %2 байт</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="884"/>
        <source>Label:     %1</source>
        <translation>Метка:     %1</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="887"/>
        <source>Verify:    %1</source>
        <translation>Проверка:  %1</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="887"/>
        <location filename="../../cli/CliRunner.cpp" line="889"/>
        <source>yes</source>
        <translation>да</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="887"/>
        <location filename="../../cli/CliRunner.cpp" line="889"/>
        <source>no</source>
        <translation>нет</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="888"/>
        <source>Full format: %1</source>
        <translation>Полный формат: %1</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="891"/>
        <source>Persistence: %1</source>
        <translation>Persistence: %1</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="895"/>
        <source>Erase data: %1</source>
        <translation>Данные для стирания: %1</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="896"/>
        <source>random</source>
        <translation>случайные</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="899"/>
        <source>Edition:   index %1</source>
        <translation>Редакция:  номер %1</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="900"/>
        <source>First start account: %1</source>
        <translation>Учётка первого старта: %1</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="903"/>
        <source>not bypassed</source>
        <translation>не обходится</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="906"/>
        <source>Windows modifications: %1 action(s), reserve %2</source>
        <translation>Модификации Windows: действий %1, резерв %2</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="935"/>
        <source>Windows editions in %1:</source>
        <translation>Редакции Windows в %1:</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="937"/>
        <source>  %1: %2</source>
        <translation>  %1: %2</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="944"/>
        <source>, build %1</source>
        <translation>, сборка %1</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="947"/>
        <source>, language %1</source>
        <translation>, язык %1</translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="976"/>
        <source>lufus: warning: </source>
        <translation>lufus: предупреждение: </translation>
    </message>
    <message>
        <location filename="../../cli/CliRunner.cpp" line="990"/>
        <source>lufus: error: </source>
        <translation>lufus: ошибка: </translation>
    </message>
</context>
<context>
    <name>lufus::DeviceSelector</name>
    <message>
        <location filename="../../ui/DeviceSelector.cpp" line="35"/>
        <location filename="../../ui/DeviceSelector.cpp" line="204"/>
        <source>Device:</source>
        <translation>Носитель:</translation>
    </message>
    <message>
        <location filename="../../ui/DeviceSelector.cpp" line="41"/>
        <location filename="../../ui/DeviceSelector.cpp" line="205"/>
        <source>Device for writing image</source>
        <translation>Носитель для записи образа</translation>
    </message>
    <message>
        <location filename="../../ui/DeviceSelector.cpp" line="53"/>
        <location filename="../../ui/DeviceSelector.cpp" line="208"/>
        <source>Check device for bad blocks</source>
        <translation>Проверить носитель на битые блоки</translation>
    </message>
    <message>
        <location filename="../../ui/DeviceSelector.cpp" line="60"/>
        <location filename="../../ui/DeviceSelector.cpp" line="207"/>
        <source>Show internal disks</source>
        <translation>Показывать внутренние диски</translation>
    </message>
    <message>
        <location filename="../../ui/DeviceSelector.cpp" line="194"/>
        <source>No available devices</source>
        <translation>Нет доступных носителей</translation>
    </message>
    <message>
        <location filename="../../ui/DeviceSelector.cpp" line="196"/>
        <source>All found devices are forbidden for writing</source>
        <translation>Все найденные носители запрещены для записи</translation>
    </message>
    <message>
        <location filename="../../ui/DeviceSelector.cpp" line="46"/>
        <location filename="../../ui/DeviceSelector.cpp" line="206"/>
        <source>Refresh list</source>
        <translation>Обновить список</translation>
    </message>
</context>
<context>
    <name>lufus::DownloadDialog</name>
    <message>
        <location filename="../../ui/DownloadDialog.cpp" line="27"/>
        <source>Download Windows image</source>
        <translation>Загрузить образ Windows</translation>
    </message>
    <message>
        <location filename="../../ui/DownloadDialog.cpp" line="63"/>
        <source>Default</source>
        <translation>По умолчанию</translation>
    </message>
    <message>
        <location filename="../../ui/DownloadDialog.cpp" line="75"/>
        <location filename="../../ui/DownloadDialog.cpp" line="97"/>
        <source>Download error</source>
        <translation>Ошибка загрузки</translation>
    </message>
    <message>
        <location filename="../../ui/DownloadDialog.cpp" line="82"/>
        <source>Downloading %1 of %2</source>
        <translation>Загрузка %1 из %2</translation>
    </message>
    <message>
        <location filename="../../ui/DownloadDialog.cpp" line="85"/>
        <source>Downloading %1</source>
        <translation>Загрузка %1</translation>
    </message>
    <message>
        <location filename="../../ui/DownloadDialog.cpp" line="103"/>
        <source>Download cancelled</source>
        <translation>Загрузка отменена</translation>
    </message>
    <message>
        <location filename="../../ui/DownloadDialog.cpp" line="132"/>
        <source>Version:</source>
        <translation>Версия:</translation>
    </message>
    <message>
        <location filename="../../ui/DownloadDialog.cpp" line="133"/>
        <source>Release:</source>
        <translation>Выпуск:</translation>
    </message>
    <message>
        <location filename="../../ui/DownloadDialog.cpp" line="134"/>
        <source>Edition:</source>
        <translation>Издание:</translation>
    </message>
    <message>
        <location filename="../../ui/DownloadDialog.cpp" line="135"/>
        <source>Language:</source>
        <translation>Язык:</translation>
    </message>
    <message>
        <location filename="../../ui/DownloadDialog.cpp" line="136"/>
        <source>Architecture:</source>
        <translation>Архитектура:</translation>
    </message>
    <message>
        <location filename="../../ui/DownloadDialog.cpp" line="143"/>
        <source>Select a version, release, edition, language and architecture</source>
        <translation>Выберите версию, выпуск, издание, язык и архитектуру</translation>
    </message>
    <message>
        <location filename="../../ui/DownloadDialog.cpp" line="152"/>
        <source>Download</source>
        <translation>Загрузить</translation>
    </message>
    <message>
        <location filename="../../ui/DownloadDialog.cpp" line="153"/>
        <source>Close</source>
        <translation>Закрыть</translation>
    </message>
    <message>
        <location filename="../../ui/DownloadDialog.cpp" line="268"/>
        <source>Retrieving languages...</source>
        <translation>Получение списка языков...</translation>
    </message>
    <message>
        <location filename="../../ui/DownloadDialog.cpp" line="290"/>
        <source>Retrieving download links...</source>
        <translation>Получение ссылок для загрузки...</translation>
    </message>
    <message>
        <location filename="../../ui/DownloadDialog.cpp" line="331"/>
        <source>Save image as</source>
        <translation>Сохранить образ как</translation>
    </message>
    <message>
        <location filename="../../ui/DownloadDialog.cpp" line="331"/>
        <source>Disk images (*.iso);;All files (*)</source>
        <translation>Образы диска (*.iso);;Все файлы (*)</translation>
    </message>
    <message>
        <location filename="../../ui/DownloadDialog.cpp" line="339"/>
        <source>Starting download...</source>
        <translation>Начало загрузки...</translation>
    </message>
    <message>
        <location filename="../../ui/DownloadDialog.cpp" line="350"/>
        <source>Verifying download (SHA-256)...</source>
        <translation>Проверка загрузки (SHA-256)...</translation>
    </message>
    <message>
        <location filename="../../ui/DownloadDialog.cpp" line="363"/>
        <source>Verification cancelled, the image was saved as is</source>
        <translation>Проверка отменена, образ сохранён как есть</translation>
    </message>
    <message>
        <location filename="../../ui/DownloadDialog.cpp" line="374"/>
        <source>SHA-256: %1</source>
        <translation>SHA-256: %1</translation>
    </message>
    <message>
        <location filename="../../ui/DownloadDialog.cpp" line="375"/>
        <source>Source: %1</source>
        <translation>Источник: %1</translation>
    </message>
    <message>
        <location filename="../../ui/DownloadDialog.cpp" line="377"/>
        <source>Download complete</source>
        <translation>Загрузка завершена</translation>
    </message>
    <message>
        <location filename="../../ui/DownloadDialog.cpp" line="378"/>
        <source>The image has been downloaded.

SHA-256:
%1

Compare it with the value published by Microsoft before writing.

Source:
%2</source>
        <translation>Образ загружен.

SHA-256:
%1

Сверьте его со значением, опубликованным на сайте Microsoft, перед записью.

Источник:
%2</translation>
    </message>
</context>
<context>
    <name>lufus::ErrorLog</name>
    <message>
        <location filename="../../core/ErrorLog.cpp" line="238"/>
        <source>Crash dump file is not available: %1</source>
        <translation>Файл аварийного дампа недоступен: %1</translation>
    </message>
    <message>
        <location filename="../../core/ErrorLog.cpp" line="259"/>
        <source>File log started: %1</source>
        <translation>Файловый журнал начат: %1</translation>
    </message>
</context>
<context>
    <name>lufus::FileDownloader</name>
    <message>
        <location filename="../../core/download/FileDownloader.cpp" line="56"/>
        <source>Cannot create the destination directory</source>
        <translation>Не удалось создать каталог назначения</translation>
    </message>
    <message>
        <location filename="../../core/download/FileDownloader.cpp" line="62"/>
        <source>Cannot open %1 for writing</source>
        <translation>Не удалось открыть %1 для записи</translation>
    </message>
    <message>
        <location filename="../../core/download/FileDownloader.cpp" line="88"/>
        <source>Write error while downloading (disk full?)</source>
        <translation>Ошибка записи при загрузке (диск переполнен?)</translation>
    </message>
    <message>
        <location filename="../../core/download/FileDownloader.cpp" line="128"/>
        <source>Write error while saving %1 (disk full?)</source>
        <translation>Ошибка записи при сохранении %1 (диск переполнен?)</translation>
    </message>
    <message>
        <location filename="../../core/download/FileDownloader.cpp" line="140"/>
        <source>Download incomplete: got %1 of %2</source>
        <translation>Загрузка неполная: получено %1 из %2</translation>
    </message>
    <message>
        <location filename="../../core/download/FileDownloader.cpp" line="151"/>
        <source>Cannot save the downloaded image to %1</source>
        <translation>Не удалось сохранить загруженный образ в %1</translation>
    </message>
</context>
<context>
    <name>lufus::FilesystemFormatter</name>
    <message>
        <location filename="../../core/FilesystemFormatter.cpp" line="138"/>
        <source>No partition given for formatting</source>
        <translation>Не задан раздел для форматирования</translation>
    </message>
    <message>
        <location filename="../../core/FilesystemFormatter.cpp" line="141"/>
        <source>Partition path must start with /dev/: %1</source>
        <translation>Путь раздела должен начинаться с /dev/: %1</translation>
    </message>
    <message>
        <location filename="../../core/FilesystemFormatter.cpp" line="148"/>
        <source>Cluster size %1 is outside the %2-%3 range for %4</source>
        <translation>Размер кластера %1 вне диапазона %2–%3 для %4</translation>
    </message>
    <message>
        <location filename="../../core/FilesystemFormatter.cpp" line="155"/>
        <source>Cluster size %1 must be a power of two for %2</source>
        <translation>Размер кластера %1 должен быть степенью двойки для %2</translation>
    </message>
    <message>
        <location filename="../../core/FilesystemFormatter.cpp" line="160"/>
        <source>Cluster size %1 is not a multiple of the %2 sector size</source>
        <translation>Размер кластера %1 не кратен размеру сектора %2</translation>
    </message>
    <message>
        <location filename="../../core/FilesystemFormatter.cpp" line="166"/>
        <source>FAT32 does not support a cluster smaller than 512 bytes</source>
        <translation>FAT32 не поддерживает кластер меньше 512 байт</translation>
    </message>
    <message>
        <location filename="../../core/FilesystemFormatter.cpp" line="239"/>
        <source>Not a block device: %1</source>
        <translation>Не блочное устройство: %1</translation>
    </message>
    <message>
        <location filename="../../core/FilesystemFormatter.cpp" line="272"/>
        <source>%1 cancelled</source>
        <translation>%1 отменено</translation>
    </message>
    <message>
        <location filename="../../core/FilesystemFormatter.cpp" line="279"/>
        <source>%1 did not finish within 10 minutes</source>
        <translation>%1 не завершился за 10 минут</translation>
    </message>
    <message>
        <location filename="../../core/FilesystemFormatter.cpp" line="291"/>
        <source>%1 exited with code %2: %3</source>
        <translation>%1 завершился с кодом %2: %3</translation>
    </message>
    <message>
        <location filename="../../core/FilesystemFormatter.cpp" line="230"/>
        <source>Partition not found: %1</source>
        <translation>Раздел не найден: %1</translation>
    </message>
    <message>
        <location filename="../../core/FilesystemFormatter.cpp" line="247"/>
        <source>Utility %1 not found: install %2 or dosfstools/exfatprogs/e2fsprogs</source>
        <translation>Утилита %1 не найдена: установите %2 или dosfstools/exfatprogs/e2fsprogs</translation>
    </message>
    <message>
        <location filename="../../core/FilesystemFormatter.cpp" line="254"/>
        <source>Creating %1: %2</source>
        <translation>Создание %1: %2</translation>
    </message>
    <message>
        <location filename="../../core/FilesystemFormatter.cpp" line="260"/>
        <source>Failed to launch %1: %2</source>
        <translation>Не удалось запустить %1: %2</translation>
    </message>
</context>
<context>
    <name>lufus::GrubTool</name>
    <message>
        <location filename="../../core/GrubTool.cpp" line="32"/>
        <source>%1 not found in PATH</source>
        <translation>%1 не найден в PATH</translation>
    </message>
    <message>
        <location filename="../../core/GrubTool.cpp" line="41"/>
        <source>Failed to start %1: %2</source>
        <translation>Не удалось запустить %1: %2</translation>
    </message>
    <message>
        <location filename="../../core/GrubTool.cpp" line="51"/>
        <source>Cancelled</source>
        <translation>Отменено</translation>
    </message>
    <message>
        <location filename="../../core/GrubTool.cpp" line="71"/>
        <source>%1 exited with code %2</source>
        <translation>%1 завершился с кодом %2</translation>
    </message>
    <message>
        <location filename="../../core/GrubTool.cpp" line="95"/>
        <source>Source GRUB modules directory not found: %1</source>
        <translation>Каталог исходных модулей GRUB не найден: %1</translation>
    </message>
    <message>
        <location filename="../../core/GrubTool.cpp" line="102"/>
        <source>Failed to create target GRUB modules directory: %1</source>
        <translation>Не удалось создать целевой каталог модулей GRUB: %1</translation>
    </message>
    <message>
        <location filename="../../core/GrubTool.cpp" line="109"/>
        <source>No GRUB modules found in %1</source>
        <translation>Модули GRUB не найдены в %1</translation>
    </message>
    <message>
        <location filename="../../core/GrubTool.cpp" line="123"/>
        <source>Failed to copy %1</source>
        <translation>Не удалось скопировать %1</translation>
    </message>
    <message>
        <location filename="../../core/GrubTool.cpp" line="131"/>
        <source>Copied %1 GRUB modules to %2</source>
        <translation>Скопировано модулей GRUB: %1 в %2</translation>
    </message>
    <message>
        <location filename="../../core/GrubTool.cpp" line="150"/>
        <source>grub-install or grub-mkimage not found in PATH</source>
        <translation>grub-install или grub-mkimage не найдены в PATH</translation>
    </message>
    <message>
        <location filename="../../core/GrubTool.cpp" line="155"/>
        <source>Installing GRUB BIOS on %1 (boot-directory=%2)</source>
        <translation>Установка GRUB BIOS на %1 (boot-directory=%2)</translation>
    </message>
    <message>
        <location filename="../../core/GrubTool.cpp" line="174"/>
        <source>grub-install failed</source>
        <translation>grub-install завершился с ошибкой</translation>
    </message>
    <message>
        <location filename="../../core/GrubTool.cpp" line="182"/>
        <source>GRUB BIOS installed successfully</source>
        <translation>GRUB BIOS успешно установлен</translation>
    </message>
</context>
<context>
    <name>lufus::ImageChecksum</name>
    <message>
        <location filename="../../core/ImageChecksum.cpp" line="28"/>
        <source>Cannot open the image: %1</source>
        <translation>Не удалось открыть образ: %1</translation>
    </message>
    <message>
        <location filename="../../core/ImageChecksum.cpp" line="43"/>
        <source>Checksum calculation cancelled</source>
        <translation>Подсчёт контрольной суммы отменён</translation>
    </message>
    <message>
        <location filename="../../core/ImageChecksum.cpp" line="60"/>
        <source>Error reading the image: %1</source>
        <translation>Ошибка чтения образа: %1</translation>
    </message>
</context>
<context>
    <name>lufus::ImageOptionsPanel</name>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="53"/>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="658"/>
        <source>Image options:</source>
        <translation>Параметры образа:</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="56"/>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="669"/>
        <source>MBR compatible with BIOS and UEFI, GPT only with UEFI</source>
        <translation>Схема MBR совместима с BIOS и UEFI, схема GPT — только с UEFI</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="57"/>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="691"/>
        <source>MBR</source>
        <translation>MBR</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="58"/>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="692"/>
        <source>GPT</source>
        <translation>GPT</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="61"/>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="670"/>
        <source>Target system for written media</source>
        <translation>Целевая система для записываемых носителей</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="62"/>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="693"/>
        <source>BIOS (or UEFI)</source>
        <translation>BIOS (или UEFI)</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="63"/>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="694"/>
        <source>UEFI (non CSM)</source>
        <translation>UEFI (без CSM)</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="66"/>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="671"/>
        <source>Filesystem on target device</source>
        <translation>Файловая система на целевом носителе</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="70"/>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="672"/>
        <source>Cluster size</source>
        <translation>Размер кластера</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="76"/>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="673"/>
        <source>Why these filesystems</source>
        <translation>Почему эти файловые системы</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="78"/>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="665"/>
        <source>New volume label:</source>
        <translation>Новая метка тома:</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="84"/>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="674"/>
        <source>Volume label restrictions</source>
        <translation>Ограничения метки тома</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="91"/>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="666"/>
        <source>Create extended label and icon files (autorun.inf)</source>
        <translation>Создать расширенную метку и файлы иконки (autorun.inf)</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="93"/>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="676"/>
        <source>Adds autorun.inf and a volume icon to the root of the drive so Windows Explorer shows the label and the icon</source>
        <translation>Добавляет autorun.inf и иконку тома в корень носителя, чтобы Проводник Windows показывал метку и иконку</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="96"/>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="663"/>
        <source>Windows edition:</source>
        <translation>Редакция Windows:</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="110"/>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="664"/>
        <source>Cancel</source>
        <translation>Отмена</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="122"/>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="667"/>
        <source>Switch to DD mode</source>
        <translation>Переключить в режим DD</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="143"/>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="659"/>
        <source>Partition scheme:</source>
        <translation>Схема разделов:</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="144"/>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="660"/>
        <source>Target system:</source>
        <translation>Целевая система:</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="145"/>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="661"/>
        <source>File system:</source>
        <translation>Файловая система:</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="147"/>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="662"/>
        <source>Cluster size:</source>
        <translation>Размер кластера:</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="193"/>
        <source>Reading the Windows editions... %1%</source>
        <translation>Чтение редакций Windows... %1%</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="217"/>
        <source>For the selected filesystem (%1) the volume label may contain at most %2 characters.</source>
        <translation>Для выбранной файловой системы (%1) метка тома может содержать не более %2 символов.</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="275"/>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="505"/>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="720"/>
        <source>Reading the Windows editions...</source>
        <translation>Чтение редакций Windows...</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="298"/>
        <source>The selected image is not a Windows installation image</source>
        <translation>Выбранный образ не является установочным образом Windows</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="343"/>
        <source>No filesystem with enough space for the temporary WIM</source>
        <translation>Нет файловой системы с достаточным местом для временного WIM</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="351"/>
        <source>Failed to create a temporary directory in %1</source>
        <translation>Не удалось создать временный каталог в %1</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="387"/>
        <source>No Windows editions were found in the image</source>
        <translation>В образе не найдено редакций Windows</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="472"/>
        <source>Could not read the Windows editions</source>
        <translation>Не удалось прочитать редакции Windows</translation>
    </message>
    <message numerus="yes">
        <location filename="../../ui/ImageOptionsPanel.cpp" line="491"/>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="722"/>
        <source>%n edition(s) found</source>
        <translation>
            <numerusform>%n редакция найдена</numerusform>
            <numerusform>%n редакции найдено</numerusform>
            <numerusform>%n редакций найдено</numerusform>
        </translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="595"/>
        <source>Windows will not boot from an NTFS partition, neither in BIOS mode nor in UEFI mode.</source>
        <translation>Windows не загрузится с раздела NTFS ни в режиме BIOS, ни в режиме UEFI.</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="598"/>
        <source>ext4 contents are not accessible in Windows; choose FAT32 to install Windows.</source>
        <translation>Содержимое ext4 недоступно в Windows; выберите FAT32 для установки Windows.</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="601"/>
        <source>exFAT has no bootloader: Windows will not boot from such a partition.</source>
        <translation>exFAT не содержит загрузчика: Windows не загрузится с такого раздела.</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="653"/>
        <source>Help</source>
        <translation>Справка</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="752"/>
        <source>⚠ This image contains a squashfs file larger than 4 GB (%1). FAT32 cannot store files &gt; 4 GB. BIOS boot in ISO mode will fail. Recommended: use DD mode instead.</source>
        <translation>⚠ Этот образ содержит файл squashfs больше 4 ГБ (%1). FAT32 не может хранить файлы &gt; 4 ГБ. Загрузка в BIOS в ISO-режиме не удастся. Рекомендуется: использовать режим DD.</translation>
    </message>
    <message>
        <location filename="../../ui/ImageOptionsPanel.cpp" line="762"/>
        <source>⚠ This image contains a squashfs file larger than 4 GB (%1). FAT32 cannot store files &gt; 4 GB. Consider using NTFS filesystem for UEFI boot.</source>
        <translation>⚠ Этот образ содержит файл squashfs больше 4 ГБ (%1). FAT32 не может хранить файлы &gt; 4 ГБ. Рассмотрите использование NTFS для загрузки в UEFI.</translation>
    </message>
</context>
<context>
    <name>lufus::IsoExtractor</name>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="758"/>
        <source>Image not found: %1</source>
        <translation>Образ не найден: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="1212"/>
        <location filename="../../core/IsoExtractor.cpp" line="1321"/>
        <source>Failed to create directory %1</source>
        <translation>Не удалось создать каталог %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="1221"/>
        <source>Failed to read %1: %2</source>
        <translation>Не удалось прочитать %1: %2</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="1230"/>
        <location filename="../../core/IsoExtractor.cpp" line="1235"/>
        <source>Failed to write %1: %2</source>
        <translation>Не удалось записать %1: %2</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="1264"/>
        <source>Unsafe transformation path: %1</source>
        <translation>Небезопасный путь преобразования: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="1282"/>
        <source>Kept existing file, injection skipped: %1</source>
        <translation>Файл уже есть, инъекция пропущена: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="1292"/>
        <source>Nothing to delete: %1</source>
        <translation>Нечего удалять: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="1298"/>
        <source>Failed to delete %1</source>
        <translation>Не удалось удалить %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="1302"/>
        <source>Deleted %1</source>
        <translation>Удалено: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="1308"/>
        <source>Unsafe rename target: %1</source>
        <translation>Небезопасное новое имя: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="1313"/>
        <source>Nothing to rename: %1</source>
        <translation>Нечего переименовывать: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="1325"/>
        <source>Failed to rename %1 to %2</source>
        <translation>Не удалось переименовать %1 в %2</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="1329"/>
        <source>Renamed %1 to %2</source>
        <translation>Переименовано: %1 → %2</translation>
    </message>
    <message>
        <location filename="../../core/IsoExtractor.cpp" line="1343"/>
        <source>Wrote %1 (%2 bytes)</source>
        <translation>Записано: %1 (%2 байт)</translation>
    </message>
</context>
<context>
    <name>lufus::IsoImage</name>
    <message>
        <location filename="../../core/IsoImage.cpp" line="88"/>
        <source>image not found: %1</source>
        <translation>образ не найден: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoImage.cpp" line="94"/>
        <source>failed to open image: %1</source>
        <translation>не удалось открыть образ: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoImage.cpp" line="98"/>
        <source>image is smaller than 32 KB: PVD not found</source>
        <translation>образ меньше 32 КБ: PVD не найден</translation>
    </message>
    <message>
        <location filename="../../core/IsoImage.cpp" line="102"/>
        <source>failed to read the PVD</source>
        <translation>не удалось прочитать PVD</translation>
    </message>
    <message>
        <location filename="../../core/IsoImage.cpp" line="105"/>
        <source>image has no ISO9660 primary volume descriptor</source>
        <translation>в образе нет основного дескриптора тома ISO9660</translation>
    </message>
    <message>
        <location filename="../../core/IsoImage.cpp" line="108"/>
        <source>unsupported volume descriptor version: %1</source>
        <translation>неподдерживаемая версия дескриптора тома: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoImage.cpp" line="120"/>
        <source>PVD reports zero volume space size</source>
        <translation>PVD сообщает нулевой размер тома</translation>
    </message>
</context>
<context>
    <name>lufus::IsoLayout</name>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="61"/>
        <source>Scheme: %1, target: %2</source>
        <translation>Схема: %1, цель: %2</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="63"/>
        <source>%1: %2, offset %3, size %4 (%5 sectors)</source>
        <translation>%1: %2, смещение %3, размер %4 (%5 секторов)</translation>
    </message>
</context>
<context>
    <name>lufus::IsoLayoutPlanner</name>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="201"/>
        <source>ESP</source>
        <translation>ESP</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="202"/>
        <source>Creating an ESP (FAT32, %1) for UEFI bootloaders</source>
        <translation>Создание ESP (FAT32, %1) для загрузчиков UEFI</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="251"/>
        <source>Device is too small for both an ESP and a content partition: created a single partition, UEFI boot may not work</source>
        <translation>Носитель слишком мал для ESP и раздела с содержимым: создан один раздел, загрузка UEFI может не работать</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="255"/>
        <location filename="../../core/IsoLayout.cpp" line="444"/>
        <source>Main</source>
        <translation>Основной</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="260"/>
        <source>Device is too small for a partition holding the image contents</source>
        <translation>Носитель слишком мал для раздела с содержимым образа</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="268"/>
        <source>Persistence</source>
        <translation>Persistence</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="277"/>
        <source>UEFI:NTFS</source>
        <translation>UEFI:NTFS</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="285"/>
        <source>Windows image: using a single FAT32 partition so that the boot manager and the boot image share the same volume</source>
        <translation>Windows-образ: используется один FAT32-раздел, чтобы загрузчик и образ загрузки лежали на одном томе</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="289"/>
        <source>Windows boot files require FAT32: the whole image is written to a FAT32 partition</source>
        <translation>Загрузочные файлы Windows требуют FAT32: весь образ записывается в FAT32-раздел</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="297"/>
        <source>Windows image: the install image is larger than 4 GB, using NTFS</source>
        <translation>Windows-образ: установочный образ больше 4 ГБ, используется NTFS</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="300"/>
        <source>UEFI boot from NTFS uses the UEFI:NTFS bootloader (FAT32, %1)</source>
        <translation>Загрузка UEFI из NTFS выполняется загрузчиком UEFI:NTFS (FAT32, %1)</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="304"/>
        <source>BIOS boot from NTFS is not guaranteed: prefer the UEFI target</source>
        <translation>Загрузка BIOS из NTFS не гарантируется: предпочтительна цель UEFI</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="312"/>
        <source>Linux Live image: using a single FAT32 partition so that the bootloader and live system share the same volume</source>
        <translation>Образ Linux Live: используется один раздел FAT32, чтобы загрузчик и live-система находились на одном томе</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="316"/>
        <source>Live boot requires FAT32: the whole image is written to a FAT32 partition</source>
        <translation>Для live-загрузки требуется FAT32: весь образ записывается на раздел FAT32</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="324"/>
        <source>Linux Live image: using FAT32 so that the Syslinux BIOS bootloader and the live system share the same volume</source>
        <translation>Образ Linux Live: используется FAT32, чтобы BIOS-загрузчик Syslinux и live-система находились на одном томе</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="335"/>
        <source>This image contains a squashfs file larger than 4 GB (%1). FAT32 cannot store files &gt; 4 GB. BIOS boot in ISO mode will fail. Recommended: use DD mode instead.</source>
        <translation>Этот образ содержит файл squashfs больше 4 ГБ (%1). FAT32 не может хранить файлы &gt; 4 ГБ. Загрузка в BIOS в ISO-режиме не удастся. Рекомендуется: использовать режим DD.</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="342"/>
        <source>This image contains a squashfs file larger than 4 GB (%1). FAT32 cannot store files &gt; 4 GB. Consider using NTFS filesystem for UEFI boot.</source>
        <translation>Этот образ содержит файл squashfs больше 4 ГБ (%1). FAT32 не может хранить файлы &gt; 4 ГБ. Рассмотрите использование NTFS для загрузки в UEFI.</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="351"/>
        <source>Persistence partition: %1 (ext4 `persistence` partition, live-boot)</source>
        <translation>Раздел persistence: %1 (ext4-раздел `persistence`, live-boot)</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="359"/>
        <source>Persistence file: %1 (ext4 image `writable` inside the content partition)</source>
        <translation>Файл постоянного хранилища: %1 (образ ext4 `writable` внутри раздела с содержимым)</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="355"/>
        <location filename="../../core/IsoLayout.cpp" line="363"/>
        <source>Persistence does not fit on the device together with the image: reduce its size</source>
        <translation>Постоянное хранилище не помещается на носитель вместе с образом: уменьшите его размер</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="369"/>
        <source>Image contents do not fit on the device: %1 needed, %2 available</source>
        <translation>Содержимое образа не помещается на носитель: нужно %1, доступно %2</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="376"/>
        <source>Writing the hybrid MBR from the image: legacy BIOS boot is possible</source>
        <translation>Запись гибридного MBR из образа: загрузка в legacy BIOS возможна</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="379"/>
        <source>Image is bootable (El Torito) but has no hybrid MBR</source>
        <translation>Образ загрузочный (El Torito), но без гибридного MBR</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="380"/>
        <source>Image contains no hybrid MBR: legacy BIOS boot may not work</source>
        <translation>В образе нет гибридного MBR: загрузка в legacy BIOS может не работать</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="383"/>
        <source>Image has no El Torito boot record: legacy BIOS boot is impossible</source>
        <translation>В образе нет загрузочной записи El Torito: загрузка в legacy BIOS невозможна</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="388"/>
        <source>GPT scheme selected: the content partition is flagged active in the MBR for compatibility with legacy bootloaders</source>
        <translation>Выбрана схема GPT: раздел с содержимым помечен активным в MBR для совместимости с legacy-загрузчиками</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="394"/>
        <source>No hybrid MBR found in the image: BIOS boot is not provided</source>
        <translation>Гибридный MBR в образе не найден: загрузка в BIOS не обеспечена</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="403"/>
        <source>Filesystem %1 is not readable by Windows: installation from this device will fail</source>
        <translation>Файловая система %1 не читается Windows: установка с этого носителя не удастся</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="407"/>
        <source>Windows bootloader expects an NTFS or FAT32 partition: ESP stays FAT32, main partition stays NTFS</source>
        <translation>Загрузчик Windows ожидает раздел NTFS или FAT32: ESP остаётся FAT32, основной раздел остаётся NTFS</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="412"/>
        <location filename="../../core/IsoLayout.cpp" line="464"/>
        <source>Main partition cluster size: %1</source>
        <translation>Размер кластера основного раздела: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="415"/>
        <location filename="../../core/IsoLayout.cpp" line="468"/>
        <source>Device usage: %1 of %2</source>
        <translation>Занято носителя: %1 из %2</translation>
    </message>
    <message>
        <location filename="../../core/IsoLayout.cpp" line="438"/>
        <source>Device is too small for a partition</source>
        <translation>Носитель слишком мал для раздела</translation>
    </message>
</context>
<context>
    <name>lufus::IsoWriter</name>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="120"/>
        <location filename="../../core/IsoWriter.cpp" line="143"/>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="396"/>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="419"/>
        <source>Failed to reread the partition table of %1: %2</source>
        <translation>Не удалось перечитать таблицу разделов %1: %2</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="232"/>
        <source>Device identity mismatch: %1</source>
        <translation>Идентичность устройства не совпадает: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="271"/>
        <source>Failed to allocate the wipe buffer</source>
        <translation>Не удалось выделить буфер затирания</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="324"/>
        <source>Verifying written data...</source>
        <translation>Проверка записанных данных…</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="346"/>
        <source>Verification passed: %1 bytes</source>
        <translation>Проверка пройдена: %1 байт</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="398"/>
        <location filename="../../core/IsoWriter.cpp" line="619"/>
        <source>Invalid device path: %1</source>
        <translation>Некорректный путь носителя: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="225"/>
        <location filename="../../core/IsoWriter.cpp" line="437"/>
        <source>Not a block device: %1</source>
        <translation>Не блочное устройство: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="455"/>
        <source>Failed to write data to %1: %2</source>
        <translation>Не удалось записать данные в %1: %2</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="473"/>
        <source>Warning: could not unmount the device before cleanup: %1</source>
        <translation>Предупреждение: не удалось размонтировать носитель перед очисткой: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="479"/>
        <source>Warning: failed to determine device size for cleanup: %1</source>
        <translation>Предупреждение: не удалось определить размер носителя для очистки: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="493"/>
        <source>Warning: failed to wipe the start of the device: %1</source>
        <translation>Предупреждение: не удалось обнулить начало носителя: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="500"/>
        <source>Warning: failed to wipe the end of the device: %1</source>
        <translation>Предупреждение: не удалось обнулить конец носителя: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="506"/>
        <source>Cancelled write cleaned up: the first and last 1 MiB were wiped, the partial image is not bootable</source>
        <translation>Отменённая запись очищена: первые и последние 1 МиБ носителя обнулены, частичный образ не загрузочен</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="510"/>
        <source>Warning: the device may contain a partial write and was not cleaned up</source>
        <translation>Предупреждение: на носителе может остаться частичная запись, очистка не удалась</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="699"/>
        <location filename="../../core/IsoWriter.cpp" line="1344"/>
        <source>Warning: the device reports 4096-byte logical sectors (4Kn); the partition table is written in 512-byte LBA and the write may be rejected</source>
        <translation>Предупреждение: носитель сообщает логический сектор 4096 байт (4Kn); таблица разделов пишется в LBA по 512 байт, и запись может быть отклонена</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="775"/>
        <source>Clearing the beginning of the device (%1 KiB)...</source>
        <translation>Очистка начала носителя (%1 КБ)…</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="819"/>
        <location filename="../../core/IsoWriter.cpp" line="1423"/>
        <source>partition table</source>
        <translation>таблица разделов</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="823"/>
        <location filename="../../core/IsoWriter.cpp" line="1426"/>
        <source>backup partition table</source>
        <translation>резервная таблица разделов</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="850"/>
        <source>Partition %1/%2: %3 (%4)</source>
        <translation>Раздел %1/%2: %3 (%4)</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="864"/>
        <source>Cannot read the UEFI:NTFS boot image from resources</source>
        <translation>Не удалось прочитать образ загрузчика UEFI:NTFS из ресурсов</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="870"/>
        <source>UEFI:NTFS boot image (%1 bytes) does not fit into the partition (%2 bytes)</source>
        <translation>Образ загрузчика UEFI:NTFS (%1 байт) не помещается в раздел (%2 байт)</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="875"/>
        <source>Writing the UEFI:NTFS bootloader (%1 bytes)...</source>
        <translation>Запись загрузчика UEFI:NTFS (%1 байт)…</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="881"/>
        <source>UEFI:NTFS bootloader</source>
        <translation>загрузчик UEFI:NTFS</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="910"/>
        <source>Full format: wiping partition %1 (%2)...</source>
        <translation>Полное форматирование: затирание раздела %1 (%2)…</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="917"/>
        <location filename="../../core/IsoWriter.cpp" line="1469"/>
        <source>Full format: wiping the partition...</source>
        <translation>Полное форматирование: затирание раздела…</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="954"/>
        <source>Mounting persistence partition %1...</source>
        <translation>Монтирование раздела persistence %1...</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="970"/>
        <source>Creating the persistence config (%1)...</source>
        <translation>Создание конфигурации persistence (%1)...</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="995"/>
        <source>Mounting partition %1...</source>
        <translation>Монтирование раздела %1...</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1017"/>
        <source>Extracting image contents to partition %1...</source>
        <translation>Распаковка содержимого образа в раздел %1...</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1031"/>
        <source>Extracting image contents...</source>
        <translation>Распаковка содержимого образа...</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1069"/>
        <location filename="../../core/IsoWriter.cpp" line="1527"/>
        <source>Extended label files written (autorun.inf)</source>
        <translation>Файлы расширенной метки записаны (autorun.inf)</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1073"/>
        <location filename="../../core/IsoWriter.cpp" line="1531"/>
        <source>Warning: failed to write extended label files: %1</source>
        <translation>Предупреждение: не удалось записать файлы расширенной метки: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1085"/>
        <source>Applying Windows modifications to the boot image...</source>
        <translation>Применение модификаций Windows к загрузочному образу...</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1103"/>
        <source>Windows modifications applied: %1 image(s) patched</source>
        <translation>Модификации Windows применены: изменено образов — %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1122"/>
        <source>Creating the persistence file (%1, %2)...</source>
        <translation>Создание файла постоянного хранилища (%1, %2)…</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1157"/>
        <source>Patched boot configs: %1 file(s)</source>
        <translation>Исправлено загрузочных конфигов: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1195"/>
        <source>BIOS bootloader files staged</source>
        <translation>Загрузочные файлы BIOS подготовлены</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1198"/>
        <source>Warning: BIOS bootloader files were not staged</source>
        <translation>Предупреждение: загрузочные файлы BIOS не подготовлены</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1203"/>
        <source>Warning: %1</source>
        <translation>Предупреждение: %1</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1213"/>
        <source>Flushing data to the device...</source>
        <translation>Сброс данных на носитель…</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1226"/>
        <source>Warning: clean unmount failed (%1), falling back to lazy unmount</source>
        <translation>Предупреждение: чистое размонтирование не удалось (%1), перехожу на ленивое размонтирование</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1254"/>
        <source>Installing the BIOS boot sector...</source>
        <translation>Установка загрузочного сектора BIOS…</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1265"/>
        <source>BIOS boot sector installed</source>
        <translation>Загрузочный сектор BIOS установлен</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1335"/>
        <source>ext4 is not available in non-bootable mode: choose FAT32, NTFS or exFAT</source>
        <translation>ext4 недоступен в режиме «Незагрузочный»: выберите FAT32, NTFS или exFAT</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1340"/>
        <source>Preparing the device for formatting</source>
        <translation>Подготовка носителя к форматированию</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1376"/>
        <source>Warning: the device is too small for FAT32 with a %1 KB cluster (fewer than 65525 clusters), mkfs.vfat may refuse the format</source>
        <translation>Предупреждение: носитель слишком мал для FAT32 с кластером %1 КБ (менее 65525 кластеров), mkfs.vfat может отказать в форматировании</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1394"/>
        <source>Clearing the partition table area</source>
        <translation>Очистка области таблицы разделов</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1463"/>
        <source>Full format: wiping the partition (%1)...</source>
        <translation>Полное форматирование: затирание раздела (%1)…</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1482"/>
        <source>Full format: partition wiped</source>
        <translation>Полное форматирование: раздел затёрт</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1486"/>
        <source>Creating %1...</source>
        <translation>Создание %1...</translation>
    </message>
    <message>
        <location filename="../../core/IsoWriter.cpp" line="1546"/>
        <source>Formatting complete: %1, %2</source>
        <translation>Форматирование завершено: %1, %2</translation>
    </message>
</context>
<context>
    <name>lufus::LogDialog</name>
    <message>
        <location filename="../../ui/LogDialog.cpp" line="26"/>
        <source>Log - %1</source>
        <translation>Журнал — %1</translation>
    </message>
    <message>
        <location filename="../../ui/LogDialog.cpp" line="36"/>
        <location filename="../../ui/LogDialog.cpp" line="54"/>
        <source>Copy</source>
        <translation>Копировать</translation>
    </message>
    <message>
        <location filename="../../ui/LogDialog.cpp" line="37"/>
        <source>Save...</source>
        <translation>Сохранить...</translation>
    </message>
    <message>
        <location filename="../../ui/LogDialog.cpp" line="41"/>
        <source>Open folder</source>
        <translation>Открыть папку</translation>
    </message>
    <message>
        <location filename="../../ui/LogDialog.cpp" line="53"/>
        <source>Copied</source>
        <translation>Скопировано</translation>
    </message>
    <message>
        <location filename="../../ui/LogDialog.cpp" line="57"/>
        <source>Save log</source>
        <translation>Сохранить журнал</translation>
    </message>
    <message>
        <location filename="../../ui/LogDialog.cpp" line="58"/>
        <source>Text files (*.txt);;All files (*)</source>
        <translation>Текстовые файлы (*.txt);;Все файлы (*)</translation>
    </message>
    <message>
        <location filename="../../ui/LogDialog.cpp" line="64"/>
        <source>Save failed</source>
        <translation>Не удалось сохранить</translation>
    </message>
</context>
<context>
    <name>lufus::LogDock</name>
    <message>
        <location filename="../../ui/LogDock.cpp" line="40"/>
        <location filename="../../ui/LogDock.cpp" line="116"/>
        <source>Show log</source>
        <translation>Показать журнал</translation>
    </message>
    <message>
        <location filename="../../ui/LogDock.cpp" line="116"/>
        <source>Hide log</source>
        <translation>Скрыть журнал</translation>
    </message>
</context>
<context>
    <name>lufus::MainWindow</name>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="105"/>
        <source>Devices found: %1</source>
        <translation>Найдено носителей: %1</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="106"/>
        <location filename="../../ui/MainWindow.cpp" line="518"/>
        <location filename="../../ui/MainWindow.cpp" line="1026"/>
        <location filename="../../ui/MainWindow.cpp" line="1153"/>
        <location filename="../../ui/MainWindow.cpp" line="1159"/>
        <source>Done</source>
        <translation>Готово</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="109"/>
        <source>Starting %1 %2</source>
        <translation>Запуск %1 %2</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="113"/>
        <source>Demo mode: the device list is a demonstration set (--demo-devices)</source>
        <translation>Демо-режим: список носителей — демонстрационный набор (--demo-devices)</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="150"/>
        <location filename="../../ui/MainWindow.cpp" line="1393"/>
        <source>Boot selection:</source>
        <translation>Выбор загрузки:</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="153"/>
        <location filename="../../ui/MainWindow.cpp" line="1400"/>
        <source>ISO Image file</source>
        <translation>Образ ISO</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="154"/>
        <location filename="../../ui/MainWindow.cpp" line="1401"/>
        <source>Raw disk image (DD)</source>
        <translation>Образ диска DD (побайтово)</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="170"/>
        <location filename="../../ui/MainWindow.cpp" line="1431"/>
        <source>Theme</source>
        <translation>Тема</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="155"/>
        <location filename="../../ui/MainWindow.cpp" line="1402"/>
        <source>Non bootable</source>
        <translation>Незагрузочный</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="156"/>
        <location filename="../../ui/MainWindow.cpp" line="903"/>
        <location filename="../../ui/MainWindow.cpp" line="1403"/>
        <source>Secure erase</source>
        <translation>Безопасное стирание</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="178"/>
        <location filename="../../ui/MainWindow.cpp" line="1434"/>
        <source>System</source>
        <translation>Системная</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="184"/>
        <location filename="../../ui/MainWindow.cpp" line="1435"/>
        <source>Light</source>
        <translation>Светлая</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="190"/>
        <location filename="../../ui/MainWindow.cpp" line="1436"/>
        <source>Dark</source>
        <translation>Тёмная</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="201"/>
        <location filename="../../ui/MainWindow.cpp" line="1432"/>
        <source>Language</source>
        <translation>Язык</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="207"/>
        <location filename="../../ui/MainWindow.cpp" line="1439"/>
        <source>System language</source>
        <translation>Язык системы</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="219"/>
        <source>English</source>
        <translation>English</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="230"/>
        <location filename="../../ui/MainWindow.cpp" line="1443"/>
        <source>Save log...</source>
        <translation>Сохранить журнал...</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="231"/>
        <location filename="../../ui/MainWindow.cpp" line="1444"/>
        <source>Clear log</source>
        <translation>Очистить журнал</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="232"/>
        <location filename="../../ui/MainWindow.cpp" line="1445"/>
        <source>Show full log...</source>
        <translation>Показать журнал целиком...</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="235"/>
        <location filename="../../ui/MainWindow.cpp" line="1447"/>
        <source>Check for updates on startup</source>
        <translation>Проверять обновления при запуске</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="245"/>
        <location filename="../../ui/MainWindow.cpp" line="1451"/>
        <source>SELECT</source>
        <translation>ОБРАЗ</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="250"/>
        <location filename="../../ui/MainWindow.cpp" line="1426"/>
        <source>Download</source>
        <translation>Загрузить</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="253"/>
        <location filename="../../ui/MainWindow.cpp" line="1427"/>
        <source>Download a Windows or UEFI Shell image</source>
        <translation>Загрузить образ Windows или UEFI Shell</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="256"/>
        <location filename="../../ui/MainWindow.cpp" line="1428"/>
        <source>Checksum</source>
        <translation>Контрольная сумма</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="259"/>
        <location filename="../../ui/MainWindow.cpp" line="1429"/>
        <source>Show MD5, SHA-1 and SHA-256 checksums of the image</source>
        <translation>Показать контрольные суммы MD5, SHA-1 и SHA-256 для образа</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="290"/>
        <location filename="../../ui/MainWindow.cpp" line="1458"/>
        <source>Random data instead of zeros</source>
        <translation>Случайные данные вместо нулей</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="292"/>
        <location filename="../../ui/MainWindow.cpp" line="1460"/>
        <source>Overwrite with random data from the system entropy source instead of zeros</source>
        <translation>Перезаписать случайными данными из системного источника энтропии вместо нулей</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="301"/>
        <location filename="../../ui/MainWindow.cpp" line="1463"/>
        <source>Full format (wipe the partition with zeros)</source>
        <translation>Полное форматирование (затереть раздел нулями)</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="303"/>
        <location filename="../../ui/MainWindow.cpp" line="1465"/>
        <source>Overwrite the partition with zeros before creating the filesystem. Slower, but the previous data cannot be recovered</source>
        <translation>Затереть раздел нулями перед созданием файловой системы. Дольше, но прежние данные не восстановить</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="309"/>
        <location filename="../../ui/MainWindow.cpp" line="1394"/>
        <source>Status:</source>
        <translation>Состояние:</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="335"/>
        <location filename="../../ui/MainWindow.cpp" line="1015"/>
        <location filename="../../ui/MainWindow.cpp" line="1139"/>
        <location filename="../../ui/MainWindow.cpp" line="1452"/>
        <source>READY</source>
        <translation>ГОТОВО</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="339"/>
        <source>Write the image to the device</source>
        <translation>Записать образ на носитель</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="341"/>
        <source>About</source>
        <translation>О программе</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="346"/>
        <location filename="../../ui/MainWindow.cpp" line="1417"/>
        <source>Updates</source>
        <translation>Обновления</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="350"/>
        <location filename="../../ui/MainWindow.cpp" line="1418"/>
        <source>Check whether a newer Lufus version is available</source>
        <translation>Проверить, доступна ли более новая версия Lufus</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="361"/>
        <location filename="../../ui/MainWindow.cpp" line="1419"/>
        <source>Open release</source>
        <translation>Открыть релиз</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="362"/>
        <location filename="../../ui/MainWindow.cpp" line="1420"/>
        <source>Dismiss</source>
        <translation>Скрыть</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="426"/>
        <source>Looking for devices...</source>
        <translation>Поиск носителей...</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="441"/>
        <source>Selected device %1 - %2</source>
        <translation>Выбран носитель %1 — %2</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="446"/>
        <source>Write forbidden: %1</source>
        <translation>Запись запрещена: %1</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="448"/>
        <source>Confirmation will be required: %1</source>
        <translation>Потребуется подтверждение: %1</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="457"/>
        <source>Select image</source>
        <translation>Выбрать образ</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="458"/>
        <source>Disk images (*.iso *.img *.dd *.raw *.ima *.vhd *.vmdk);;All files (*)</source>
        <translation>Образы диска (*.iso *.img *.dd *.raw *.ima *.vhd *.vmdk);;Все файлы (*)</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="470"/>
        <source>Downloaded image: %1</source>
        <translation>Загруженный образ: %1</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="500"/>
        <source>Selected image: %1 (%2)</source>
        <translation>Выбран образ: %1 (%2)</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="501"/>
        <source>Mode: %1</source>
        <translation>Режим: %1</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="511"/>
        <source>Could not inspect image: %1</source>
        <translation>Не удалось проинспектировать образ: %1</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="533"/>
        <source>Large squashfs detected</source>
        <translation>Обнаружен большой squashfs</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="534"/>
        <source>This image contains a squashfs file larger than 4 GB (%1). FAT32 cannot store files &gt; 4 GB, so ISO mode in BIOS will fail.

Switch to DD mode instead?</source>
        <translation>Этот образ содержит файл squashfs больше 4 ГБ (%1). FAT32 не может хранить файлы &gt; 4 ГБ, поэтому ISO-режим в BIOS не сработает.

Переключить в режим DD?</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="569"/>
        <source>Whole device</source>
        <translation>Весь носитель</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="571"/>
        <location filename="../../ui/MainWindow.cpp" line="696"/>
        <source>Format only</source>
        <translation>Только форматирование</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="603"/>
        <source>DD mode: the image will be copied to the device unchanged; partition and filesystem settings are not applied</source>
        <translation>Режим DD: образ копируется на носитель без изменений; настройки разделов и файловой системы не применяются</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="606"/>
        <source>Non bootable mode: the device will get a %1 partition table and a %2 filesystem</source>
        <translation>Режим «Незагрузочный»: носитель получит таблицу разделов %1 и файловую систему %2</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="612"/>
        <source>Secure erase mode: the whole device will be overwritten with %1; the data on it cannot be recovered</source>
        <translation>Режим стирания: весь носитель будет перезаписан (%1); восстановить данные будет невозможно</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="614"/>
        <location filename="../../ui/MainWindow.cpp" line="906"/>
        <location filename="../../ui/MainWindow.cpp" line="945"/>
        <source>random data</source>
        <translation>случайные данные</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="614"/>
        <location filename="../../ui/MainWindow.cpp" line="906"/>
        <location filename="../../ui/MainWindow.cpp" line="945"/>
        <source>zeros</source>
        <translation>нули</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="616"/>
        <source>Windows To Go mode: an EFI system partition and an NTFS partition will be created; the whole device will be erased</source>
        <translation>Режим Windows To Go: будут созданы раздел EFI и раздел NTFS; всё содержимое носителя будет стёрто</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="619"/>
        <source>ISO mode: the device will get a %1 partition table, a %2 filesystem and the image contents</source>
        <translation>Режим ISO: носитель получит таблицу разделов %1, файловую систему %2 и содержимое образа</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="638"/>
        <source>Persistence is not available in non-bootable mode</source>
        <translation>Persistence недоступен в режиме «Незагрузочный»</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="640"/>
        <source>Persistence is not available in DD mode</source>
        <translation>Постоянное хранилище недоступно в режиме DD</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="642"/>
        <source>Persistence is not available in erase mode</source>
        <translation>Persistence недоступен в режиме стирания</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="644"/>
        <source>Persistence is not available in Windows To Go mode</source>
        <translation>Persistence недоступен в режиме Windows To Go</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="645"/>
        <source>Select a bootable image to enable persistence</source>
        <translation>Выберите загрузочный образ, чтобы включить постоянное хранилище</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="664"/>
        <source>Persistence is available only for Ubuntu, Linux Mint and Debian live images</source>
        <translation>Persistence доступен только для Live-образов Ubuntu, Linux Mint и Debian</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="691"/>
        <source>Settings: %1, %2, cluster %3 bytes, label «%4»</source>
        <translation>Настройки: %1, %2, кластер %3 байт, метка «%4»</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="708"/>
        <source>Settings: %1, %2, %3, cluster %4 bytes, label «%5»</source>
        <translation>Настройки: %1, %2, %3, кластер %4 байт, метка «%5»</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="711"/>
        <source>UEFI</source>
        <translation>UEFI</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="712"/>
        <source>BIOS (or UEFI)</source>
        <translation>BIOS (или UEFI)</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="742"/>
        <source>Windows To Go options cancelled</source>
        <translation>Настройка Windows To Go отменена</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="754"/>
        <source>Windows To Go: the local account «%1» will be created at first start</source>
        <translation>Windows To Go: локальная учётная запись «%1» будет создана при первом запуске</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="757"/>
        <source>Windows To Go: OOBE account creation is not bypassed</source>
        <translation>Windows To Go: обход создания учётной записи в OOBE отключён</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="781"/>
        <source>Could not inspect the image for Windows modifications: %1</source>
        <translation>Не удалось разобрать образ для модификаций Windows: %1</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="788"/>
        <source>Windows image detected: %1</source>
        <translation>Обнаружен образ Windows: %1</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="161"/>
        <location filename="../../ui/MainWindow.cpp" line="1415"/>
        <source>Settings</source>
        <translation>Настройки</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="157"/>
        <location filename="../../ui/MainWindow.cpp" line="916"/>
        <location filename="../../ui/MainWindow.cpp" line="1404"/>
        <source>Windows To Go</source>
        <translation>Windows To Go</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="158"/>
        <location filename="../../ui/MainWindow.cpp" line="1410"/>
        <source>ISO: the image is extracted and the device gets a partition table and a filesystem. DD: the image is copied byte for byte. Non bootable: the device is only partitioned and formatted. Secure erase: the whole device is overwritten with zeros or random data. Windows To Go: a portable Windows installation is applied to an NTFS partition.</source>
        <translation>ISO: образ распаковывается, на носителе создаются таблица разделов и файловая система. DD: образ копируется побайтово. Non bootable: носитель только размечается и форматируется. Secure erase: весь носитель перезаписывается нулями или случайными данными. Windows To Go: на раздел NTFS применяется переносная установка Windows.</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="165"/>
        <location filename="../../ui/MainWindow.cpp" line="1416"/>
        <source>Theme, language and log settings</source>
        <translation>Тема, язык и журнал</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="768"/>
        <source>Windows options are not available in this mode: the image is not modified</source>
        <translation>Опции Windows недоступны в этом режиме: образ не модифицируется</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="805"/>
        <source>Windows options unavailable</source>
        <translation>Опции Windows недоступны</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="806"/>
        <source>Windows modifications are disabled:
%1

The image will be written without changes.</source>
        <translation>Модификации Windows отключены:
%1

Образ будет записан без изменений.</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="808"/>
        <source>Windows modifications disabled: %1</source>
        <translation>Модификации Windows отключены: %1</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="817"/>
        <source>Device is too small</source>
        <translation>Носитель слишком мал</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="818"/>
        <source>The contents of this image may not fit on the selected device (about %1 needed, %2 available).

Windows Setup will not be able to install Windows. Continue anyway?</source>
        <translation>Содержимое образа может не поместиться на выбранный носитель (нужно около %1, доступно %2).

Установка Windows станет невозможной. Всё равно продолжить?</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="829"/>
        <source>Windows customization cancelled</source>
        <translation>Настройка установки Windows отменена</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="845"/>
        <source>Windows options</source>
        <translation>Опции Windows</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="846"/>
        <source>Failed to prepare Windows modifications:
%1</source>
        <translation>Не удалось подготовить модификации Windows:
%1</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="861"/>
        <source>Windows modifications: %1 action(s), about %2 reserved on the device</source>
        <translation>Модификации Windows: действий — %1, зарезервировано около %2</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="878"/>
        <source>Job is incomplete: select an image and a device</source>
        <translation>Задание неполное: выберите образ и носитель</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="879"/>
        <source>Job is incomplete: select a device</source>
        <translation>Задание неполное: выберите носитель</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="885"/>
        <source>Write forbidden</source>
        <translation>Запись запрещена</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="886"/>
        <source>Write to this device is forbidden:
%1</source>
        <translation>Запись на этот носитель запрещена:
%1</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="891"/>
        <source>Confirm write</source>
        <translation>Подтверждение записи</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="892"/>
        <source>Writing to this device requires confirmation:
%1

Continue?</source>
        <translation>Запись на этот носитель требует подтверждения:
%1

Продолжить?</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="904"/>
        <source>The whole device %1 will be overwritten with %2.
All data on it will be destroyed permanently.

Continue?</source>
        <translation>Весь носитель %1 будет перезаписан (%2).
Все данные на нём будут безвозвратно уничтожены.

Продолжить?</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="917"/>
        <source>The whole device %1 will be repartitioned and formatted, and a portable Windows installation will be applied to it.
All data on it will be destroyed permanently.

Continue?</source>
        <translation>Носитель %1 будет заново размечен и отформатирован, на него будет применена переносная установка Windows.
Все данные на нём будут безвозвратно уничтожены.

Продолжить?</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="934"/>
        <source>CANCEL</source>
        <translation>ОТМЕНА</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="939"/>
        <source>Starting write...</source>
        <translation>Начало записи...</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="941"/>
        <source>Starting formatting of %1</source>
        <translation>Начало форматирования %1</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="943"/>
        <source>Starting secure erase of %1 (%2)</source>
        <translation>Начало безопасного стирания %1 (%2)</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="947"/>
        <source>Starting write: %1 → %2</source>
        <translation>Начало записи: %1 → %2</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="959"/>
        <source>Cancelling...</source>
        <translation>Отмена...</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="961"/>
        <source>Cancelling write...</source>
        <translation>Отмена записи...</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="972"/>
        <source>Write in progress</source>
        <translation>Идёт запись</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="973"/>
        <source>A write is in progress. Cancel it and exit?
The device may be left in an unusable state.</source>
        <translation>Идёт запись. Отменить её и выйти?
Носитель может остаться в нерабочем состоянии.</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="1019"/>
        <location filename="../../ui/MainWindow.cpp" line="1020"/>
        <source>Write cancelled</source>
        <translation>Запись отменена</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="1022"/>
        <source>Write failed: %1</source>
        <translation>Запись не удалась: %1</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="1025"/>
        <source>Write completed successfully, written %1</source>
        <translation>Запись успешно завершена, записано %1</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="1042"/>
        <source>Checking for updates...</source>
        <translation>Проверка обновлений...</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="1053"/>
        <source>A new Lufus version is available: %1 (you have %2). Download: %3</source>
        <translation>Доступна новая версия Lufus: %1 (у вас %2). Скачать: %3</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="1059"/>
        <source>Lufus is up to date (%1)</source>
        <translation>Установлена последняя версия Lufus (%1)</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="1069"/>
        <source>Could not check for updates: the network is unavailable (or the server is unreachable). Details: %1</source>
        <translation>Не удалось проверить обновления: сеть недоступна (или сервер не отвечает). Подробности: %1</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="1078"/>
        <location filename="../../ui/MainWindow.cpp" line="1423"/>
        <source>New version %1 is available (you have %2).</source>
        <translation>Доступна новая версия %1 (у вас %2).</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="1101"/>
        <source>Save log</source>
        <translation>Сохранение журнала</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="1102"/>
        <source>Text files (*.txt);;All files (*)</source>
        <translation>Текстовые файлы (*.txt);;Все файлы (*)</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="1108"/>
        <source>Save failed</source>
        <translation>Не удалось сохранить</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="1111"/>
        <source>Log saved: %1</source>
        <translation>Журнал сохранён: %1</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="1145"/>
        <source>Select a Windows image and an edition</source>
        <translation>Выберите образ Windows и редакцию</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="1148"/>
        <source>Windows To Go requires a device of at least %1</source>
        <translation>Для Windows To Go нужен носитель не меньше %1</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="1151"/>
        <source>Select a device</source>
        <translation>Выберите носитель</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="1161"/>
        <source>Select an image</source>
        <translation>Выберите образ</translation>
    </message>
    <message>
        <location filename="../../ui/MainWindow.cpp" line="1451"/>
        <source>OPEN</source>
        <translation>ОТКРЫТЬ</translation>
    </message>
</context>
<context>
    <name>lufus::MountGuard</name>
    <message>
        <location filename="../../core/MountGuard.cpp" line="95"/>
        <source>Empty mount point</source>
        <translation>Пустая точка монтирования</translation>
    </message>
</context>
<context>
    <name>lufus::PartitionTable</name>
    <message>
        <location filename="../../core/PartitionTable.cpp" line="377"/>
        <source>image is smaller than the GPT metadata area</source>
        <translation>образ меньше области метаданных GPT</translation>
    </message>
    <message>
        <location filename="../../core/PartitionTable.cpp" line="382"/>
        <source>no GPT signature</source>
        <translation>нет сигнатуры GPT</translation>
    </message>
    <message>
        <location filename="../../core/PartitionTable.cpp" line="385"/>
        <location filename="../../core/PartitionTable.cpp" line="433"/>
        <source>unexpected GPT header size</source>
        <translation>неожиданный размер заголовка GPT</translation>
    </message>
    <message>
        <location filename="../../core/PartitionTable.cpp" line="421"/>
        <source>GPT backup size does not match the expected value</source>
        <translation>размер резервной копии GPT не совпадает с ожидаемым</translation>
    </message>
    <message>
        <location filename="../../core/PartitionTable.cpp" line="430"/>
        <source>no GPT signature in the backup header</source>
        <translation>нет сигнатуры GPT в резервном заголовке</translation>
    </message>
    <message>
        <location filename="../../core/PartitionTable.cpp" line="390"/>
        <source>GPT entry array CRC mismatch</source>
        <translation>CRC массива записей GPT не сходится</translation>
    </message>
    <message>
        <location filename="../../core/PartitionTable.cpp" line="393"/>
        <source>GPT header CRC mismatch</source>
        <translation>CRC заголовка GPT не сходится</translation>
    </message>
    <message>
        <location filename="../../core/PartitionTable.cpp" line="436"/>
        <source>GPT backup entry array CRC mismatch</source>
        <translation>CRC массива записей резервной копии GPT не сходится</translation>
    </message>
    <message>
        <location filename="../../core/PartitionTable.cpp" line="439"/>
        <source>GPT backup header CRC mismatch</source>
        <translation>CRC заголовка резервной копии GPT не сходится</translation>
    </message>
    <message>
        <location filename="../../core/PartitionTable.cpp" line="442"/>
        <source>GPT backup is not at the end of the device</source>
        <translation>резервная копия GPT не в конце носителя</translation>
    </message>
    <message>
        <location filename="../../core/PartitionTable.cpp" line="445"/>
        <source>GPT backup entry array is misplaced</source>
        <translation>массив записей резервной копии GPT размещён неверно</translation>
    </message>
    <message>
        <location filename="../../core/PartitionTable.cpp" line="449"/>
        <source>GPT backup partition bounds do not match the primary header</source>
        <translation>границы разделов резервной копии GPT не совпадают с основным заголовком</translation>
    </message>
    <message>
        <location filename="../../core/PartitionTable.cpp" line="471"/>
        <source>failed to open image: %1</source>
        <translation>не удалось открыть образ: %1</translation>
    </message>
    <message>
        <location filename="../../core/PartitionTable.cpp" line="474"/>
        <source>image is smaller than a single sector</source>
        <translation>образ меньше одного сектора</translation>
    </message>
    <message>
        <location filename="../../core/PartitionTable.cpp" line="479"/>
        <source>failed to read the first sector of the image</source>
        <translation>не удалось прочитать первый сектор образа</translation>
    </message>
    <message>
        <location filename="../../core/PartitionTable.cpp" line="484"/>
        <location filename="../../core/PartitionTable.cpp" line="495"/>
        <source>image has no hybrid MBR: BIOS boot is not guaranteed</source>
        <translation>в образе нет гибридного MBR: загрузка в BIOS не гарантирована</translation>
    </message>
    <message>
        <location filename="../../core/PartitionTable.cpp" line="509"/>
        <source>partition %1: %2, starts at LBA %3, %4 sectors%5</source>
        <translation>раздел %1: %2, начинается с LBA %3, %4 секторов%5</translation>
    </message>
    <message>
        <location filename="../../core/PartitionTable.cpp" line="514"/>
        <source>, active</source>
        <translation>, активный</translation>
    </message>
</context>
<context>
    <name>lufus::Persistence</name>
    <message>
        <location filename="../../core/Persistence.cpp" line="70"/>
        <location filename="../../core/Persistence.cpp" line="110"/>
        <location filename="../../core/Persistence.cpp" line="126"/>
        <location filename="../../core/Persistence.cpp" line="153"/>
        <source>Persistence creation cancelled</source>
        <translation>Создание постоянного хранилища отменено</translation>
    </message>
    <message>
        <location filename="../../core/Persistence.cpp" line="75"/>
        <source>Persistence size is too small</source>
        <translation>Размер постоянного хранилища слишком мал</translation>
    </message>
    <message>
        <location filename="../../core/Persistence.cpp" line="82"/>
        <source>Failed to create persistence file: %1</source>
        <translation>Не удалось создать файл постоянного хранилища: %1</translation>
    </message>
    <message>
        <location filename="../../core/Persistence.cpp" line="87"/>
        <source>Failed to allocate persistence file: %1</source>
        <translation>Не удалось выделить место под файл постоянного хранилища: %1</translation>
    </message>
    <message>
        <location filename="../../core/Persistence.cpp" line="95"/>
        <source>Created persistence file: %1</source>
        <translation>Файл постоянного хранилища создан: %1</translation>
    </message>
    <message>
        <location filename="../../core/Persistence.cpp" line="104"/>
        <source>mkfs.ext4 not found: persistence cannot be formatted</source>
        <translation>mkfs.ext4 не найден: невозможно отформатировать постоянное хранилище</translation>
    </message>
    <message>
        <location filename="../../core/Persistence.cpp" line="118"/>
        <source>Failed to start %1</source>
        <translation>Не удалось запустить %1</translation>
    </message>
    <message>
        <location filename="../../core/Persistence.cpp" line="132"/>
        <source>Failed to format persistence file: %1</source>
        <translation>Не удалось отформатировать файл постоянного хранилища: %1</translation>
    </message>
    <message>
        <location filename="../../core/Persistence.cpp" line="138"/>
        <source>Persistence file ready: %1</source>
        <translation>Файл постоянного хранилища готов: %1</translation>
    </message>
    <message>
        <location filename="../../core/Persistence.cpp" line="162"/>
        <source>Failed to create persistence config: %1</source>
        <translation>Не удалось создать конфигурацию persistence: %1</translation>
    </message>
    <message>
        <location filename="../../core/Persistence.cpp" line="167"/>
        <source>Failed to write persistence config: %1</source>
        <translation>Не удалось записать конфигурацию persistence: %1</translation>
    </message>
    <message>
        <location filename="../../core/Persistence.cpp" line="175"/>
        <source>Created persistence config: %1</source>
        <translation>Создана конфигурация persistence: %1</translation>
    </message>
</context>
<context>
    <name>lufus::PersistencePanel</name>
    <message>
        <location filename="../../ui/PersistencePanel.cpp" line="18"/>
        <location filename="../../ui/PersistencePanel.cpp" line="106"/>
        <source>Persistent partition</source>
        <translation>Раздел постоянного хранилища</translation>
    </message>
    <message>
        <location filename="../../ui/PersistencePanel.cpp" line="21"/>
        <location filename="../../ui/PersistencePanel.cpp" line="107"/>
        <source>Persistent size (MB):</source>
        <translation>Размер постоянного хранилища (МБ):</translation>
    </message>
    <message>
        <location filename="../../ui/PersistencePanel.cpp" line="60"/>
        <location filename="../../ui/PersistencePanel.cpp" line="109"/>
        <source>Keep changes between sessions (Ubuntu, Linux Mint, Debian)</source>
        <translation>Сохранять изменения между сеансами (Ubuntu, Linux Mint, Debian)</translation>
    </message>
</context>
<context>
    <name>lufus::ProgressPanel</name>
    <message>
        <location filename="../../ui/ProgressPanel.cpp" line="129"/>
        <source>Speed: %1</source>
        <translation>Скорость: %1</translation>
    </message>
    <message>
        <location filename="../../ui/ProgressPanel.cpp" line="148"/>
        <source>  —  %1 of %2</source>
        <translation>  —  %1 из %2</translation>
    </message>
    <message>
        <location filename="../../ui/ProgressPanel.cpp" line="177"/>
        <source>ETA: %1</source>
        <translation>Осталось: %1</translation>
    </message>
</context>
<context>
    <name>lufus::RawWriter</name>
    <message>
        <location filename="../../core/RawWriter.cpp" line="79"/>
        <source>No image selected for writing</source>
        <translation>Образ не выбран для записи</translation>
    </message>
    <message>
        <location filename="../../core/RawWriter.cpp" line="83"/>
        <source>No target device selected for writing</source>
        <translation>Целевой носитель не выбран для записи</translation>
    </message>
    <message>
        <location filename="../../core/RawWriter.cpp" line="87"/>
        <source>Image and target device are the same file</source>
        <translation>Образ и целевой носитель — один и тот же файл</translation>
    </message>
    <message>
        <location filename="../../core/RawWriter.cpp" line="93"/>
        <source>Image not found: %1</source>
        <translation>Образ не найден: %1</translation>
    </message>
    <message>
        <location filename="../../core/RawWriter.cpp" line="99"/>
        <source>Image is empty: %1</source>
        <translation>Образ пуст: %1</translation>
    </message>
    <message>
        <location filename="../../core/RawWriter.cpp" line="114"/>
        <source>Image is larger than device: %1 needed, device holds %2</source>
        <translation>Образ больше носителя: нужно %1, носитель вмещает %2</translation>
    </message>
    <message>
        <location filename="../../core/RawWriter.cpp" line="131"/>
        <source>Failed to open image: %1</source>
        <translation>Не удалось открыть образ: %1</translation>
    </message>
    <message>
        <location filename="../../core/RawWriter.cpp" line="149"/>
        <source>Error reading image at offset %1: %2</source>
        <translation>Ошибка чтения образа по смещению %1: %2</translation>
    </message>
    <message>
        <location filename="../../core/RawWriter.cpp" line="155"/>
        <source>Image ended earlier than expected at offset %1</source>
        <translation>Образ закончился раньше ожидаемого по смещению %1</translation>
    </message>
    <message>
        <location filename="../../core/RawWriter.cpp" line="173"/>
        <source>Error writing to device at offset %1: %2</source>
        <translation>Ошибка записи на носитель по смещению %1: %2</translation>
    </message>
    <message>
        <location filename="../../core/RawWriter.cpp" line="174"/>
        <source>write</source>
        <translation>запись</translation>
    </message>
    <message>
        <location filename="../../core/RawWriter.cpp" line="179"/>
        <source>Device stopped accepting data at offset %1</source>
        <translation>Носитель перестал принимать данные по смещению %1</translation>
    </message>
    <message>
        <location filename="../../core/RawWriter.cpp" line="206"/>
        <source>Failed to open image for verification: %1</source>
        <translation>Не удалось открыть образ для проверки: %1</translation>
    </message>
    <message>
        <location filename="../../core/RawWriter.cpp" line="225"/>
        <source>Verification aborted: image is unreadable at offset %1</source>
        <translation>Проверка прервана: образ не читается по смещению %1</translation>
    </message>
    <message>
        <location filename="../../core/RawWriter.cpp" line="241"/>
        <source>Device is unreadable at offset %1: %2</source>
        <translation>Носитель не читается по смещению %1: %2</translation>
    </message>
    <message>
        <location filename="../../core/RawWriter.cpp" line="242"/>
        <source>read</source>
        <translation>чтение</translation>
    </message>
    <message>
        <location filename="../../core/RawWriter.cpp" line="247"/>
        <source>Device returned less data than written: truncated at offset %1</source>
        <translation>Носитель вернул меньше данных, чем записано: обрыв по смещению %1</translation>
    </message>
    <message>
        <location filename="../../core/RawWriter.cpp" line="263"/>
        <source>Data on device does not match image at offset %1</source>
        <translation>Данные на носителе не совпадают с образом по смещению %1</translation>
    </message>
    <message>
        <location filename="../../core/RawWriter.cpp" line="287"/>
        <source>Write chunk size cannot be zero</source>
        <translation>Размер порции записи не может быть нулевым</translation>
    </message>
    <message>
        <location filename="../../core/RawWriter.cpp" line="303"/>
        <source>Failed to open device for writing: %1</source>
        <translation>Не удалось открыть носитель для записи: %1</translation>
    </message>
    <message>
        <location filename="../../core/RawWriter.cpp" line="312"/>
        <source>Failed to flush data to device: %1</source>
        <translation>Не удалось сбросить данные на носитель: %1</translation>
    </message>
    <message>
        <location filename="../../core/RawWriter.cpp" line="349"/>
        <source>Failed to open device for verification: %1</source>
        <translation>Не удалось открыть носитель для проверки: %1</translation>
    </message>
    <message>
        <source>Write cancelled</source>
        <translation type="vanished">Запись отменена</translation>
    </message>
</context>
<context>
    <name>lufus::RegistryHive</name>
    <message>
        <location filename="../../core/windows/RegistryHive.cpp" line="50"/>
        <source>Failed to launch %1: %2</source>
        <translation>Не удалось запустить %1: %2</translation>
    </message>
    <message>
        <location filename="../../core/windows/RegistryHive.cpp" line="61"/>
        <location filename="../../core/windows/RegistryHive.cpp" line="77"/>
        <source>Cancelled</source>
        <translation>Отменено</translation>
    </message>
    <message>
        <location filename="../../core/windows/RegistryHive.cpp" line="68"/>
        <source>%1 did not finish in time</source>
        <translation>%1 не завершился вовремя</translation>
    </message>
    <message>
        <location filename="../../core/windows/RegistryHive.cpp" line="85"/>
        <source>%1 crashed</source>
        <translation>%1 завершился аварийно</translation>
    </message>
    <message>
        <location filename="../../core/windows/RegistryHive.cpp" line="151"/>
        <source>Registry tool %1 not found in PATH. Needed to disable the TPM, Secure Boot and RAM checks. Install the &apos;chntpw&apos; package.</source>
        <translation>Утилита реестра %1 не найдена в PATH. Нужна, чтобы отключить проверки TPM, Secure Boot и объёма ОЗУ. Установите пакет «chntpw».</translation>
    </message>
    <message>
        <location filename="../../core/windows/RegistryHive.cpp" line="165"/>
        <source>Registry key specification contains a character that breaks the .reg format</source>
        <translation>В описании ключа реестра есть символ, ломающий формат .reg</translation>
    </message>
    <message>
        <location filename="../../core/windows/RegistryHive.cpp" line="173"/>
        <source>Registry key prefix is empty</source>
        <translation>Путь к корню реестра пуст</translation>
    </message>
    <message>
        <location filename="../../core/windows/RegistryHive.cpp" line="243"/>
        <source>No registry values to write</source>
        <translation>Нет значений реестра для записи</translation>
    </message>
    <message>
        <location filename="../../core/windows/RegistryHive.cpp" line="249"/>
        <source>Registry hive not found: %1</source>
        <translation>Hive реестра не найден: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/RegistryHive.cpp" line="257"/>
        <location filename="../../core/windows/RegistryHive.cpp" line="311"/>
        <source>Cannot create temporary directory: %1</source>
        <translation>Не удалось создать временный каталог: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/RegistryHive.cpp" line="266"/>
        <location filename="../../core/windows/RegistryHive.cpp" line="273"/>
        <source>Cannot write %1: %2</source>
        <translation>Не удалось записать %1: %2</translation>
    </message>
    <message>
        <location filename="../../core/windows/RegistryHive.cpp" line="293"/>
        <source>Registry import failed: %1</source>
        <translation>Импорт в реестр не удался: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/RegistryHive.cpp" line="331"/>
        <source>Cannot read %1: %2</source>
        <translation>Не удалось прочитать %1: %2</translation>
    </message>
    <message>
        <location filename="../../core/windows/RegistryHive.cpp" line="340"/>
        <source>Registry key %1%2 has %3 of %4 expected values</source>
        <translation>Ключ реестра %1%2 содержит %3 из %4 ожидаемых значений</translation>
    </message>
    <message>
        <location filename="../../core/windows/RegistryHive.cpp" line="350"/>
        <source>Registry value is 0x%1, expected 0x%2</source>
        <translation>Значение реестра 0x%1, ожидалось 0x%2</translation>
    </message>
</context>
<context>
    <name>lufus::RootAuthority</name>
    <message>
        <location filename="../../core/RootAuthority.cpp" line="119"/>
        <location filename="../../core/RootAuthority.cpp" line="273"/>
        <source>Write cancelled</source>
        <translation>Запись отменена</translation>
    </message>
    <message>
        <location filename="../../core/RootAuthority.cpp" line="123"/>
        <source>Privileged process crashed</source>
        <translation>Привилегированный процесс аварийно завершился</translation>
    </message>
    <message>
        <location filename="../../core/RootAuthority.cpp" line="126"/>
        <source>Process finished with exit code %1</source>
        <translation>Процесс завершился с кодом %1</translation>
    </message>
    <message>
        <source>Failed to launch pkexec: %1</source>
        <translation type="vanished">Не удалось запустить pkexec: %1</translation>
    </message>
    <message>
        <location filename="../../core/RootAuthority.cpp" line="139"/>
        <location filename="../../core/RootAuthority.cpp" line="186"/>
        <source>Failed to launch the privileged worker: %1</source>
        <translation>Не удалось запустить привилегированный воркер: %1</translation>
    </message>
    <message>
        <location filename="../../core/RootAuthority.cpp" line="141"/>
        <source>Process error: %1</source>
        <translation>Ошибка процесса: %1</translation>
    </message>
    <message>
        <location filename="../../core/RootAuthority.cpp" line="193"/>
        <source>Process is not running</source>
        <translation>Процесс не запущен</translation>
    </message>
    <message>
        <location filename="../../core/RootAuthority.cpp" line="241"/>
        <source>Invalid JSON from worker: %1</source>
        <translation>Некорректный JSON от воркера: %1</translation>
    </message>
    <message>
        <location filename="../../core/RootAuthority.cpp" line="275"/>
        <source>Unknown event type: %1</source>
        <translation>Неизвестный тип события: %1</translation>
    </message>
</context>
<context>
    <name>lufus::SecureErase</name>
    <message>
        <location filename="../../core/SecureErase.cpp" line="75"/>
        <source>Failed to write</source>
        <translation>Не удалось записать данные</translation>
    </message>
    <message>
        <location filename="../../core/SecureErase.cpp" line="92"/>
        <source>Failed to read random data</source>
        <translation>Не удалось прочитать случайные данные</translation>
    </message>
    <message>
        <location filename="../../core/SecureErase.cpp" line="96"/>
        <source>Random data source ended early</source>
        <translation>Источник случайных данных неожиданно закончился</translation>
    </message>
    <message>
        <location filename="../../core/SecureErase.cpp" line="112"/>
        <source>Erase chunk size cannot be zero</source>
        <translation>Размер блока стирания не может быть нулевым</translation>
    </message>
    <message>
        <location filename="../../core/SecureErase.cpp" line="147"/>
        <location filename="../../core/SecureErase.cpp" line="179"/>
        <source>Failed to open device for writing: %1</source>
        <translation>Не удалось открыть носитель для записи: %1</translation>
    </message>
    <message>
        <location filename="../../core/SecureErase.cpp" line="155"/>
        <source>Cannot determine the device size: %1</source>
        <translation>Не удалось определить размер носителя: %1</translation>
    </message>
    <message>
        <location filename="../../core/SecureErase.cpp" line="194"/>
        <source>Failed to allocate the erase buffer</source>
        <translation>Не удалось выделить буфер стирания</translation>
    </message>
    <message>
        <location filename="../../core/SecureErase.cpp" line="202"/>
        <source>Failed to open random data source</source>
        <translation>Не удалось открыть источник случайных данных</translation>
    </message>
    <message>
        <location filename="../../core/SecureErase.cpp" line="243"/>
        <source>Failed to flush data to device</source>
        <translation>Не удалось сбросить данные на носитель</translation>
    </message>
</context>
<context>
    <name>lufus::SyslinuxTool</name>
    <message>
        <location filename="../../core/SyslinuxTool.cpp" line="27"/>
        <source>Failed to start %1: %2</source>
        <translation>Не удалось запустить %1: %2</translation>
    </message>
    <message>
        <location filename="../../core/SyslinuxTool.cpp" line="44"/>
        <location filename="../../core/SyslinuxTool.cpp" line="208"/>
        <source>Syslinux install cancelled</source>
        <translation>Установка Syslinux отменена</translation>
    </message>
    <message>
        <location filename="../../core/SyslinuxTool.cpp" line="55"/>
        <source>%1 timed out</source>
        <translation>Превышено время ожидания %1</translation>
    </message>
    <message>
        <location filename="../../core/SyslinuxTool.cpp" line="69"/>
        <source>%1 exited with code %2</source>
        <translation>%1 завершился с кодом %2</translation>
    </message>
    <message>
        <location filename="../../core/SyslinuxTool.cpp" line="213"/>
        <location filename="../../core/SyslinuxTool.cpp" line="247"/>
        <location filename="../../core/SyslinuxTool.cpp" line="306"/>
        <source>Unsafe syslinux directory: %1</source>
        <translation>Небезопасный каталог syslinux: %1</translation>
    </message>
    <message>
        <location filename="../../core/SyslinuxTool.cpp" line="220"/>
        <source>syslinux not found: BIOS boot cannot be installed</source>
        <translation>syslinux не найден: установка BIOS-загрузки невозможна</translation>
    </message>
    <message>
        <location filename="../../core/SyslinuxTool.cpp" line="228"/>
        <source>Using syslinux %1</source>
        <translation>Используется syslinux %1</translation>
    </message>
    <message>
        <location filename="../../core/SyslinuxTool.cpp" line="231"/>
        <source>Using syslinux: %1</source>
        <translation>Используется syslinux: %1</translation>
    </message>
    <message>
        <location filename="../../core/SyslinuxTool.cpp" line="254"/>
        <source>syslinux module directory not found</source>
        <translation>Каталог модулей syslinux не найден</translation>
    </message>
    <message>
        <location filename="../../core/SyslinuxTool.cpp" line="267"/>
        <source>Failed to create directory: %1</source>
        <translation>Не удалось создать каталог: %1</translation>
    </message>
    <message>
        <location filename="../../core/SyslinuxTool.cpp" line="279"/>
        <source>Failed to replace module: %1</source>
        <translation>Не удалось заменить модуль: %1</translation>
    </message>
    <message>
        <location filename="../../core/SyslinuxTool.cpp" line="284"/>
        <source>Failed to copy module: %1</source>
        <translation>Не удалось скопировать модуль: %1</translation>
    </message>
    <message>
        <location filename="../../core/SyslinuxTool.cpp" line="292"/>
        <source>Syslinux modules copied: %1</source>
        <translation>Скопировано модулей Syslinux: %1</translation>
    </message>
    <message>
        <location filename="../../core/SyslinuxTool.cpp" line="330"/>
        <source>No syslinux/isolinux config found in %1</source>
        <translation>В %1 не найден конфиг syslinux/isolinux</translation>
    </message>
    <message>
        <location filename="../../core/SyslinuxTool.cpp" line="339"/>
        <source>Failed to create syslinux.cfg from isolinux.cfg</source>
        <translation>Не удалось создать syslinux.cfg из isolinux.cfg</translation>
    </message>
    <message>
        <location filename="../../core/SyslinuxTool.cpp" line="345"/>
        <source>Created syslinux.cfg from isolinux.cfg</source>
        <translation>syslinux.cfg создан из isolinux.cfg</translation>
    </message>
</context>
<context>
    <name>lufus::TranslationManager</name>
    <message>
        <location filename="../../core/TranslationManager.cpp" line="38"/>
        <source>System language</source>
        <translation>Системный</translation>
    </message>
</context>
<context>
    <name>lufus::UpdateChecker</name>
    <message>
        <location filename="../../core/UpdateChecker.cpp" line="35"/>
        <source>Update check is unavailable: no network client</source>
        <translation>Проверка обновлений недоступна: нет сетевого клиента</translation>
    </message>
    <message>
        <location filename="../../core/UpdateChecker.cpp" line="49"/>
        <source>The update server returned an unexpected response (HTTP %1)</source>
        <translation>Сервер обновлений вернул неожиданный ответ (HTTP %1)</translation>
    </message>
    <message>
        <location filename="../../core/UpdateChecker.cpp" line="57"/>
        <source>Could not parse the update server response</source>
        <translation>Не удалось разобрать ответ сервера обновлений</translation>
    </message>
    <message>
        <location filename="../../core/UpdateChecker.cpp" line="91"/>
        <source>The update server returned no releases</source>
        <translation>Сервер обновлений не вернул ни одного релиза</translation>
    </message>
</context>
<context>
    <name>lufus::WimTool</name>
    <message>
        <location filename="../../core/windows/WimTool.cpp" line="58"/>
        <source>Failed to launch %1: %2</source>
        <translation>не удалось запустить %1: %2</translation>
    </message>
    <message>
        <location filename="../../core/windows/WimTool.cpp" line="104"/>
        <location filename="../../core/windows/WimTool.cpp" line="125"/>
        <location filename="../../core/windows/WimTool.cpp" line="670"/>
        <source>Cancelled</source>
        <translation>Отменено</translation>
    </message>
    <message>
        <location filename="../../core/windows/WimTool.cpp" line="114"/>
        <source>%1 did not finish in time</source>
        <translation>%1 не завершился вовремя</translation>
    </message>
    <message>
        <location filename="../../core/windows/WimTool.cpp" line="139"/>
        <source>%1 crashed</source>
        <translation>%1 завершился аварийно</translation>
    </message>
    <message>
        <location filename="../../core/windows/WimTool.cpp" line="149"/>
        <source>%1: %2</source>
        <translation>%1: %2</translation>
    </message>
    <message>
        <location filename="../../core/windows/WimTool.cpp" line="200"/>
        <source>wimlib-imagex not found: Windows modifications are unavailable</source>
        <translation>wimlib-imagex не найден: модификации Windows недоступны</translation>
    </message>
    <message>
        <location filename="../../core/windows/WimTool.cpp" line="308"/>
        <source>Malformed WIM description: %1</source>
        <translation>повреждено описание WIM: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WimTool.cpp" line="313"/>
        <source>Not a WIM description</source>
        <translation>это не описание WIM</translation>
    </message>
    <message>
        <location filename="../../core/windows/WimTool.cpp" line="317"/>
        <source>The WIM contains no images</source>
        <translation>в WIM нет ни одного образа</translation>
    </message>
    <message>
        <location filename="../../core/windows/WimTool.cpp" line="336"/>
        <source>Boot Index field not found in the WIM header</source>
        <translation>Поле Boot Index не найдено в заголовке WIM</translation>
    </message>
    <message>
        <location filename="../../core/windows/WimTool.cpp" line="437"/>
        <source>Edition %1</source>
        <translation>Редакция %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WimTool.cpp" line="443"/>
        <location filename="../../core/windows/WimTool.cpp" line="465"/>
        <location filename="../../core/windows/WimTool.cpp" line="488"/>
        <location filename="../../core/windows/WimTool.cpp" line="575"/>
        <location filename="../../core/windows/WimTool.cpp" line="658"/>
        <location filename="../../core/windows/WimTool.cpp" line="685"/>
        <source>WIM file not found: %1</source>
        <translation>файл WIM не найден: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WimTool.cpp" line="457"/>
        <source>Failed to read the WIM description</source>
        <translation>не удалось прочитать описание WIM</translation>
    </message>
    <message>
        <location filename="../../core/windows/WimTool.cpp" line="534"/>
        <source>Empty path inside the image</source>
        <translation>пустой путь внутри образа</translation>
    </message>
    <message>
        <location filename="../../core/windows/WimTool.cpp" line="542"/>
        <source>Invalid character in a path: %1</source>
        <translation>недопустимый символ в пути: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WimTool.cpp" line="551"/>
        <source>Invalid path inside the image: %1</source>
        <translation>недопустимый путь внутри образа: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WimTool.cpp" line="557"/>
        <source>Path leaves the image directory: %1</source>
        <translation>путь выходит за пределы образа: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WimTool.cpp" line="579"/>
        <source>Failed to create directory: %1</source>
        <translation>не удалось создать каталог: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WimTool.cpp" line="613"/>
        <source>Source file is not set for %1</source>
        <translation>не задан исходный файл для %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WimTool.cpp" line="634"/>
        <source>WIM file is not set</source>
        <translation>Файл WIM не задан</translation>
    </message>
    <message>
        <location filename="../../core/windows/WimTool.cpp" line="638"/>
        <source>Invalid image index: %1</source>
        <translation>Некорректный номер образа: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WimTool.cpp" line="642"/>
        <source>The destination is not set</source>
        <translation>Назначение не задано</translation>
    </message>
</context>
<context>
    <name>lufus::WindowsApplier</name>
    <message>
        <location filename="../../core/windows/WindowsApplier.cpp" line="25"/>
        <source>Failed to create directory %1</source>
        <translation>Не удалось создать каталог %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsApplier.cpp" line="33"/>
        <location filename="../../core/windows/WindowsApplier.cpp" line="40"/>
        <source>Failed to write %1: %2</source>
        <translation>Не удалось записать %1: %2</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsApplier.cpp" line="109"/>
        <location filename="../../core/windows/WindowsApplier.cpp" line="116"/>
        <source>Cannot modify the Windows image: %1</source>
        <translation>Не удалось изменить образ Windows: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsApplier.cpp" line="120"/>
        <source>Windows modifications require a mounted partition</source>
        <translation>Модификации Windows требуют примонтированного раздела</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsApplier.cpp" line="129"/>
        <source>Transformation does not specify a WIM file</source>
        <translation>Преобразование не указывает файл WIM</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsApplier.cpp" line="141"/>
        <source>Failed to create a temporary directory: %1</source>
        <translation>Не удалось создать временный каталог: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsApplier.cpp" line="152"/>
        <source>WIM file not found on the media: %1</source>
        <translation>Файл WIM не найден на носителе: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsApplier.cpp" line="164"/>
        <source>Cannot read the boot image index of %1: %2</source>
        <translation>Не удалось прочитать индекс загрузочного образа %1: %2</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsApplier.cpp" line="169"/>
        <source>Boot image index of %1: %2</source>
        <translation>Индекс загрузочного образа %1: %2</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsApplier.cpp" line="187"/>
        <source>Unsafe registry key in job: %1</source>
        <translation>Небезопасный ключ реестра в задании: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsApplier.cpp" line="194"/>
        <source>Failed to extract %1 from %2: %3</source>
        <translation>Не удалось извлечь %1 из %2: %3</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsApplier.cpp" line="203"/>
        <source>Extracted %1 from %2</source>
        <translation>Извлечено %1 из %2</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsApplier.cpp" line="211"/>
        <source>Failed to patch %1 in %2: %3</source>
        <translation>Не удалось изменить %1 в %2: %3</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsApplier.cpp" line="215"/>
        <source>Registry key %1 patched in %2</source>
        <translation>Ключ реестра %1 изменён в %2</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsApplier.cpp" line="245"/>
        <source>Failed to update %1: %2</source>
        <translation>Не удалось обновить %1: %2</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsApplier.cpp" line="250"/>
        <source>Updated %1 (%2 change(s))</source>
        <translation>Обновлён %1 (изменений: %2)</translation>
    </message>
</context>
<context>
    <name>lufus::WindowsCustomizer</name>
    <message>
        <location filename="../../core/windows/WindowsCustomizer.cpp" line="39"/>
        <source>boot.wim not found: TPM/Secure Boot/RAM requirements cannot be bypassed offline</source>
        <translation>boot.wim не найден: требования TPM/Secure Boot/ОЗУ нельзя обойти офлайн</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsCustomizer.cpp" line="61"/>
        <source>Estimated size (%1 bytes) exceeds target media size (%2 bytes)</source>
        <translation>Расчётный объём (%1 байт) больше объёма носителя (%2 байт)</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsCustomizer.cpp" line="116"/>
        <source>Cannot generate autounattend.xml: %1</source>
        <translation>Не удалось собрать autounattend.xml: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsCustomizer.cpp" line="136"/>
        <source>autounattend.xml has no &lt;WindowsPE&gt; section: placing in Panther folder</source>
        <translation>В autounattend.xml нет секции &lt;WindowsPE&gt;: файл кладётся в папку Panther</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsCustomizer.cpp" line="140"/>
        <source>boot.wim not found: autounattend.xml will be placed on the media as sources/$OEM$/$$/Panther/unattend.xml</source>
        <translation>boot.wim не найден: autounattend.xml будет помещён на носитель как sources/$OEM$/$$/Panther/unattend.xml</translation>
    </message>
</context>
<context>
    <name>lufus::WindowsImage</name>
    <message>
        <location filename="../../core/windows/WindowsImage.cpp" line="145"/>
        <source>sources/boot.wim not found: the hardware requirements bypass will not work</source>
        <translation>sources/boot.wim не найден: обход требований к оборудованию не будет работать</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsImage.cpp" line="150"/>
        <source>the install image is larger than 4 GB: an NTFS partition is required</source>
        <translation>образ установки больше 4 ГБ: требуется раздел NTFS</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsImage.cpp" line="379"/>
        <source>image not found: %1</source>
        <translation>образ не найден: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsImage.cpp" line="388"/>
        <source>failed to read the image: %1</source>
        <translation>не удалось прочитать образ: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsImage.cpp" line="426"/>
        <source>Windows detection requires libarchive: rebuild with LUFUS_WITH_LIBARCHIVE</source>
        <translation>для определения Windows нужен libarchive: пересоберите с LUFUS_WITH_LIBARCHIVE</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsImage.cpp" line="499"/>
        <source>not a Windows installation image</source>
        <translation>это не установочный образ Windows</translation>
    </message>
</context>
<context>
    <name>lufus::WindowsIsoService</name>
    <message>
        <location filename="../../core/download/WindowsIsoService.cpp" line="137"/>
        <source>Could not retrieve ov-df data</source>
        <translation>Не удалось получить данные ov-df</translation>
    </message>
    <message>
        <location filename="../../core/download/WindowsIsoService.cpp" line="161"/>
        <source>Could not parse languages</source>
        <translation>Не удалось разобрать список языков</translation>
    </message>
    <message>
        <location filename="../../core/download/WindowsIsoService.cpp" line="209"/>
        <source>No SKUs available for the selected language</source>
        <translation>Для выбранного языка нет доступных SKU</translation>
    </message>
    <message>
        <location filename="../../core/download/WindowsIsoService.cpp" line="241"/>
        <source>Could not retrieve ISO download links</source>
        <translation>Не удалось получить ссылки для загрузки ISO</translation>
    </message>
</context>
<context>
    <name>lufus::WindowsOptionsPanel</name>
    <message>
        <location filename="../../ui/WindowsOptionsPanel.cpp" line="18"/>
        <source>Customize Windows installation?</source>
        <translation>Настроить установку Windows?</translation>
    </message>
    <message>
        <location filename="../../ui/WindowsOptionsPanel.cpp" line="30"/>
        <source>Windows To Go: first start</source>
        <translation>Windows To Go: первый запуск</translation>
    </message>
    <message>
        <location filename="../../ui/WindowsOptionsPanel.cpp" line="46"/>
        <source>Remove requirements</source>
        <translation>Снять требования</translation>
    </message>
    <message>
        <location filename="../../ui/WindowsOptionsPanel.cpp" line="50"/>
        <source>Remove TPM / Secure Boot / RAM requirements</source>
        <translation>Снять требования TPM / Secure Boot / ОЗУ</translation>
    </message>
    <message>
        <location filename="../../ui/WindowsOptionsPanel.cpp" line="54"/>
        <source>Remove TPM 2.0 check</source>
        <translation>Снять проверку TPM 2.0</translation>
    </message>
    <message>
        <location filename="../../ui/WindowsOptionsPanel.cpp" line="59"/>
        <source>Remove Secure Boot check</source>
        <translation>Снять проверку Secure Boot</translation>
    </message>
    <message>
        <location filename="../../ui/WindowsOptionsPanel.cpp" line="64"/>
        <source>Remove 4GB+ RAM requirement</source>
        <translation>Снять требование 4 ГБ+ ОЗУ</translation>
    </message>
    <message>
        <location filename="../../ui/WindowsOptionsPanel.cpp" line="72"/>
        <source>Create local account</source>
        <translation>Создать локальную учётную запись</translation>
    </message>
    <message>
        <location filename="../../ui/WindowsOptionsPanel.cpp" line="76"/>
        <source>Skip online account requirement (OOBE)</source>
        <translation>Пропустить требование учётной записи Microsoft (OOBE)</translation>
    </message>
    <message>
        <location filename="../../ui/WindowsOptionsPanel.cpp" line="81"/>
        <source>Username:</source>
        <translation>Имя пользователя:</translation>
    </message>
    <message>
        <location filename="../../ui/WindowsOptionsPanel.cpp" line="84"/>
        <source>Username</source>
        <translation>Имя пользователя</translation>
    </message>
    <message>
        <location filename="../../ui/WindowsOptionsPanel.cpp" line="93"/>
        <source>Password:</source>
        <translation>Пароль:</translation>
    </message>
    <message>
        <location filename="../../ui/WindowsOptionsPanel.cpp" line="96"/>
        <source>Password (optional)</source>
        <translation>Пароль (необязательно)</translation>
    </message>
    <message>
        <location filename="../../ui/WindowsOptionsPanel.cpp" line="107"/>
        <source>Privacy &amp; Telemetry</source>
        <translation>Приватность и телеметрия</translation>
    </message>
    <message>
        <location filename="../../ui/WindowsOptionsPanel.cpp" line="111"/>
        <source>Disable data collection (ProtectYourPC=3)</source>
        <translation>Отключить сбор данных (ProtectYourPC=3)</translation>
    </message>
    <message>
        <location filename="../../ui/WindowsOptionsPanel.cpp" line="118"/>
        <source>Secure Boot policy</source>
        <translation>Политика Secure Boot</translation>
    </message>
    <message>
        <location filename="../../ui/WindowsOptionsPanel.cpp" line="122"/>
        <source>Apply SkuSiPolicy.p7b at first logon (KB5042562)</source>
        <translation>Применить SkuSiPolicy.p7b при первом входе (KB5042562)</translation>
    </message>
    <message>
        <location filename="../../ui/WindowsOptionsPanel.cpp" line="132"/>
        <source>OK</source>
        <translation>OK</translation>
    </message>
    <message>
        <location filename="../../ui/WindowsOptionsPanel.cpp" line="133"/>
        <source>Cancel</source>
        <translation>Отмена</translation>
    </message>
    <message>
        <location filename="../../ui/WindowsOptionsPanel.cpp" line="240"/>
        <source>Username cannot be empty</source>
        <translation>Имя пользователя не может быть пустым</translation>
    </message>
    <message>
        <location filename="../../ui/WindowsOptionsPanel.cpp" line="244"/>
        <source>Username may contain only letters, digits, spaces, hyphen and underscore</source>
        <translation>Имя пользователя может содержать только буквы, цифры, пробел, дефис и подчёркивание</translation>
    </message>
    <message>
        <location filename="../../ui/WindowsOptionsPanel.cpp" line="255"/>
        <source>Invalid input</source>
        <translation>Неверный ввод</translation>
    </message>
    <message>
        <location filename="../../ui/WindowsOptionsPanel.cpp" line="261"/>
        <source>Invalid options</source>
        <translation>Неверные опции</translation>
    </message>
</context>
<context>
    <name>lufus::WindowsToGoWriter</name>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="201"/>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="303"/>
        <source>Failed to create EFI\Microsoft\Boot on ESP</source>
        <translation>Не удалось создать EFI\Microsoft\Boot на ESP</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="211"/>
        <source>Extracting %1 from WIM image %2...</source>
        <translation>Извлечение %1 из образа WIM %2...</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="228"/>
        <source>Failed to start wimlib-imagex</source>
        <translation>Не удалось запустить wimlib-imagex</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="242"/>
        <source>Failed to extract bootmgfw.efi from WIM: %1</source>
        <translation>Не удалось извлечь bootmgfw.efi из WIM: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="261"/>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="280"/>
        <source>Failed to move bootmgfw.efi to ESP</source>
        <translation>Не удалось переместить bootmgfw.efi на ESP</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="271"/>
        <source>bootmgfw.efi was not extracted to ESP</source>
        <translation>bootmgfw.efi не был извлечён на ESP</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="287"/>
        <source>Successfully extracted bootmgfw.efi to ESP</source>
        <translation>Успешно извлечён bootmgfw.efi на ESP</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="310"/>
        <source>Failed to create a temporary directory</source>
        <translation>Не удалось создать временный каталог</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="315"/>
        <source>Extracting Windows\Boot\EFI from WIM image %1...</source>
        <translation>Извлечение Windows\Boot\EFI из образа WIM %1...</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="328"/>
        <source>Windows\Boot\EFI was not extracted from WIM</source>
        <translation>Windows\Boot\EFI не извлечён из WIM</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="339"/>
        <source>Successfully extracted the full boot tree to ESP</source>
        <translation>Дерево загрузчика полностью извлечено на ESP</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="361"/>
        <source>Extracting Windows\Boot\Fonts from WIM image %1...</source>
        <translation>Извлечение Windows\Boot\Fonts из образа WIM %1...</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="385"/>
        <source>Successfully extracted fonts to ESP</source>
        <translation>Успешно извлечены шрифты на ESP</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="493"/>
        <source>No filesystem with enough space for the temporary WIM (about %1 required)</source>
        <translation>Нет файловой системы с достаточным местом для временного WIM (нужно около %1)</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="498"/>
        <source>Not enough free space for the temporary WIM: %1 required, %2 available in %3</source>
        <translation>Недостаточно свободного места для временного WIM: нужно %1, доступно %2 в %3</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="551"/>
        <source>Copied %1 files (%2)</source>
        <translation>Скопировано файлов: %1 (%2)</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="598"/>
        <source>GPT: %1</source>
        <translation>GPT: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="785"/>
        <source>Windows To Go requires a device of at least %1</source>
        <translation>Для Windows To Go нужен носитель не меньше %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="793"/>
        <source>The image content size is unknown; cannot plan the layout</source>
        <translation>Размер содержимого образа неизвестен; невозможно спланировать разметку</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="801"/>
        <source>The device is too small for the GPT layout</source>
        <translation>Носитель слишком мал для разметки GPT</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="809"/>
        <source>Failed to generate the disk GUID</source>
        <translation>Не удалось сгенерировать GUID диска</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="816"/>
        <source>EFI system partition</source>
        <translation>Раздел EFI</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="827"/>
        <source>Failed to generate the ESP GUID</source>
        <translation>Не удалось сгенерировать GUID раздела ESP</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="833"/>
        <source>Windows</source>
        <translation>Windows</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="839"/>
        <source>The device is too small for the Windows partition</source>
        <translation>Носитель слишком мал для раздела Windows</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="849"/>
        <source>Failed to generate the Windows GUID</source>
        <translation>Не удалось сгенерировать GUID раздела Windows</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="856"/>
        <source>Not enough space: about %1 is required, the Windows partition is %2</source>
        <translation>Недостаточно места: требуется около %1, а раздел Windows — %2</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="864"/>
        <source>Device usage: %1 of %2</source>
        <translation>Занято носителя: %1 из %2</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="930"/>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="945"/>
        <source>Warning: could not unmount the device: %1</source>
        <translation>Предупреждение: не удалось размонтировать носитель: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="961"/>
        <source>The job is not a Windows To Go job</source>
        <translation>Задание не является заданием Windows To Go</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="965"/>
        <source>Windows To Go requires GPT and UEFI</source>
        <translation>Для Windows To Go нужны GPT и UEFI</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="969"/>
        <source>No Windows edition is selected</source>
        <translation>Редакция Windows не выбрана</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="973"/>
        <source>The image is not a Windows installation image</source>
        <translation>Образ не является установочным образом Windows</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="984"/>
        <source>Preparing Windows To Go: %1</source>
        <translation>Подготовка Windows To Go: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="995"/>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1788"/>
        <source>Failed to unmount the device: %1</source>
        <translation>Не удалось размонтировать носитель: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1005"/>
        <source>Failed to determine the device size: %1</source>
        <translation>Не удалось определить размер носителя: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1013"/>
        <source>Cannot plan the Windows To Go layout</source>
        <translation>Не удалось спланировать разметку Windows To Go</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1032"/>
        <source>The prepared WIM was rejected; extracting the image again</source>
        <translation>Подготовленный WIM отклонён; образ будет извлечён заново</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1040"/>
        <source>The prepared WIM was not found: %1</source>
        <translation>Подготовленный WIM не найден: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1056"/>
        <source>Failed to create a temporary directory in %1</source>
        <translation>Не удалось создать временный каталог в %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1078"/>
        <source>The extracted WIM was not found: %1</source>
        <translation>Извлечённый WIM не найден: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1086"/>
        <source>Reading the WIM description...</source>
        <translation>Чтение описания WIM...</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1105"/>
        <source>Available WIM images in the staged file:</source>
        <translation>Доступные образы в подготовленном WIM:</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1120"/>
        <source>Edition %1 was not found in the WIM</source>
        <translation>Редакция %1 не найдена в WIM</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1127"/>
        <source>Selected edition: %1 (build %2)</source>
        <translation>Выбранная редакция: %1 (сборка %2)</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1137"/>
        <source>The edition name cannot be stored in the BCD (%1); using &quot;Windows&quot;</source>
        <translation></translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1147"/>
        <source>The layout has no ESP or Windows partition</source>
        <translation>В разметке нет раздела ESP или Windows</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1153"/>
        <source>Clearing the beginning of the device...</source>
        <translation>Очистка начала носителя...</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1180"/>
        <source>Failed to build the GPT</source>
        <translation>Не удалось построить GPT</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1195"/>
        <source>GPT written: %1</source>
        <translation>GPT записана: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1261"/>
        <source>Formatting the EFI system partition...</source>
        <translation>Форматирование раздела EFI...</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1271"/>
        <source>Formatting the Windows partition...</source>
        <translation>Форматирование раздела Windows...</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1356"/>
        <source>Applying the Windows image (%1)...</source>
        <translation>Применение образа Windows (%1)...</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1364"/>
        <source>Applying the Windows image: %1%</source>
        <translation>Применение образа Windows: %1%</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1396"/>
        <source>Mounting the Windows and EFI partitions...</source>
        <translation>Монтирование разделов Windows и EFI...</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1320"/>
        <source>Reserving the Windows and EFI partitions...</source>
        <translation>Резервирование разделов Windows и EFI...</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1345"/>
        <source>Cannot reserve the partitions: the device is mounted by another program</source>
        <translation>Не удалось зарезервировать разделы: носитель смонтирован другой программой</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1440"/>
        <source>Patching the offline registry for Windows To Go...</source>
        <translation>Правка офлайн-реестра для Windows To Go...</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1443"/>
        <source>Cannot apply the Windows To Go registry settings: %1</source>
        <translation>Не удалось применить настройки реестра Windows To Go: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1485"/>
        <source>The applied image has no SYSTEM hive at %1</source>
        <translation>В применённом образе нет hive SYSTEM по пути %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1506"/>
        <source>SanPolicy=4 written to the offline registry</source>
        <translation>SanPolicy=4 записан в офлайн-реестр</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1519"/>
        <source>PortableOperatingSystem=1 written to the offline registry</source>
        <translation>PortableOperatingSystem=1 записан в офлайн-реестр</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1534"/>
        <source>Preparing the Windows first-run answer file...</source>
        <translation>Подготовка ответного файла первого запуска Windows...</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1582"/>
        <source>Contents of applied NTFS root:</source>
        <translation>Содержимое корня применённого NTFS:</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1591"/>
        <source>Copying the Windows boot files to the ESP...</source>
        <translation>Копирование загрузочных файлов Windows на ESP...</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1626"/>
        <source>Windows\Boot\EFI not found on applied partition; extracting the boot tree from WIM directly...</source>
        <translation>Windows\Boot\EFI не найден на применённом разделе; извлекаем дерево загрузчика прямо из WIM...</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1635"/>
        <source>Full boot tree extraction failed; trying bootmgfw.efi only...</source>
        <translation>Извлечь дерево загрузчика целиком не удалось; пробуем только bootmgfw.efi...</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1616"/>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1650"/>
        <source>Windows\Boot\Fonts was not found; the boot menu will use the default font</source>
        <translation>Windows\Boot\Fonts не найден; меню загрузки будет использовать шрифт по умолчанию</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="112"/>
        <source>ntfsfix was not found; the volume dirty flag was not reset</source>
        <translation>ntfsfix не найден; флаг dirty тома не сброшен</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="118"/>
        <source>Clearing the NTFS dirty flag...</source>
        <translation>Сбрасываем флаг dirty NTFS...</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="125"/>
        <source>Failed to start ntfsfix: %1</source>
        <translation>Не удалось запустить ntfsfix: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="148"/>
        <source>The NTFS partition is not usable after applying the image (ntfsfix exit code %1)</source>
        <translation>Раздел NTFS непригоден после применения образа (код выхода ntfsfix %1)</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1425"/>
        <source>The applied image is incomplete: %1 is missing or empty</source>
        <translation>Применённый образ неполон: %1 отсутствует или пуст</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1431"/>
        <source>Applied image check passed (%1 critical files present)</source>
        <translation>Проверка применённого образа пройдена (ключевых файлов на месте: %1)</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1478"/>
        <source>Contents of the applied NTFS root:</source>
        <translation>Содержимое корня применённого раздела NTFS:</translation>
    </message>
    <message>
        <source>Disabling the Windows Recovery Environment...</source>
        <translation type="vanished">Отключаем среду восстановления Windows...</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1541"/>
        <source>Failed to create Windows\System32\Sysprep on the Windows partition</source>
        <translation>Не удалось создать Windows\System32\Sysprep на разделе Windows</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1551"/>
        <source>Removed a stale Windows\Panther\unattend.xml</source>
        <translation>Удалён устаревший Windows\Panther\unattend.xml</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1558"/>
        <source>Failed to create %1: %2</source>
        <translation>Не удалось создать %1: %2</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1566"/>
        <source>Failed to write %1</source>
        <translation>Не удалось записать %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1570"/>
        <source>Windows RE disabled for Windows To Go (Sysprep\unattend.xml)</source>
        <translation>Среда восстановления Windows отключена для Windows To Go (Sysprep\unattend.xml)</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1574"/>
        <source>OOBE account creation bypassed: the local account «%1» will be created at first start</source>
        <translation>Создание учётной записи в OOBE обойдено: локальная учётная запись «%1» будет создана при первом запуске</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1660"/>
        <source>bootmgfw.efi was not copied to the ESP</source>
        <translation>bootmgfw.efi не скопирован на ESP</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1665"/>
        <source>Failed to create EFI\BOOT on the ESP</source>
        <translation>Не удалось создать EFI\BOOT на ESP</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1671"/>
        <source>Failed to copy bootmgfw.efi to EFI\BOOT\bootx64.efi</source>
        <translation>Не удалось скопировать bootmgfw.efi в EFI\BOOT\bootx64.efi</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1677"/>
        <source>Building the boot configuration database...</source>
        <translation>Сборка базы конфигурации загрузки...</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1682"/>
        <source>Boot loader locale: %1</source>
        <translation>Локаль загрузчика: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1687"/>
        <source>Using bcdboot.exe (like Rufus) to generate BCD...</source>
        <translation>Сборка BCD через bcdboot.exe (как у Rufus)...</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1698"/>
        <source>bcdboot failed, falling back to template-based BCD</source>
        <translation>bcdboot не сработал, откат на BCD из шаблона</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1702"/>
        <source>wine not found, using template-based BCD</source>
        <translation>wine не найден, используем BCD из шаблона</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1727"/>
        <source>Boot configuration references: loader %1, resume %2</source>
        <translation>Ссылки конфигурации загрузки: загрузчик %1, resume %2</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1748"/>
        <source>Failed to copy BCD to the ESP</source>
        <translation>Не удалось скопировать BCD на ESP</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1761"/>
        <source>bcdboot did not create BCD on ESP</source>
        <translation>bcdboot не создал BCD на ESP</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1771"/>
        <source>Verifying the boot files on the ESP...</source>
        <translation>Проверка загрузочных файлов на ESP...</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1777"/>
        <source>Missing or empty file on the ESP: %1</source>
        <translation>Отсутствует или пуст файл на ESP: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1794"/>
        <source>Verifying the partition table...</source>
        <translation>Проверка таблицы разделов...</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1798"/>
        <source>Failed to read the device for verification: %1</source>
        <translation>Не удалось прочитать носитель для проверки: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1808"/>
        <source>GPT verification failed: %1</source>
        <translation>Проверка GPT не удалась: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1813"/>
        <source>GPT verification failed: the layout does not match</source>
        <translation>Проверка GPT не удалась: разметка не совпадает</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1822"/>
        <source>GPT verification failed: partition %1 does not match</source>
        <translation>Проверка GPT не удалась: раздел %1 не совпадает</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1832"/>
        <source>Windows To Go is ready: %1</source>
        <translation>Windows To Go готов: %1</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1232"/>
        <source>The EFI system partition is too small for FAT32 with a %1 KiB cluster (fewer than %2 clusters)</source>
        <translation>Раздел EFI слишком мал для FAT32 с кластером %1 КиБ (меньше %2 кластеров)</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1290"/>
        <source>Cannot %1: the partition is mounted by another program (%2)</source>
        <translation>Не удалось %1: раздел смонтирован другой программой (%2)</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1299"/>
        <source>apply the Windows image</source>
        <translation>применить образ Windows</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1378"/>
        <source>mount the Windows partition</source>
        <translation>смонтировать раздел Windows</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsToGoWriter.cpp" line="1454"/>
        <source>The SYSTEM hive is not visible after mounting; remounting the partitions...</source>
        <translation>Hive SYSTEM не виден после монтирования; перемонтируем разделы...</translation>
    </message>
</context>
<context>
    <name>lufus::WindowsUnattend</name>
    <message>
        <location filename="../../core/windows/WindowsUnattend.cpp" line="13"/>
        <source>Local username cannot be empty when bypassOnlineAccount is enabled</source>
        <translation>Имя локального пользователя не может быть пустым, если включён обход онлайн-учётной записи</translation>
    </message>
    <message>
        <location filename="../../core/windows/WindowsUnattend.cpp" line="21"/>
        <source>Local username contains forbidden character: %1</source>
        <translation>Имя локального пользователя содержит запрещённый символ: %1</translation>
    </message>
</context>
<context>
    <name>lufus::WriteVerifier</name>
    <message>
        <location filename="../../core/WriteVerifier.cpp" line="55"/>
        <source>Cannot open the device for verification: %1</source>
        <translation>Не удалось открыть носитель для проверки: %1</translation>
    </message>
    <message>
        <location filename="../../core/WriteVerifier.cpp" line="81"/>
        <location filename="../../core/WriteVerifier.cpp" line="112"/>
        <source>Verification cancelled</source>
        <translation>Проверка отменена</translation>
    </message>
    <message>
        <location filename="../../core/WriteVerifier.cpp" line="85"/>
        <location filename="../../core/WriteVerifier.cpp" line="116"/>
        <source>Cannot seek to %1 for verification</source>
        <translation>Не удалось перейти к %1 для проверки</translation>
    </message>
    <message>
        <location filename="../../core/WriteVerifier.cpp" line="91"/>
        <source>Verification failed: short read in %1</source>
        <translation>Проверка не пройдена: короткое чтение в %1</translation>
    </message>
    <message>
        <location filename="../../core/WriteVerifier.cpp" line="100"/>
        <source>Verification failed: %1 differs at offset %2</source>
        <translation>Проверка не пройдена: %1 отличается по смещению %2</translation>
    </message>
    <message>
        <location filename="../../core/WriteVerifier.cpp" line="122"/>
        <source>Verification failed: no %1 filesystem found in %2</source>
        <translation>Проверка не пройдена: ФС %1 не найдена в %2</translation>
    </message>
</context>
<context>
    <name>main</name>
    <message>
        <location filename="../../main.cpp" line="317"/>
        <source>Image not found: %1</source>
        <translation>Образ не найден: %1</translation>
    </message>
    <message>
        <location filename="../../main.cpp" line="327"/>
        <location filename="../../main.cpp" line="346"/>
        <source>Device not found: %1</source>
        <translation>Носитель не найден: %1</translation>
    </message>
    <message>
        <location filename="../../main.cpp" line="325"/>
        <source>Invalid device path: %1</source>
        <translation>Некорректный путь носителя: %1</translation>
    </message>
    <message>
        <location filename="../../main.cpp" line="331"/>
        <source>Cannot resolve device path: %1</source>
        <translation>Не удалось разрешить путь устройства: %1</translation>
    </message>
    <message>
        <location filename="../../main.cpp" line="333"/>
        <source>Device path escapes /dev: %1</source>
        <translation>Путь устройства выходит за пределы /dev: %1</translation>
    </message>
    <message>
        <location filename="../../main.cpp" line="348"/>
        <source>Not a block device: %1</source>
        <translation>Не блочное устройство: %1</translation>
    </message>
    <message>
        <location filename="../../main.cpp" line="365"/>
        <source>Device probe failed: %1</source>
        <translation>Не удалось получить список устройств: %1</translation>
    </message>
    <message>
        <location filename="../../main.cpp" line="379"/>
        <source>Device is not in the system disk list: %1</source>
        <translation>Устройство отсутствует в списке системных дисков: %1</translation>
    </message>
    <message>
        <location filename="../../main.cpp" line="385"/>
        <source>Write forbidden: %1</source>
        <translation>Запись запрещена: %1</translation>
    </message>
    <message>
        <location filename="../../main.cpp" line="560"/>
        <source>Windows To Go requires a Windows installation image</source>
        <translation></translation>
    </message>
    <message>
        <location filename="../../main.cpp" line="625"/>
        <source>Windows To Go failed for an unknown reason</source>
        <translation>Windows To Go завершился с неизвестной ошибкой</translation>
    </message>
    <message>
        <location filename="../../main.cpp" line="828"/>
        <source>Найдено битых блоков: %1</source>
        <translation>Найдено битых блоков: %1</translation>
    </message>
</context>
</TS>
