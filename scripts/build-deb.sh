#!/usr/bin/env bash
#--- Сборка deb-пакета lufus ---
#
# Пакет собирается в контейнере Ubuntu 22.04 (glibc 2.35), чтобы .deb был
# совместим с Ubuntu 22.04+ и Debian 12+. На NixOS glibc 2.42 — собранный
# здесь пакет туда не установится (для NixOS есть nix build/nix run).
#
# Сборка идёт стандартно: dpkg-buildpackage + debhelper, опираясь на
# install()-правила CMake (см. debian/rules). Результат — в build-deb/.
#
# Примеры:
#   scripts/build-deb.sh              # собрать образ и пакет
#   scripts/build-deb.sh --no-clean   # не чистить build-deb перед сборкой

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(dirname "${SCRIPT_DIR}")"
BUILD_DIR="${PROJECT_ROOT}/build-deb"

VERSION="$(grep -A5 'project(lufus' "${PROJECT_ROOT}/CMakeLists.txt" \
    | sed -nE 's/.*VERSION[[:space:]]+([0-9][0-9.]*).*/\1/p' | head -n1)"

BUILDER_IMAGE="lufus-deb-builder:22.04"
DOCKERFILE="${PROJECT_ROOT}/packaging/docker/Dockerfile.deb"

CLEAN=true
for arg in "$@"; do
    case "${arg}" in
        --no-clean) CLEAN=false ;;
        *) echo "Неизвестный аргумент: ${arg}" >&2; exit 1 ;;
    esac
done

log() { printf '\033[1;32m[%s]\033[0m %s\n' "$(date '+%H:%M:%S')" "$*"; }
err() { printf '\033[1;31m[%s]\033[0m %s\n' "$(date '+%H:%M:%S')" "$*" >&2; }

#--- uid/gid, под которыми работает контейнер и владеет результатом. Если
#    скрипт запущен через sudo, берём исходного пользователя, чтобы файлы в
#    репозитории не оказались root-овыми. ---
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
if [[ "${RUN_UID}" != "0" && "$(id -u)" -eq 0 ]]; then
    chown -R "${RUN_UID}:${RUN_GID}" "${BUILD_DIR}"
fi

#--- 1. Сборочный образ (Ubuntu 22.04 + debhelper/dpkg-dev) ---
log "Сборка образа сборщика: ${BUILDER_IMAGE}"
docker build -t "${BUILDER_IMAGE}" -f "${DOCKERFILE}" "${PROJECT_ROOT}"

#--- 2. dpkg-buildpackage внутри контейнера ---
#    Исходники монтируем в /src/lufus, а build-deb — в /src: dpkg-buildpackage
#    кладёт готовые файлы в каталог НАД исходниками, т.е. в /src. Так .deb,
#    .buildinfo и .changes возвращаются на хост в build-deb/.
#    -us -uc  — не подписывать;
#    -b       — только бинарный пакет (без source);
#    -tc      — прибрать промежуточные файлы после сборки.
log "Сборка пакета (dpkg-buildpackage) в Ubuntu 22.04…"
#    DEB_BUILD_OPTIONS пробрасываем как есть: например
#    «DEB_BUILD_OPTIONS=nocheck scripts/build-deb.sh» пропустит ctest.
docker run --rm \
    --security-opt label=disable \
    --user "${RUN_UID}:${RUN_GID}" \
    -e HOME=/tmp \
    -e DEB_BUILD_OPTIONS="${DEB_BUILD_OPTIONS:-}" \
    -v "${PROJECT_ROOT}:/src/lufus" \
    -v "${BUILD_DIR}:/src" \
    -w /src/lufus \
    "${BUILDER_IMAGE}" \
    dpkg-buildpackage -us -uc -b -tc

#--- 3. Проверка результата ---
shopt -s nullglob
debs=("${BUILD_DIR}"/*.deb)
shopt -u nullglob
if [[ ${#debs[@]} -eq 0 ]]; then
    err "Пакет .deb не создан"
    exit 1
fi

log "Готово:"
ls -lh "${debs[@]}"
for f in "${BUILD_DIR}"/*.changes "${BUILD_DIR}"/*.buildinfo; do
    [[ -e "$f" ]] && echo "  $(basename "$f")"
done
