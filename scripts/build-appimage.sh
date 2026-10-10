#!/bin/bash
#--- Сборка AppImage для lufus ---
# Использование: ./scripts/build-appimage.sh [--docker] [--appdir-only] [--no-clean]

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(dirname "${SCRIPT_DIR}")"
BUILD_DIR="${PROJECT_ROOT}/build-appimage"
APPDIR="${BUILD_DIR}/lufus.AppDir"
APPIMAGE="${BUILD_DIR}/lufus-$(grep -m1 'project(lufus' "${PROJECT_ROOT}/CMakeLists.txt" | sed -E 's/.*VERSION ([0-9.]+).*/\1/')-x86_64.AppImage"

USE_DOCKER=false
APPDIR_ONLY=false
CLEAN=true

for arg in "$@"; do
    case "${arg}" in
        --docker) USE_DOCKER=true ;;
        --appdir-only) APPDIR_ONLY=true ;;
        --no-clean) CLEAN=false ;;
        *) echo "Неизвестный аргумент: ${arg}" >&2; exit 1 ;;
    esac
done

log() { printf '\033[1;32m[%s]\033[0m %s\n' "$(date '+%H:%M:%S')" "$*"; }
warn() { printf '\033[1;33m[%s]\033[0m %s\n' "$(date '+%H:%M:%S')" "$*"; }
err() { printf '\033[1;31m[%s]\033[0m %s\n' "$(date '+%H:%M:%S')" "$*" >&2; }

if [[ "${CLEAN}" == "true" && -d "${BUILD_DIR}" ]]; then
    log "Очистка ${BUILD_DIR}"
    rm -rf "${BUILD_DIR}"
fi

mkdir -p "${APPDIR}"

#--- 1. Сборка и установка в AppDir ---
log "Сборка проекта (cmake + ninja)…"
mkdir -p "${BUILD_DIR}/build"
cd "${BUILD_DIR}/build"

cmake "${PROJECT_ROOT}" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DLUFUS_WITH_LIBARCHIVE=ON \
    -DLUFUS_BUILD_TESTS=OFF

ninja

log "Установка в AppDir (DESTDIR=${APPDIR})…"
DESTDIR="${APPDIR}" ninja install

#--- Внешние утилиты для Windows-модификаций. nix-сборка кладёт их в PATH
#    обёрткой (default.nix, makeWrapper), а AppImage собирается из обычной
#    системы — там их нет, и без них WimTool::missingReason() отключит всю
#    панель Windows-опций. Поэтому тащим их в AppDir вручную. ---
bundle_tool() {
    local tool="$1"
    local src lib name target

    if ! command -v "${tool}" > /dev/null 2>&1; then
        warn "${tool} не найден в системе — Windows-модификации в AppImage будут отключены"
        return 0
    fi

    src="$(command -v "${tool}")"
    install -Dm755 "${src}" "${APPDIR}/usr/bin/${tool}"
    log "Добавлен ${tool}: ${src}"

    #--- Библиотеки тащим только те, что не системные: glibc-семейство лежит
    #    в excludelist, и его выбрасывать нельзя. Имя с префиксом — чтобы
    #    не перебить одноимённые библиотеки Qt, которые кладёт appimagetool. ---
    while read -r lib; do
        [[ -n "${lib}" ]] || continue
        lib="$(readlink -f "${lib}")"
        [[ "${lib}" == /* ]] || continue
        name="$(basename "${lib}")"
        case "${name}" in
            libc.so.*|libm.so.*|libdl.so.*|librt.so.*|libpthread.so.*|\
            libgcc_s.so.*|libstdc++.so.*|ld-linux-*|ld-musl-*) continue ;;
        esac
        target="${APPDIR}/usr/lib/${tool}-${name}"
        [[ -e "${target}" ]] && continue
        install -Dm755 "${lib}" "${target}"
        log "  библиотека ${tool}: ${name}"
    done < <(ldd "${src}" 2> /dev/null | grep -oE '/[^ ]+\.so[^ ]*' | sort -u)
}

log "Добавление внешних утилит в AppDir…"
bundle_tool wimlib-imagex
bundle_tool reged

#--- 2. Excludelist для исключения системных библиотек (glibc и др.) ---
#--- Всё, чего здесь нет, попадает в AppImage: в частности, библиотеки
#    wimlib-imagex и reged, без которых отключаются Windows-модификации.
#    Файл пишется до ветки --appdir-only, чтобы упаковщик (в т.ч. переносимая
#    сборка scripts/build-appimage-portable.sh) мог использовать его отдельно. ---
EXCLUDELIST="${BUILD_DIR}/excludelist.txt"
cat > "${EXCLUDELIST}" << 'EOF'
libc.musl-*
libc.so.*
libgcc_s.so.*
libstdc++.so.*
libpthread.so.*
librt.so.*
libdl.so.*
libm.so.*
ld-linux-*
ld-musl-*
EOF

#--- 3. Сборка AppImage ---
if [[ "${APPDIR_ONLY}" == "true" ]]; then
    log "AppDir готов: ${APPDIR}"
    exit 0
fi

log "Сборка AppImage через appimagetool (deploy)…"

# Проверка наличия appimagetool
if ! command -v appimagetool &> /dev/null; then
    if [[ "${USE_DOCKER}" == "true" ]]; then
        log "appimagetool не найден — использую docker-образ appimagecrafters/appimagetool"
        docker run --rm \
            -v "${APPDIR}:/AppDir" \
            -v "${BUILD_DIR}:/out" \
            -w /AppDir \
            appimagecrafters/appimagetool:latest \
            deploy --appdir /AppDir --out /out/lufus.AppImage --exclude-file /out/excludelist.txt
        mv "${BUILD_DIR}/lufus.AppImage" "${APPIMAGE}"
    else
        err "appimagetool не установлен. Установите его или используйте --docker"
        exit 1
    fi
else
    log "Найден appimagetool: $(command -v appimagetool)"
    APPIMAGETOOL_OPTS="deploy --verbose --exclude-file ${EXCLUDELIST}"
    if [[ "${USE_DOCKER}" == "true" ]]; then
        # docker-вариант: appimagetool внутри контейнера
        docker run --rm \
            -v "${APPDIR}:/AppDir" \
            -v "${BUILD_DIR}:/out" \
            appimagecrafters/appimagetool:latest \
            deploy --appdir /AppDir --out /out/lufus.AppImage --exclude-file /out/excludelist.txt
        mv "${BUILD_DIR}/lufus.AppImage" "${APPIMAGE}"
    else
        appimagetool ${APPIMAGETOOL_OPTS} "${APPDIR}" "${APPIMAGE}"
    fi
fi

#--- 4. Проверка ---
if [[ -f "${APPIMAGE}" ]]; then
    log "AppImage собран: ${APPIMAGE}"
    ls -lh "${APPIMAGE}"
    "${APPIMAGE}" --appimage-version 2>/dev/null || true
    "${APPIMAGE}" --list 2>/dev/null | head -20 || true
else
    err "AppImage не создан"
    exit 1
fi