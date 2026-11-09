#!/usr/bin/env bash
#--- Сборка rpm-пакета lufus (Fedora) ---
#
# Пакет собирается в контейнере Fedora, чтобы .rpm был совместим с целевой
# системой: glibc и Qt берутся из той же ветки Fedora. На NixOS glibc новее,
# собранный здесь пакет на Fedora не установится (для NixOS есть nix build).
#
# Сборка идёт через rpmbuild: исходники упаковываются в тарбол из файлов
# репозитория (включая ещё не закоммиченные — тех же, что попадут в git),
# спецификация — packaging/rpm/lufus.spec, версия берётся из CMakeLists.txt.
# Результат — в build-rpm/.
#
# Примеры:
#   scripts/build-rpm.sh              # собрать образ и пакет
#   scripts/build-rpm.sh --no-clean   # не чистить build-rpm перед сборкой
#   scripts/build-rpm.sh --nocheck    # пропустить ctest (rpmbuild --nocheck)

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(dirname "${SCRIPT_DIR}")"
BUILD_DIR="${PROJECT_ROOT}/build-rpm"
TOP_DIR="${BUILD_DIR}/rpmbuild"

VERSION="$(grep -A5 'project(lufus' "${PROJECT_ROOT}/CMakeLists.txt" \
    | sed -nE 's/.*VERSION[[:space:]]+([0-9][0-9.]*).*/\1/p' | head -n1)"
if [[ -z "${VERSION}" ]]; then
    echo "Не удалось определить версию из CMakeLists.txt" >&2
    exit 1
fi

BUILDER_IMAGE="lufus-rpm-builder:42"
DOCKERFILE="${PROJECT_ROOT}/packaging/docker/Dockerfile.rpm"
SPEC_SRC="${PROJECT_ROOT}/packaging/rpm/lufus.spec"
TARBALL_NAME="lufus-${VERSION}.tar.gz"

CLEAN=true
RPMBUILD_EXTRA=()
for arg in "$@"; do
    case "${arg}" in
        --no-clean) CLEAN=false ;;
        --nocheck) RPMBUILD_EXTRA+=(--nocheck) ;;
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
rm -rf "${TOP_DIR}"
mkdir -p "${TOP_DIR}"/{BUILD,BUILDROOT,RPMS,SOURCES,SPECS,SRPMS}

#--- 1. Тарбол исходников ---
#    Берём ровно то, что войдёт в git: отслеживаемые и новые файлы, кроме
#    игнорируемых (.gitignore отсекает build/, result/, *.rpm и т.п.).
#    Удалённые из рабочего дерева файлы пропускаем (git ls-files о них помнит).
#    Внутри архив раскрывается в lufus-<version>/ — этого ждёт %setup -q. ---
log "Упаковка исходников в ${TARBALL_NAME}"
(
    cd "${PROJECT_ROOT}"
    git ls-files -z --cached --others --exclude-standard \
        | while IFS= read -r -d '' file; do
              [[ -e "${file}" ]] && printf '%s\0' "${file}"
          done \
        | tar --null --files-from=- --transform="s,^,lufus-${VERSION}/," \
              -czf "${TOP_DIR}/SOURCES/${TARBALL_NAME}"
)

cp "${SPEC_SRC}" "${TOP_DIR}/SPECS/lufus.spec"

#--- 2. Сборочный образ (Fedora + Qt6/cmake/rpm-build и утилиты записи) ---
log "Сборка образа сборщика: ${BUILDER_IMAGE}"
docker build -t "${BUILDER_IMAGE}" -f "${DOCKERFILE}" "${PROJECT_ROOT}"

#--- 3. rpmbuild внутри контейнера ---
#    Всё дерево rpmbuild лежит на хосте в build-rpm/ и монтируется в /rpmbuild,
#    поэтому готовые .rpm сразу возвращаются в build-rpm/RPMS.
#    %{dist} сам rpmbuild не определяет — подставляем ветку Fedora из образа.
#    QT_QPA_PLATFORM=offscreen — в контейнере нет дисплея (как в CI).
log "Сборка пакета (rpmbuild) в Fedora…"
docker run --rm \
    --security-opt label=disable \
    -e HOME=/tmp \
    -e QT_QPA_PLATFORM=offscreen \
    -v "${TOP_DIR}:/rpmbuild" \
    -w /rpmbuild \
    "${BUILDER_IMAGE}" \
    bash -c "rpmbuild -bb ${RPMBUILD_EXTRA[*]:-} \
        --define '_topdir /rpmbuild' \
        --define 'lufus_version ${VERSION}' \
        --define \"dist .fc\$(rpm -E %fedora)\" \
        /rpmbuild/SPECS/lufus.spec"

#--- 4. Проверка результата и возврат владельцу ---
shopt -s nullglob
rpms=("${TOP_DIR}"/RPMS/*/*.rpm)
shopt -u nullglob
if [[ ${#rpms[@]} -eq 0 ]]; then
    err "Пакет .rpm не создан"
    exit 1
fi

if [[ "${RUN_UID}" != "0" && "$(id -u)" -eq 0 ]]; then
    chown -R "${RUN_UID}:${RUN_GID}" "${BUILD_DIR}"
fi

log "Готово:"
ls -lh "${rpms[@]}"
