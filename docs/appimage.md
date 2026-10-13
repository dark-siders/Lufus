# AppImage: сборка и переносимость

AppImage — основной переносимый канал распространения lufus (см. `README`).
Здесь собраны все нюансы, которые определяют, **на каких дистрибутивах
собранный AppImage реально запустится**, и почему это не всегда «просто
запусти и работает».

---

## 1. Что AppImage кладёт внутрь, а что нет

AppImage — это один исполняемый файл: сжатый образ (`squashfs`) плюс маленький
рантайм-префикс. При запуске содержимое распаковывается в `tmpfs` и стартует
`AppRun`.

Внутрь упаковываются библиотеки, которые **не являются системными**:

- Qt 6 и его плагины (wayland/xcb, imageformats и т.д.);
- дополнительные разделяемые библиотеки приложения;
- внешние утилиты для Windows-модификаций: `wimlib-imagex` и `reged` с их
  не-системными библиотеками (`scripts/build-appimage.sh`, `bundle_tool`).

Наружу (в систему пользователя) **намеренно не пакуются** системные библиотеки:

- семейство glibc: `libc.so.6`, `libm.so.*`, `libpthread.so.*`, `libdl.so.*`,
  `librt.so.*`, `ld-linux-*`;
- `libgcc_s.so.*` и `libstdc++.so.*`.

Упаковщик (`linuxdeploy`) сам ведёт такой список исключений; дополнительно
собственный excludelist пишет `scripts/build-appimage.sh` — он используется
только хостовой веткой с системным `appimagetool`. Системные библиотеки нельзя
класть внутрь — их берут из системы пользователя.

> Вывод: минимальную требуемую glibc AppImage **не задаёт сам** — он использует
> glibc той машины, на которой запускается. А требование к её версии — это
> glibc, **против которой AppImage был собран**.

---

## 2. Почему glibc нельзя «положить внутрь»

glibc совместима только «вперёд»:

- программа, слинкованная против glibc версии **X**, запускается на glibc
  **>= X**;
- на glibc **< X** она падает, потому что в её символах жёстко записана версия
  ABI.

Типичные ошибки:

```
lufus: /lib/x86_64-linux-gnu/libc.so.6: version `GLIBC_2.38' not found
lufus: /usr/lib/.../libstdc++.so.6: version `GLIBCXX_3.4.32' not found
```

Подменить glibc своей копией в AppImage теоретически можно (техника
«glibc-wrapper»/собственный загрузчик), но это хрупко и легко ломает систему:
glibc тесно связана с загрузчиком (`ld-linux`) и ядром. Поэтому выбран другой,
честный путь: **собирать бинарь на как можно более старой базе**.

---

## 3. Ориентир: glibc в популярных дистрибутивах

Значения примерные, для оценки совместимости:

| Дистрибутив | glibc (ориентир) |
|---|---|
| Ubuntu 20.04 LTS | 2.31 |
| Ubuntu 22.04 LTS | 2.35 |
| Debian 12 (bookworm) | 2.36 |
| Ubuntu 24.04 LTS | 2.39 |
| Fedora 40 | 2.39 |
| Fedora 41+ | 2.40 |
| Debian 13 (trixie) | 2.41 |
| NixOS 26.05 (nixpkgs) | ~2.42 |

Правило простое: **чем старее база, на которой собрали, тем шире охват.**

- Собрали в Ubuntu **22.04** (2.35) → работает на 22.04, Debian 12, 24.04 и
  новее — то есть почти на всём актуальном.
- Собрали через **Nix** (2.42) → работает только на самых свежих системах; на
  Ubuntu 24.04 (2.39) уже не стартует.

---

## 4. Отдельная засада: FUSE

AppImage при обычном запуске монтирует себя через **libfuse2**. Начиная с
Ubuntu 22.04 и в свежих Fedora `libfuse2` по умолчанию не установлена.

Варианты:

- поставить `libfuse2` (`sudo apt install libfuse2`, `sudo dnf install fuse`);
- либо запускать без монтирования: `./lufus-*.AppImage --appimage-extract-and-run`.

Это не про glibc, но это самая частая причина «почему у меня AppImage не
запускается», даже когда версии библиотек в порядке.

---

## 5. Что делает `scripts/build-appimage.sh`

Этапы:

1. `cmake` + сборка проекта **на текущем тулчейне**;
2. `cmake --install` в `build-appimage/lufus.AppDir`;
3. `bundle_tool wimlib-imagex` и `bundle_tool reged` — утилиты и их не-системные
   библиотеки в AppDir;
4. упаковка: хостовый `appimagetool` (если установлен) либо `--docker`.

Флаг `--docker` **делегирует** переносимому скрипту
(`scripts/build-appimage-portable.sh`): он собирает бинарь **внутри**
Ubuntu 22.04 (glibc 2.35) и упаковывает через `linuxdeploy`. Поэтому `--docker`
даёт реально переносимый AppImage, а не только «упаковку контейнером».

> Важно: `linuxdeploy` — не `linuxdeployqt`. Второй (от probonopd) архивирован и
> ориентирован на Qt5; используется именно `linuxdeploy` + плагин
> `linuxdeploy-plugin-qt`.

Отдельно: в проекте нет системных `cmake`/Qt 6 — штатная сборка идёт из
`nix develop`. «Обычный» запуск скрипта на такой машине подтянет свежую
(nix-овскую) glibc, поэтому для переносимости нужен `--docker`.

---

## 6. Второй путь: `nix build`

`nix build .#lufus` собирает пакет в изолированном окружении nixpkgs. Это удобно
для NixOS и свежих дистрибутивов, но:

- glibc берётся из nixpkgs (сейчас ~2.42);
- получившийся бинарь/AppImage не рассчитан на дистрибутивы старее уровня
  Ubuntu 22.04 / 24.04.

Поэтому AppImage из Nix — это канал «для своих и свежих систем», а не
универсальный.

---

## 7. Переносимая сборка (реализовано)

Целевой ориентир — Ubuntu 22.04 (glibc 2.35): покрывает Ubuntu 22.04+,
Debian 12+, Mint 21+, Fedora 36+ и т.п.

Добавлены отдельный **сборочный** контейнер и скрипт-оркестратор:

- `packaging/docker/Dockerfile.appimage` — образ `ubuntu:22.04` с
  `build-essential`, `cmake`, `ninja-build`, `pkg-config`, `qt6-base-dev`
  (Qt 6.2.4), `qt6-l10n-tools`, `libarchive-dev`, `wimtools`, `chntpw`, а также
  `linuxdeploy` и `linuxdeploy-plugin-qt` (обёртки через
  `--appimage-extract-and-run` — в контейнере нет FUSE);
- `scripts/build-appimage-portable.sh` — оркестратор:
  1. собирает образ сборщика;
  2. запускает `scripts/build-appimage.sh --appdir-only` **внутри** него
     (бинарь линкуется против glibc 2.35);
  3. упаковывает тем же образом через `linuxdeploy --plugin qt --output appimage`;
  4. результат — `build-appimage/lufus-<версия>-x86_64.AppImage`.

Требуется доступ к docker (членство в группе docker либо `sudo`); сам проект
docker не ставит. При запуске через `sudo` скрипт берёт `uid/gid` исходного
пользователя (`SUDO_UID`/`SUDO_GID`), поэтому файлы в репозитории не становятся
root-овыми. Логика сборки, `bundle_tool` и excludelist не дублируются —
переиспользуется `build-appimage.sh` (флаг `--appdir-only`).

Упаковщик — `linuxdeploy` + плагин `linuxdeploy-plugin-qt` (Qt6): он собирает
зависимости прямо из окружения Ubuntu 22.04 и создаёт AppImage. Устаревший
`linuxdeployqt` (probonopd) и образ `appimagecrafters/appimagetool` не
используются.

---

## 8. Практический чеклист

- [x] Собрать бинарь на старой базе (Ubuntu 22.04), а не в Nix/host.
- [x] Убедиться, что `bundle_tool` положил утилиты `wimlib`/`reged` и их
      не-системные библиотеки (видно в логе сборки).
- [x] Проверить запуск на Ubuntu 22.04 (главная цель): `--help` отрабатывает.
      Ubuntu 20.04 ещё не проверялась.
- [x] Проверить запуск без `libfuse2` (`--appimage-extract-and-run`).
- [ ] Проверить, что Windows-панель доступна (утилиты забандлены) — нужен
      интерактивный запуск с реальным Windows-образом.

---

## 9. Текущее состояние

- Переносимая сборка реализована и **проверена**: `packaging/docker/Dockerfile.appimage`
  + `scripts/build-appimage-portable.sh` (Ubuntu 22.04, glibc 2.35). Результат —
  `build-appimage/lufus-1.0.1-x86_64.AppImage` (~27 МБ), запускается в окружении
  Ubuntu 22.04 (`--appimage-extract-and-run --help` выводит справку).
- Версия для имени файла извлекается из блока `project(...)` в `CMakeLists.txt`
  (устойчиво к переносу `VERSION` на отдельную строку); linuxdeploy получает её
  через `LINUXDEPLOY_OUTPUT_VERSION` (переменную `VERSION` appimagetool больше не
  использует).
- `build-appimage.sh --docker` переведён на этот путь (делегирует переносимому
  скрипту, §5).
- AppStream-имя согласовано: в AppDir рядом с `.desktop` кладётся ссылка
  `usr/share/metainfo/lufus.appdata.xml` → `org.lufus.Lufus.metainfo.xml`
  (appimagetool выводит имя из basename `.desktop`), нативная установка продолжает
  использовать `<id>.metainfo.xml`. Категории `.desktop` приведены к одной main
  (`Categories=System;Filesystem;`), подсказки appimagetool больше не выводятся.
