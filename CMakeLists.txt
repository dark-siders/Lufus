#--- lufus — нативный аналог Rufus для Linux ---
# Сборка: cmake -S . -B build -G Ninja && cmake --build build
# Полный цикл разработки: nix develop (см. flake.nix)

cmake_minimum_required(VERSION 3.21)

project(lufus
  VERSION 1.3.0
  DESCRIPTION "Нативная утилита записи ISO/IMG на USB-накопители"
  LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_INCLUDE_CURRENT_DIR ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Тип сборки" FORCE)
endif()

include(GNUInstallDirs)

#--- Точка входа приложения ---#
# ВАЖНО: путь к бинарю используется в main.cpp для самоповторного запуска через
# pkexec, поэтому имя фиксировано.
set(LUFUS_APP_NAME "lufus")
set(LUFUS_APP_ID "org.lufus.Lufus")
set(LUFUS_DISPLAY_NAME "Lufus")

option(LUFUS_WITH_LIBARCHIVE "Собирать с поддержкой libarchive (распаковка ISO)" ON)
option(LUFUS_BUILD_TESTS "Собирать модульные тесты" ON)

find_package(Qt6 6.2 REQUIRED COMPONENTS Core Gui Widgets Concurrent Network)
#--- Параллельное чтение носителя в BlockChecker построено на std::thread ---
find_package(Threads REQUIRED)

#--- libarchive: основной путь распаковки ISO, bsdtar — запасной ---#
set(LUFUS_LIBARCHIVE_FOUND OFF)
if(LUFUS_WITH_LIBARCHIVE)
  find_package(PkgConfig QUIET)
  if(PkgConfig_FOUND)
    pkg_check_modules(LIBARCHIVE QUIET IMPORTED_TARGET libarchive)
    if(LIBARCHIVE_FOUND)
      set(LUFUS_LIBARCHIVE_FOUND ON)
    endif()
  endif()
  if(NOT LUFUS_LIBARCHIVE_FOUND)
    message(STATUS "libarchive не найден — будет использован bsdtar")
  endif()
endif()

#--- Обратное трассирование для crash dump: glibc отдаёт backtrace в libc,
#    на musl/FreeBSD нужен libexecinfo, без него дамп пишется без трассировки.
#    Проверка на C++: проект включает только этот язык, а check_include_file
#    собирал бы C-файл и падал с "Unknown extension" ---#
include(CheckCXXSourceCompiles)
set(LUFUS_HAVE_EXECINFO OFF)
set(LUFUS_EXECINFO_EXTRA_LIB "")
set(LUFUS_EXECINFO_SNIPPET
    "#include <execinfo.h>
int main() { void *frames[4]; return backtrace(frames, 4); }")
set(CMAKE_REQUIRED_LIBRARIES "")
check_cxx_source_compiles("${LUFUS_EXECINFO_SNIPPET}" LUFUS_EXECINFO_IN_LIBC)
if(LUFUS_EXECINFO_IN_LIBC)
  set(LUFUS_HAVE_EXECINFO ON)
else()
  set(CMAKE_REQUIRED_LIBRARIES execinfo)
  check_cxx_source_compiles("${LUFUS_EXECINFO_SNIPPET}" LUFUS_EXECINFO_IN_LIB)
  unset(CMAKE_REQUIRED_LIBRARIES)
  if(LUFUS_EXECINFO_IN_LIB)
    set(LUFUS_HAVE_EXECINFO ON)
    set(LUFUS_EXECINFO_EXTRA_LIB execinfo)
  endif()
endif()
if(LUFUS_HAVE_EXECINFO)
  message(STATUS "execinfo найден — crash dump будет содержать backtrace")
else()
  message(STATUS "execinfo не найден — crash dump будет без трассировки")
endif()

#--- Сгенерированный заголовок с версией ---#
configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/cmake/LufusVersion.h.in
  ${CMAKE_CURRENT_BINARY_DIR}/generated/lufus/LufusVersion.h
  @ONLY
)

set(LUFUS_SOURCES
  src/main.cpp

  src/cli/CliOptions.cpp
  src/cli/CliRunner.cpp

  src/core/Types.cpp
  src/core/Progress.cpp
  src/core/DeviceInfo.cpp
  src/core/Job.cpp
  src/core/DeviceEnumerator.cpp
  src/core/MountInfo.cpp
  src/core/SystemDiskFilter.cpp
  src/core/RawWriter.cpp
  src/core/BlockChecker.cpp
  src/core/Crc32.cpp
  src/core/IsoImage.cpp
  src/core/PartitionTable.cpp
  src/core/FilesystemFormatter.cpp
  src/core/MountGuard.cpp
  src/core/IsoExtractor.cpp
  src/core/IsoLayout.cpp
  src/core/IsoWriter.cpp
  src/core/WriteVerifier.cpp
  src/core/ImageChecksum.cpp
  src/core/BootConfigPatcher.cpp
  src/core/SyslinuxTool.cpp
  src/core/GrubTool.cpp
  src/core/BootloaderInstaller.cpp
  src/core/Persistence.cpp
  src/core/AutorunFiles.cpp
  src/core/SecureErase.cpp
  src/core/RootAuthority.cpp
  src/core/TranslationManager.cpp
  src/core/VersionCompare.cpp
  src/core/UpdateChecker.cpp
  src/core/ErrorLog.cpp

  src/core/windows/WindowsImage.cpp
  src/core/windows/WimTool.cpp
  src/core/windows/RegistryHive.cpp
  src/core/windows/WindowsCustomizer.cpp
  src/core/windows/WindowsUnattend.cpp
  src/core/windows/WindowsApplier.cpp
  src/core/windows/UnattendOptions.cpp
  src/core/windows/BcdBuilder.cpp
  src/core/windows/BcdBcdboot.cpp
  src/core/windows/WindowsToGoWriter.cpp

  src/core/download/WindowsIsoCatalog.cpp
  src/core/download/WindowsIsoService.cpp
  src/core/download/QNetworkHttpClient.cpp
  src/core/download/FileDownloader.cpp

  src/ui/MainWindow.cpp
  src/ui/DeviceSelector.cpp
  src/ui/ImageOptionsPanel.cpp
  src/ui/ProgressPanel.cpp
  src/ui/LogDock.cpp
  src/ui/LogDialog.cpp
  src/ui/AboutDialog.cpp
  src/ui/BlockCheckDialog.cpp
  src/ui/ChecksumDialog.cpp
  src/ui/WindowsOptionsPanel.cpp
  src/ui/PersistencePanel.cpp
  src/ui/DownloadDialog.cpp

  src/resources/lufus.qrc
)

set(LUFUS_HEADERS
  src/cli/CliOptions.h
  src/cli/CliRunner.h
  src/core/Types.h
  src/core/Job.h
  src/core/Progress.h
  src/core/DeviceInfo.h
  src/core/DeviceEnumerator.h
  src/core/MountInfo.h
  src/core/SystemDiskFilter.h
  src/core/RawWriter.h
  src/core/BlockChecker.h
  src/core/Crc32.h
  src/core/IsoImage.h
  src/core/PartitionTable.h
  src/core/FilesystemFormatter.h
  src/core/MountGuard.h
  src/core/IsoExtractor.h
  src/core/IsoLayout.h
  src/core/IsoWriter.h
  src/core/WriteVerifier.h
  src/core/ImageChecksum.h
  src/core/SyslinuxTool.h
  src/core/GrubTool.h
  src/core/BootloaderInstaller.h
  src/core/Persistence.h
  src/core/AutorunFiles.h
  src/core/SecureErase.h
  src/core/RootAuthority.h
  src/core/TranslationManager.h
  src/core/VersionCompare.h
  src/core/UpdateChecker.h

  src/core/windows/WindowsImage.h
  src/core/windows/WindowsUnattend.h
  src/core/windows/WindowsCustomizer.h
  src/core/windows/WindowsApplier.h
  src/core/windows/UnattendOptions.h
  src/core/windows/WimTool.h
  src/core/windows/RegistryHive.h
  src/core/windows/BcdBuilder.h
  src/core/windows/BcdBcdboot.h
  src/core/windows/WindowsToGoWriter.h

  src/ui/MainWindow.h
  src/ui/DeviceSelector.h
  src/ui/ImageOptionsPanel.h
  src/ui/ProgressPanel.h
  src/ui/LogDock.h
  src/ui/LogDialog.h
  src/ui/AboutDialog.h
  src/ui/BlockCheckDialog.h
  src/ui/ChecksumDialog.h
  src/ui/WindowsOptionsPanel.h
  src/ui/PersistencePanel.h
  src/ui/DownloadDialog.h

  src/core/download/WindowsIsoCatalog.h
  src/core/download/WindowsIsoService.h
  src/core/download/QNetworkHttpClient.h
  src/core/download/FileDownloader.h
)

#--- Переводы (.ts -> .qm) ---
# qt6_create_translation требует LinguistTools, которого нет в nixpkgs 26.05,
# поэтому .qm собираются own custom command. Раньше переводы компилировались
# вручную, и несвежий .qm молча показывал английский текст вместо русского.
find_program(LUFUS_LRELEASE lrelease)
if(LUFUS_LRELEASE)
  file(GLOB LUFUS_TS_FILES ${CMAKE_CURRENT_SOURCE_DIR}/src/resources/translations/*.ts)
  set(LUFUS_QM_FILES)
  foreach(ts ${LUFUS_TS_FILES})
    get_filename_component(base ${ts} NAME_WE)
    set(qm ${CMAKE_CURRENT_SOURCE_DIR}/src/resources/translations/${base}.qm)
    add_custom_command(
      OUTPUT ${qm}
      COMMAND ${LUFUS_LRELEASE} -silent ${ts} -qm ${qm}
      DEPENDS ${ts}
      COMMENT "lrelease ${base}.ts -> ${base}.qm"
      VERBATIM
    )
    list(APPEND LUFUS_QM_FILES ${qm})
  endforeach()
  add_custom_target(lufus_translations ALL DEPENDS ${LUFUS_QM_FILES})
else()
  message(WARNING "lrelease не найден: .qm собираются вручную (lrelease src/resources/translations/lufus_*.ts)")
endif()

qt_add_executable(${LUFUS_APP_NAME} ${LUFUS_SOURCES} ${LUFUS_HEADERS})

target_include_directories(${LUFUS_APP_NAME} PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/src
  ${CMAKE_CURRENT_BINARY_DIR}/generated
)

target_link_libraries(${LUFUS_APP_NAME} PRIVATE
  Qt6::Core
  Qt6::Gui
  Qt6::Widgets
  Qt6::Concurrent
  Qt6::Network
  Threads::Threads
)

if(LUFUS_LIBARCHIVE_FOUND)
  target_link_libraries(${LUFUS_APP_NAME} PRIVATE PkgConfig::LIBARCHIVE)
  target_compile_definitions(${LUFUS_APP_NAME} PRIVATE LUFUS_HAVE_LIBARCHIVE=1)
endif()

if(LUFUS_HAVE_EXECINFO)
  target_compile_definitions(${LUFUS_APP_NAME} PRIVATE LUFUS_HAVE_EXECINFO=1)
  if(LUFUS_EXECINFO_EXTRA_LIB)
    target_link_libraries(${LUFUS_APP_NAME} PRIVATE ${LUFUS_EXECINFO_EXTRA_LIB})
  endif()
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(${LUFUS_APP_NAME} PRIVATE -Wall -Wextra)
endif()

#--- Шаблоны метаданных для всех каналов распространения ---#
set(LUFUS_PACKAGEDIR ${CMAKE_CURRENT_BINARY_DIR}/packaging)
configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/packaging/desktop/${LUFUS_APP_NAME}.desktop.in
  ${LUFUS_PACKAGEDIR}/${LUFUS_APP_NAME}.desktop
  @ONLY
)
configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/packaging/metainfo/${LUFUS_APP_ID}.metainfo.xml.in
  ${LUFUS_PACKAGEDIR}/${LUFUS_APP_ID}.metainfo.xml
  @ONLY
)
configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/packaging/polkit/${LUFUS_APP_ID}.policy.in
  ${LUFUS_PACKAGEDIR}/${LUFUS_APP_ID}.policy
  @ONLY
)
configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/docs/${LUFUS_APP_NAME}.1.in
  ${LUFUS_PACKAGEDIR}/${LUFUS_APP_NAME}.1
  @ONLY
)

install(TARGETS ${LUFUS_APP_NAME}
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  BUNDLE  DESTINATION .
)
install(FILES ${LUFUS_PACKAGEDIR}/${LUFUS_APP_NAME}.desktop
  DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)
install(FILES ${LUFUS_PACKAGEDIR}/${LUFUS_APP_ID}.metainfo.xml
  DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo
)
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/packaging/icons/${LUFUS_APP_ID}.png
  DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps
)
install(FILES ${LUFUS_PACKAGEDIR}/${LUFUS_APP_ID}.policy
  DESTINATION ${CMAKE_INSTALL_DATADIR}/polkit-1/actions
)
install(FILES ${LUFUS_PACKAGEDIR}/${LUFUS_APP_NAME}.1
  DESTINATION ${CMAKE_INSTALL_MANDIR}/man1
)

#--- Модульные тесты ---#
if(LUFUS_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

#--- Переводы должны быть собраны до ресурсов: qrc встраивает .qm ---
if(TARGET lufus_translations)
  add_dependencies(${LUFUS_APP_NAME} lufus_translations)
endif()