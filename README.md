<p align="center">
  <img src="assets/Lufus.jpg"  alt="lufus logo">
</p>

<h1 align="center">lufus — Нативная утилита записи ISO/IMG на USB для Linux</h1>

<p align="center">
  <img src="https://img.shields.io/badge/Version-1.3.0-blue?style=flat-square" alt="Version">
  <img src="https://img.shields.io/badge/License-GPL--3.0--or--later-green?style=flat-square" alt="License">
  <img src="https://img.shields.io/badge/OS-Linux-orange?style=flat-square&logo=linux&logoColor=white" alt="OS">
  <img src="https://img.shields.io/badge/Language-C%2B%2B_17/Qt_6-blue?style=flat-square&logo=c%2B%2B&logoColor=white" alt="Language">
  <img src="https://img.shields.io/gitlab/last-commit/dark_siders/lufus?style=flat-square&color=fabd2f&logo=git&logoColor=white" alt="Last Commit">
  <a href="https://gitlab.com/dark_siders/lufus/-/pipelines"><img src="https://img.shields.io/gitlab/pipeline/dark_siders/lufus?style=flat-square" alt="Pipeline"></a>
  <a href="README_en.md"><img src="https://img.shields.io/badge/🇬🇧_English-blue?style=flat-square" alt="English"></a>
</p>

---

**lufus** — нативный кроссплатформенный аналог Rufus для Linux. Записывает ISO и IMG-образы на USB-накопители с выбором схемы разделов (MBR/GPT), целевой системы (BIOS/UEFI), файловой системы (FAT32/NTFS/exFAT/ext4), режимом побайтовой записи (DD) и проверкой носителя на битые блоки.

> **Важно:** lufus — независимый проект. Не связан с Rufus/Akeo и не использует их товарные знаки. Иконка, название и брендинг — собственные.

---

## Возможности

| Категория | Детали |
|-----------|--------|
| **Режимы записи** | ISO (разметка + распаковка), DD-RAW (побайтовая копия), Non bootable (только разметка и форматирование), Windows To Go (портативная Windows 10/11), Secure erase (перезапись нулями или случайными данными) |
| **Схемы разделов** | MBR (4 primary), GPT (с резервной копией) |
| **Целевые системы** | BIOS (legacy), UEFI (с ESP), гибридные образы |
| **Поддержка Windows** | Windows 10 / 11 (протестировано: 24H2, 25H2, 26H2) |
| **Загрузка образов** | Встроенный загрузчик: официальные ISO Windows (10/11) и UEFI Shell (с GitHub) |
| **Файловые системы** | FAT32, NTFS, exFAT, ext4 (с валидацией размера кластера) |
| **Persistence** | файл `writable` (ext4/ext2) для Ubuntu/Mint Live, 1–4032 МиБ |
| **Windows >4 ГБ** | Авто: NTFS + UEFI:NTFS; при FAT32 — WIM split на лету (`install.swm`) |
| **Linux Live** | UEFI: single-volume FAT32; BIOS: Syslinux/GRUB |
| **Защита** | Блокировка системных дисков, LVM/RAID/LUKS, активный swap; подтверждение для внутренних дисков |
| **Проверка носителя** | Чтение/запись блоков, разрушающий режим, карта битых секторов |
| **Интерфейс** | Qt 6 Widgets, компоновка как в Rufus, тёмная/светлая/системная тема |
| **Привилегии** | `pkexec` + polkit, привилегированный воркер через JSON stdin/stdout |

> [!WARNING] Режим DD — опасный!
> Побайтовая копия перезаписывает ВСЁ на носителе без проверки структуры. Используйте только для готовых образов дисков (`.img`, `.dd`, `.raw`, `.vhd`, `.vmdk`) или клонирования.

---

## Статус возможностей

Легенда: ✅ — реализовано и проверено на реальном железе; 🟡 — реализовано, но на железе ещё не проверялось; ❌ — не будет реализовано; — — не реализовано.

| Возможность | Статус | Примечание |
|-------------|:------:|------------|
| Запись ISO (разметка + распаковка) | ✅ | |
| DD-RAW с обратной верификацией | ✅ | |
| Non bootable (только разметка и формат) | ✅ | |
| Быстрое и полное форматирование | ✅ | Полное — затирание области раздела нулями перед mkfs (ISO и Non bootable) |
| Advanced format (512e/4Kn) | ✅ | Автодетект логического сектора, выравнивание кластера по сектору; для 4Kn — предупреждение (отображение проверено через null_blk) |
| Безопасное стирание (нули/случайные данные) | ✅ | Подтверждение обязательно; данных на носителе не остаётся |
| MBR и GPT | ✅ | |
| Целевые системы BIOS и UEFI | ✅ | |
| FAT32 / NTFS / exFAT | ✅ | |
| ext4 | ✅ | Fedora Everything, GPT + UEFI, кластер 4 КБ |
| Кластер FAT32 64 КБ (Nintendo Switch) | ✅ | |
| Метка и иконка тома (`autorun.inf` + `.ico`) | ✅ | ISO и Non bootable: Проводник Windows показывает метку и иконку |
| Контрольные суммы образа (MD5/SHA-1/SHA-256) | ✅ | |
| Верификация после ISO-записи | ✅ | |
| Windows 10/11: unattend, обход проверок, локальная учётка | ✅ | |
| Windows >4 ГиБ: NTFS + UEFI:NTFS | ✅ | |
| Windows >4 ГиБ: FAT32 + split WIM | ✅ | |
| Linux Live: UEFI single-volume | ✅ | |
| Linux Live: BIOS (Syslinux) | ✅ | |
| Linux Live: BIOS (GRUB) | ✅ | GRUB-only Live (openSUSE проверен на железе) |
| Persistence (`writable`, casper) | ✅ | Ubuntu/Mint Live: сеанс сохраняется между загрузками |
| Persistence (live-boot, Debian Live) | ✅ | Отдельный ext4-раздел `persistence` + `persistence.conf`; BIOS и UEFI |
| Проверка битых блоков | ✅ | Проверено на исправном носителе; на заведомо «убитой» флешке не проверялась |
| Защита системных дисков | ✅ | |
| Встроенная загрузка Windows ISO | ✅ | |
| Встроенная загрузка UEFI Shell | ✅ | |
| Темы (тёмная/светлая/системная) | ✅ | |
| Локализация ru/en | ✅ | |
| Полный CLI-режим записи (без GUI) | 🟡 | ISO/DD/Non bootable/Erase/WTG, Windows-опции, `--list-editions`, `--dry-run`, JSON; на железе не проверялось |
| Упаковка `.deb` | ✅ | |
| Упаковка `.rpm` (Fedora) | 🟡 | `scripts/build-rpm.sh` + rpmbuild в контейнере Fedora; сборка не проверялась (нужен docker) |
| Пакет NixOS | ✅ | |
| CI (GitLab): flake check, сборка, тесты | ✅ | |
| Сохранение журнала из окна («Save log») | ✅ | |
| Очистка при отмене записи | ✅ | Размонтирование + обнуление первых/последних 1 МиБ носителя |
| FreeDOS / MS-DOS | ❌ | Не планируется (сознательный отказ: вендоринг бинарных файлов, нет пакета в nixpkgs) |
| Windows To Go | ✅ | Портативная Windows 10 и 11 (GPT + UEFI): WIM на NTFS-раздел, собственный BCD через `hivexsh`; проверено на железе |
| Автообновление | ✅ | Проверка релизов на GitLab: при запуске (отключаемо) и кнопкой «Обновления»; баннер со ссылкой на релиз |

---

## Установка

### NixOS / nix (рекомендуется)

```bash
# Сборка и запуск
nix run github:dark_siders/lufus

# Или локально
git clone https://gitlab.com/dark_siders/lufus.git
cd lufus
nix build .#lufus
./result/bin/lufus
```

### Сборка из исходников (CMake)

```bash
git clone https://gitlab.com/dark_siders/lufus.git
cd lufus
cmake -S . -B build -G Ninja
cmake --build build
./build/lufus
```

**Зависимости:** Qt 6 (Core, Gui, Widgets, Concurrent, Network), libarchive, util-linux, dosfstools, ntfs3g, exfatprogs, e2fsprogs, polkit; для Windows — wimlib, chntpw; для Linux Live — syslinux, grub2; для UDF — p7zip (7z).

---

## Использование

1. **Выберите образ** — кнопка `SELECT` (`.iso`, `.img`, `.dd`, `.raw`, `.vhd`, `.vmdk`) или встроенный загрузчик (кнопка `Загрузить` рядом с `SELECT`)
2. **Выберите USB-накопитель** — в списке устройств (системные диски защищены)
3. **Настройте параметры** (для ISO-режима):
   - Схема разделов: MBR / GPT
   - Целевая система: BIOS / UEFI
   - Файловая система: FAT32 / NTFS / exFAT / ext4
   - Размер кластера / метка тома
4. **Нажмите READY → CANCEL** для отмены
5. **Введите пароль** (pkexec) — запись начнётся с прогрессом и логом

### Режимы

| Режим | Описание |
|-------|----------|
| **ISO** | Разбирает ISO9660/El Torito, создаёт разделы, форматирует ФС, извлекает содержимое (ESP для UEFI) |
| **DD-RAW** | Побайтовая копия образа на носитель (read-back верификация) |

---

## Скриншоты

| Пример записи Windows 11 | Настройки Windows 11 | Пример записи DD | Linux Mint |
|:---:|:---:|:---:|:---:|
| ![General](assets/screens/General.png) | ![Win11](assets/screens/Win11.png) | ![Win11_function](assets/screens/Win11_function.png) | ![Mint](assets/screens/Mint.png) |
| *Главное окно: запись Windows 11* | *Опции обхода проверок* | *Побайтовый режим DD* | *Запись Linux Mint* |

---

## Сборка пакетов

### .deb

```bash
# Сборка пакета (Ubuntu 22.04 в контейнере, dpkg-buildpackage + debhelper)
./scripts/build-deb.sh

# Не очищать build-deb перед сборкой
./scripts/build-deb.sh --no-clean
```

Пакет собирается в контейнере Ubuntu 22.04 (glibc 2.35), поэтому `.deb` совместим
с Ubuntu 22.04+ и Debian 12+. Результат — `build-deb/lufus_<version>-1_amd64.deb`.
Внешние утилиты (wimlib, 7z, reged, mkfs.\*, syslinux, GRUB) объявлены в
`Depends` пакета и подтягиваются автоматически. Для сборки нужен доступ к docker.

Установка: `sudo apt install ./build-deb/lufus_<version>-1_amd64.deb`.

### .rpm (Fedora)

```bash
# Сборка пакета (Fedora в контейнере, rpmbuild)
./scripts/build-rpm.sh

# Не очищать build-rpm и пропустить тесты
./scripts/build-rpm.sh --no-clean --nocheck
```

Пакет собирается в контейнере Fedora, поэтому `.rpm` совместим с текущей
веткой Fedora. Версия берётся из `CMakeLists.txt`, исходники упаковываются из
файлов git. Результат — `build-rpm/rpmbuild/RPMS/<arch>/lufus-<version>-1.fc<NN>.<arch>.rpm`,
внешние утилиты объявлены в `Requires`. Для сборки нужен доступ к docker.

Установка: `sudo dnf install ./build-rpm/rpmbuild/RPMS/*/lufus-*.rpm`.

---

## Разработка

```bash
# Окружение разработки (все инструменты)
nix develop

# Сборка
cmake -S . -B build -G Ninja
cmake --build build

# Тесты
ctest --test-dir build --output-on-failure

# Пакет Nix
nix build .#lufus
```

### Структура репозитория

```
src/
  core/          # Системная логика: устройства, разметка, ФС, извлечение ISO, DD, проверка блоков, Windows-модификации, Linux Live
  ui/            # Qt Widgets: главное окно, селектор устройств, панель прогресса, persistence, лог
  resources/     # Иконки, стили (QSS), переводы (ru/en), uefi-ntfs образ
tests/           # Qt Test: CRC32, GPT/MBR, ISO9660, ФС, фильтры, DD, блоки, Windows, Syslinux, persistence
packaging/       # .desktop, metainfo, polkit policy, иконка, Dockerfile сборки deb
scripts/         # build-deb.sh
docs/            # Документация (ru/en)
```

---

## Лицензия

**GPL-3.0-or-later** — см. [LICENSE](LICENSE).

---

## Ссылки

- **Репозиторий:** https://gitlab.com/dark_siders/lufus
- **Баг-трекер:** https://gitlab.com/dark_siders/lufus/-/issues

---

<p align="center">
  <a href="README_en.md">🇬🇧 English version</a>
</p>
