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
        warn "${tool} не найден в системе — соответствующая функция AppImage будет недоступна"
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
#--- Windows-модификации ---
bundle_tool wimlib-imagex
bundle_tool reged
#--- Распаковка образов: 7z читает UDF, bsdtar — fallback при отказе libarchive ---
bundle_tool 7z
bundle_tool bsdtar
#--- Форматирование целевых разделов ---
bundle_tool mkfs.vfat
bundle_tool mkfs.ntfs
bundle_tool mkntfs
bundle_tool mkfs.ext4
bundle_tool mkfs.ext2
bundle_tool mkfs.exfat
#--- NTFS-раздел крупных Windows-образов и монтирование ---
bundle_tool ntfs-3g
#--- BIOS-загрузчик Linux Live (Syslinux) ---
bundle_tool syslinux
#--- mtools: syslinux (mtools-вариант из Ubuntu) сам вызывает mcopy/mattrib/mmove
#    при установке ldlinux.sys/ldlinux.c32. Все три — симлинки на один бинарь
#    mtools (диспетчеризация по argv[0]); bundle_tool копирует содержимое, так
#    что три копии работают как надо. ---
bundle_tool mcopy
bundle_tool mattrib
bundle_tool mmove

#--- Модули syslinux (.c32) → usr/share/syslinux: SyslinuxTool ищет их рядом с
#    бинарём (<bindir>/../share/syslinux). Без них `syslinux --install` не
#    соберёт загрузку. ---
syslinux_share=""
for dir in /usr/lib/syslinux/modules/bios /usr/lib/syslinux /usr/share/syslinux; do
    if [[ -f "${dir}/ldlinux.c32" ]]; then syslinux_share="${dir}"; break; fi
done
if [[ -n "${syslinux_share}" ]]; then
    install -d "${APPDIR}/usr/share/syslinux"
    cp -a "${syslinux_share}"/*.c32 "${APPDIR}/usr/share/syslinux/" 2> /dev/null || true
    #--- Цепной MBR/GPT-MBR (mbr.bin, gptmbr.bin): SyslinuxTool пишет его в LBA0,
    #    чтобы BIOS цеплял VBR раздела, а не искал isolinux.bin в ISO-раскладке.
    #    На Ubuntu они в modules/bios, на других сборках — рядом с *.c32. ---
    for mbr in mbr.bin gptmbr.bin; do
        if [[ -f "${syslinux_share}/${mbr}" ]]; then
            cp -a "${syslinux_share}/${mbr}" "${APPDIR}/usr/share/syslinux/"
        fi
    done
    log "Модули syslinux: ${syslinux_share}/*.c32 + mbr.bin/gptmbr.bin → usr/share/syslinux"
else
    warn "Модули syslinux (.c32) не найдены — BIOS-загрузка Linux Live будет недоступна"
fi

#--- GRUB BIOS (Fedora и подобные). grub-install Ubuntu/2.06 — обычный ELF,
#    который ищет модули по /usr/lib/grub хоста; реального grub-install в
#    AppImage нет. Поэтому настоящий бинарь кладём в usr/bin под именем
#    grub-install.real (linuxdeploy проставит ему RPATH $ORIGIN/../lib и
#    подтянет libdevmapper/libefivar), а в usr/bin/grub-install ставим обёртку,
#    добавляющую --directory=<AppDir>/usr/share/lufus/grub/i386-pc.
#    Модули i386-pc держим под usr/share: usr/lib linuxdeploy обходит
#    рекурсивно и принял бы .mod за библиотеки. ---
grub_modules=""
for dir in /usr/lib/grub/i386-pc /usr/share/grub/i386-pc; do
    if [[ -d "${dir}" ]]; then grub_modules="${dir}"; break; fi
done
if [[ -n "${grub_modules}" ]]; then
    install -d "${APPDIR}/usr/share/lufus/grub/i386-pc"
    cp -a "${grub_modules}"/. "${APPDIR}/usr/share/lufus/grub/i386-pc/"
    log "Модули GRUB i386-pc: ${grub_modules} → usr/share/lufus/grub/i386-pc"

    if command -v grub-install > /dev/null 2>&1; then
        install -Dm755 "$(command -v grub-install)" "${APPDIR}/usr/bin/grub-install.real"
        cat > "${APPDIR}/usr/bin/grub-install" << 'GRUBWRAP'
#!/bin/sh
#--- Обёртка: указывает grub-install на модули i386-pc внутри AppDir ---
HERE="$(dirname "$(readlink -f "$0")")"
exec "${HERE}/grub-install.real" \
    --directory="${HERE}/../share/lufus/grub/i386-pc" "$@"
GRUBWRAP
        chmod +x "${APPDIR}/usr/bin/grub-install"
        log "grub-install обёрнут (модули i386-pc внутри AppDir)"
    else
        warn "grub-install не найден — BIOS-загрузка GRUB будет недоступна"
    fi
    bundle_tool grub-mkimage
else
    warn "Модули GRUB i386-pc не найдены — BIOS-загрузка GRUB будет недоступна"
fi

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