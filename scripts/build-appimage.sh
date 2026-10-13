#!/bin/bash
#--- Сборка AppImage для lufus ---
# Использование: ./scripts/build-appimage.sh [--docker] [--appdir-only] [--no-clean]

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(dirname "${SCRIPT_DIR}")"
BUILD_DIR="${PROJECT_ROOT}/build-appimage"
APPDIR="${BUILD_DIR}/lufus.AppDir"
VERSION="$(grep -A5 'project(lufus' "${PROJECT_ROOT}/CMakeLists.txt" \
    | sed -nE 's/.*VERSION[[:space:]]+([0-9][0-9.]*).*/\1/p' | head -n1)"
APPIMAGE="${BUILD_DIR}/lufus-${VERSION}-x86_64.AppImage"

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

#--- --docker делегирует переносимому скрипту: он собирает бинарь ВНУТРИ
#    Ubuntu 22.04 (glibc 2.35) и упаковывает через linuxdeploy. Компиляция здесь
#    на хосте (nix, glibc 2.42) сделала бы AppImage непереносимым. ---
if [[ "${USE_DOCKER}" == "true" ]]; then
    forward=()
    [[ "${CLEAN}" == "false" ]] && forward+=(--no-clean)
    exec "${SCRIPT_DIR}/build-appimage-portable.sh" "${forward[@]}"
fi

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
    #    не перебить одноимённые библиотеки Qt, которые кладёт упаковщик
    #    (appimagetool при хостовой сборке, linuxdeploy в переносимой). ---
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
#--- mkntfs/ntfs-3g: NTFS-раздел для крупных Windows-образов (install.wim > 4 ГиБ) ---
bundle_tool mkntfs
bundle_tool ntfs-3g

#--- AppRun в КОРНЕ AppDir (cmake ставит лишь usr/bin/AppRun). AppImage грузит
#    именно корневой AppRun. Если его нет, linuxdeploy создаст простой симлинк
#    на бинарь и потеряет наши PATH/LD_LIBRARY_PATH/QT_PLUGIN_PATH/XDG_DATA_DIRS. ---
install -Dm755 "${PROJECT_ROOT}/packaging/appimage/AppRun" "${APPDIR}/AppRun"
log "AppRun установлен в корень AppDir"

#--- AppStream: appimagetool ищет метаданные рядом с desktop-файлом под именем
#    <basename desktop>.appdata.xml (для lufus.desktop → lufus.appdata.xml), а
#    CMake ставит org.lufus.Lufus.metainfo.xml (имя по спеке = <id>). Добавляем
#    в AppDir ссылку под ожидаемым именем; нативную установку не трогаем. ---
shopt -s nullglob
ab_desktops=("${APPDIR}/usr/share/applications/"*.desktop)
ab_metainfo=("${APPDIR}/usr/share/metainfo/"*.metainfo.xml)
shopt -u nullglob
if [[ ${#ab_desktops[@]} -eq 1 && ${#ab_metainfo[@]} -eq 1 ]]; then
  ab_appdata="$(basename "${ab_desktops[0]}" .desktop).appdata.xml"
  ln -sfn "$(basename "${ab_metainfo[0]}")" "${APPDIR}/usr/share/metainfo/${ab_appdata}"
  log "AppStream: ${ab_appdata} → $(basename "${ab_metainfo[0]}")"
else
  log "Предупреждение: AppStream-метаданные не слинкованы (desktop=${#ab_desktops[@]}, metainfo=${#ab_metainfo[@]})"
fi

#--- 2. Excludelist для хостовой сборки (glibc и др.) ---
#--- Используется только путём с системным appimagetool. В docker-режиме и в
#    переносимой сборке (linuxdeploy) не нужен — linuxdeploy ведёт свой
#    excludelist. Файл всё равно пишется: дёшево и полезно для отладки. ---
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

#--- 3. Упаковка AppImage (хостовая ветка) ---
#    Только для систем, где есть appimagetool. Для переносимости используйте
#    --docker (делегирует в build-appimage-portable.sh: сборка + linuxdeploy
#    внутри Ubuntu 22.04, glibc 2.35).
if [[ "${APPDIR_ONLY}" == "true" ]]; then
    log "AppDir готов: ${APPDIR}"
    exit 0
fi

if ! command -v appimagetool > /dev/null 2>&1; then
    err "appimagetool не установлен. Используйте --docker (linuxdeploy + Qt-плагин)."
    exit 1
fi

log "Упаковка AppImage через appimagetool: $(command -v appimagetool)"
appimagetool --exclude-file "${EXCLUDELIST}" "${APPDIR}" "${APPIMAGE}"