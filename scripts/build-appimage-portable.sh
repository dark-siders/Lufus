#!/usr/bin/env bash
#--- Переносимая сборка AppImage ---
#
# Бинарь компилируется в контейнере Ubuntu 22.04 (glibc 2.35), чтобы готовый
# AppImage запускался на обычных дистрибутивах (Ubuntu 22.04+, Debian 12+,
# Mint 21+), а не только на системе со свежей glibc. Упаковка выполняется
# отдельным контейнером appimagecrafters/appimagetool.
#
# Использование:
#   scripts/build-appimage-portable.sh [--no-clean]
#
# Требуется docker (пользователь должен иметь к нему доступ: членство в
# группе docker либо запуск через sudo). Сам проект docker НЕ ставит.
#
# Отличие от scripts/build-appimage.sh: тот собирает на хостовом toolchain
# (для NixOS это glibc 2.42 — непереносимо), а здесь сборка идёт на старой
# базе. Логика сборки/упаковки переиспользуется (build-appimage.sh
# --appdir-only), чтобы не дублировать bundle-утилиты и список исключений.

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(dirname "${SCRIPT_DIR}")"
BUILD_DIR="${PROJECT_ROOT}/build-appimage"
APPDIR="${BUILD_DIR}/lufus.AppDir"
VERSION="$(grep -m1 'project(lufus' "${PROJECT_ROOT}/CMakeLists.txt" \
    | sed -E 's/.*VERSION ([0-9.]+).*/\1/')"
APPIMAGE="${BUILD_DIR}/lufus-${VERSION}-x86_64.AppImage"

BUILDER_IMAGE="lufus-appimage-builder:22.04"
DOCKERFILE="${PROJECT_ROOT}/packaging/docker/Dockerfile.appimage"
PACKAGER_IMAGE="appimagecrafters/appimagetool:latest"

CLEAN=true
for arg in "$@"; do
    case "${arg}" in
        --no-clean) CLEAN=false ;;
        *) echo "Неизвестный аргумент: ${arg}" >&2; exit 1 ;;
    esac
done

log() { printf '\033[1;32m[%s]\033[0m %s\n' "$(date '+%H:%M:%S')" "$*"; }
err() { printf '\033[1;31m[%s]\033[0m %s\n' "$(date '+%H:%M:%S')" "$*" >&2; }

#--- uid/gid, под которыми должен работать контейнер и владеть результатом.
#    Если скрипт запущен через sudo, берём исходного пользователя
#    (SUDO_UID/SUDO_GID), чтобы файлы в репозитории не оказались root-овыми. ---
if [[ -n "${SUDO_UID:-}" && "${SUDO_UID}" != "0" ]]; then
    RUN_UID="${SUDO_UID}"
    RUN_GID="${SUDO_GID:-$(id -g)}"
else
    RUN_UID="$(id -u)"
    RUN_GID="$(id -g)"
fi

if ! command -v docker > /dev/null 2>&1; then
    err "docker не найден. Установите docker и обеспечьте доступ (группа docker)."
    exit 1
fi

if ! docker info > /dev/null 2>&1; then
    err "Нет доступа к docker. Добавьте пользователя в группу docker или запустите через sudo."
    exit 1
fi

if [[ "${CLEAN}" == "true" && -d "${BUILD_DIR}" ]]; then
    log "Очистка ${BUILD_DIR}"
    rm -rf "${BUILD_DIR}"
fi
mkdir -p "${BUILD_DIR}"
#--- Под sudo каталог создан root-ом — отдаём его RUN_UID, иначе контейнер
#    (под непривилегированным uid) не сможет в него писать. ---
if [[ "${RUN_UID}" != "0" && "$(id -u)" -eq 0 ]]; then
    chown -R "${RUN_UID}:${RUN_GID}" "${BUILD_DIR}"
fi

#--- 1. Сборочный образ (Ubuntu 22.04) ---
log "Сборка образа сборщика: ${BUILDER_IMAGE}"
docker build -t "${BUILDER_IMAGE}" -f "${DOCKERFILE}" "${PROJECT_ROOT}"

#--- 2. Сборка AppDir в старом окружении ---
#    Запускаем от текущего пользователя (файлы в репозитории остаются
#    «нашими»), HOME переводим в /tmp — в контейнере у этого uid нет
#    домашнего каталога.
log "Сборка AppDir в Ubuntu 22.04 (glibc 2.35)…"
docker run --rm \
    --user "${RUN_UID}:${RUN_GID}" \
    -e HOME=/tmp \
    -v "${PROJECT_ROOT}:/src" \
    -w /src \
    "${BUILDER_IMAGE}" \
    bash scripts/build-appimage.sh --appdir-only --no-clean

#--- 3. Упаковка AppImage (excludelist готовит build-appimage.sh) ---
log "Упаковка AppImage (appimagecrafters/appimagetool)…"
docker run --rm \
    --user "${RUN_UID}:${RUN_GID}" \
    -e HOME=/tmp \
    -v "${APPDIR}:/AppDir" \
    -v "${BUILD_DIR}:/out" \
    -w /AppDir \
    "${PACKAGER_IMAGE}" \
    deploy --appdir /AppDir --out /out/lufus.AppImage --exclude-file /out/excludelist.txt

if [[ -f "${BUILD_DIR}/lufus.AppImage" ]]; then
    mv "${BUILD_DIR}/lufus.AppImage" "${APPIMAGE}"
fi

if [[ ! -f "${APPIMAGE}" ]]; then
    err "AppImage не создан"
    exit 1
fi

log "Готово: ${APPIMAGE}"
ls -lh "${APPIMAGE}"
