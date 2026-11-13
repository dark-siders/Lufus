find_package(Qt6 REQUIRED COMPONENTS Test)

#--- Модули Windows-модификаций. Подключаются к наборам, где нужен WriteJob
#    с планом преобразований: Job разбирает их из JSON, IsoWriter исполняет. ---
set(LUFUS_WINDOWS_SOURCES
  ${CMAKE_SOURCE_DIR}/src/core/windows/WindowsImage.cpp
  ${CMAKE_SOURCE_DIR}/src/core/windows/WimTool.cpp
  ${CMAKE_SOURCE_DIR}/src/core/windows/RegistryHive.cpp
  ${CMAKE_SOURCE_DIR}/src/core/windows/WindowsUnattend.cpp
  ${CMAKE_SOURCE_DIR}/src/core/windows/WindowsCustomizer.cpp
  ${CMAKE_SOURCE_DIR}/src/core/BootConfigPatcher.cpp
  ${CMAKE_SOURCE_DIR}/src/core/windows/WindowsApplier.cpp
  ${CMAKE_SOURCE_DIR}/src/core/windows/BcdBuilder.cpp
  ${CMAKE_SOURCE_DIR}/src/core/windows/BcdBcdboot.cpp
)

#--- Общая часть: модули ядра, нужные всем наборам тестов ---
set(LUFUS_CORE_SOURCES
  ${CMAKE_SOURCE_DIR}/src/core/Types.cpp
  ${CMAKE_SOURCE_DIR}/src/core/Progress.cpp
  ${CMAKE_SOURCE_DIR}/src/core/Job.cpp
  ${CMAKE_SOURCE_DIR}/src/core/DeviceInfo.cpp
  ${CMAKE_SOURCE_DIR}/src/core/MountInfo.cpp
  ${CMAKE_SOURCE_DIR}/src/core/SystemDiskFilter.cpp
  ${CMAKE_SOURCE_DIR}/src/core/DeviceEnumerator.cpp
  ${CMAKE_SOURCE_DIR}/src/core/RawWriter.cpp
  ${CMAKE_SOURCE_DIR}/src/core/BlockChecker.cpp
  ${CMAKE_SOURCE_DIR}/src/core/Crc32.cpp
  ${CMAKE_SOURCE_DIR}/src/core/PartitionTable.cpp
  ${CMAKE_SOURCE_DIR}/src/core/IsoImage.cpp
  ${CMAKE_SOURCE_DIR}/src/core/FilesystemFormatter.cpp
  ${CMAKE_SOURCE_DIR}/src/core/MountGuard.cpp
  ${CMAKE_SOURCE_DIR}/src/core/IsoExtractor.cpp
  ${CMAKE_SOURCE_DIR}/src/core/IsoLayout.cpp
  ${CMAKE_SOURCE_DIR}/src/core/IsoWriter.cpp
  ${CMAKE_SOURCE_DIR}/src/core/WriteVerifier.cpp
  ${CMAKE_SOURCE_DIR}/src/core/SyslinuxTool.cpp
  ${CMAKE_SOURCE_DIR}/src/core/GrubTool.cpp
  ${CMAKE_SOURCE_DIR}/src/core/BootloaderInstaller.cpp
  ${CMAKE_SOURCE_DIR}/src/core/Persistence.cpp
  ${CMAKE_SOURCE_DIR}/src/core/AutorunFiles.cpp
  ${CMAKE_SOURCE_DIR}/src/core/SecureErase.cpp
  ${LUFUS_WINDOWS_SOURCES}
)

#--- tst_core: типы, задание, журнал ---
qt_add_executable(tst_core
  tst_core.cpp
  ${CMAKE_SOURCE_DIR}/src/core/Types.cpp
  ${CMAKE_SOURCE_DIR}/src/core/Progress.cpp
  ${CMAKE_SOURCE_DIR}/src/core/Job.cpp
  ${CMAKE_SOURCE_DIR}/src/core/IsoExtractor.cpp
  ${CMAKE_SOURCE_DIR}/src/core/AutorunFiles.cpp
  ${LUFUS_WINDOWS_SOURCES}
)

target_include_directories(tst_core PRIVATE
  ${CMAKE_SOURCE_DIR}/src
  ${CMAKE_BINARY_DIR}/generated
)

target_link_libraries(tst_core PRIVATE PkgConfig::LIBARCHIVE
   Qt6::Test Qt6::Core)

add_test(NAME core COMMAND tst_core)

#--- tst_devices: перечисление носителей и защита от записи на системный диск ---
qt_add_executable(tst_devices
  tst_devices.cpp
  ${LUFUS_CORE_SOURCES}
)

target_include_directories(tst_devices PRIVATE
  ${CMAKE_SOURCE_DIR}/src
  ${CMAKE_BINARY_DIR}/generated
)

target_link_libraries(tst_devices PRIVATE PkgConfig::LIBARCHIVE
  
  Qt6::Test
  Qt6::Core
  Qt6::Concurrent
)

add_test(NAME devices COMMAND tst_devices)

#--- tst_deviceselector: виджет списка носителей и запрет системного диска ---
qt_add_executable(tst_deviceselector
  tst_deviceselector.cpp
  ${LUFUS_CORE_SOURCES}
  ${CMAKE_SOURCE_DIR}/src/ui/DeviceSelector.cpp
)

target_include_directories(tst_deviceselector PRIVATE
  ${CMAKE_SOURCE_DIR}/src
  ${CMAKE_BINARY_DIR}/generated
)

target_link_libraries(tst_deviceselector PRIVATE PkgConfig::LIBARCHIVE
  
  Qt6::Test
  Qt6::Core
  Qt6::Concurrent
  Qt6::Widgets
)

add_test(NAME deviceselector COMMAND tst_deviceselector)
set_tests_properties(deviceselector PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

#--- tst_rawwriter: запись образа, отмена и обратная проверка ---
qt_add_executable(tst_rawwriter
  tst_rawwriter.cpp
  ${LUFUS_CORE_SOURCES}
)

target_include_directories(tst_rawwriter PRIVATE
  ${CMAKE_SOURCE_DIR}/src
  ${CMAKE_BINARY_DIR}/generated
)

target_link_libraries(tst_rawwriter PRIVATE PkgConfig::LIBARCHIVE
  
  Qt6::Test
  Qt6::Core
  Qt6::Concurrent
  Threads::Threads
)

add_test(NAME rawwriter COMMAND tst_rawwriter)

#--- tst_blockcheck: диалог проверки носителя и карта блоков ---
qt_add_executable(tst_blockcheck
  tst_blockcheck.cpp
  ${LUFUS_CORE_SOURCES}
  ${CMAKE_SOURCE_DIR}/src/ui/BlockCheckDialog.cpp
)

target_include_directories(tst_blockcheck PRIVATE
  ${CMAKE_SOURCE_DIR}/src
  ${CMAKE_BINARY_DIR}/generated
)

target_link_libraries(tst_blockcheck PRIVATE PkgConfig::LIBARCHIVE
  
  Qt6::Test
  Qt6::Core
  Qt6::Concurrent
  Qt6::Widgets
  Threads::Threads
)

add_test(NAME blockcheck COMMAND tst_blockcheck)
set_tests_properties(blockcheck PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

#--- tst_isomode: CRC32/GPT, разбор ISO9660, команды mkfs и планирование разметки ---
qt_add_executable(tst_isomode
  tst_isomode.cpp
  ${CMAKE_SOURCE_DIR}/src/IsoImageBuilder.cpp
  ${LUFUS_CORE_SOURCES}
)

target_include_directories(tst_isomode PRIVATE
  ${CMAKE_SOURCE_DIR}/src
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_BINARY_DIR}/generated
)

target_link_libraries(tst_isomode PRIVATE
  Qt6::Test
  Qt6::Core
  Qt6::Concurrent
  Threads::Threads
)

if(LUFUS_LIBARCHIVE_FOUND)
  target_compile_definitions(tst_isomode PRIVATE LUFUS_HAVE_LIBARCHIVE=1)
  target_link_libraries(tst_isomode PRIVATE PkgConfig::LIBARCHIVE)
endif()

add_test(NAME isomode COMMAND tst_isomode)

#--- tst_syslinux: BIOS-загрузчик Linux Live (детект, правила, установка) ---
qt_add_executable(tst_syslinux
  tst_syslinux.cpp
  ${CMAKE_SOURCE_DIR}/src/IsoImageBuilder.cpp
  ${LUFUS_CORE_SOURCES}
)

target_include_directories(tst_syslinux PRIVATE
  ${CMAKE_SOURCE_DIR}/src
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_BINARY_DIR}/generated
)

target_link_libraries(tst_syslinux PRIVATE
  Qt6::Test
  Qt6::Core
  Qt6::Concurrent
  Threads::Threads
)

if(LUFUS_LIBARCHIVE_FOUND)
  target_compile_definitions(tst_syslinux PRIVATE LUFUS_HAVE_LIBARCHIVE=1)
  target_link_libraries(tst_syslinux PRIVATE PkgConfig::LIBARCHIVE)
endif()

add_test(NAME syslinux COMMAND tst_syslinux)

#--- tst_persistence: файл `writable`, токен persistent и резерв разметки ---
qt_add_executable(tst_persistence
  tst_persistence.cpp
  ${LUFUS_CORE_SOURCES}
)

target_include_directories(tst_persistence PRIVATE
  ${CMAKE_SOURCE_DIR}/src
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_BINARY_DIR}/generated
)

target_link_libraries(tst_persistence PRIVATE
  Qt6::Test
  Qt6::Core
  Qt6::Concurrent
  Threads::Threads
)

if(LUFUS_LIBARCHIVE_FOUND)
  target_compile_definitions(tst_persistence PRIVATE LUFUS_HAVE_LIBARCHIVE=1)
  target_link_libraries(tst_persistence PRIVATE PkgConfig::LIBARCHIVE)
endif()

add_test(NAME persistence COMMAND tst_persistence)

#--- tst_windowsinfo: обнаружение установочного образа Windows ---#
qt_add_executable(tst_windowsinfo
  tst_windowsinfo.cpp
  ${CMAKE_SOURCE_DIR}/src/IsoImageBuilder.cpp
  ${CMAKE_SOURCE_DIR}/src/core/IsoImage.cpp
  ${CMAKE_SOURCE_DIR}/src/core/IsoExtractor.cpp
  ${CMAKE_SOURCE_DIR}/src/core/Types.cpp
  ${CMAKE_SOURCE_DIR}/src/core/windows/WindowsImage.cpp
)

target_include_directories(tst_windowsinfo PRIVATE
  ${CMAKE_SOURCE_DIR}/src
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_BINARY_DIR}/generated
)

target_link_libraries(tst_windowsinfo PRIVATE
  Qt6::Test
  Qt6::Core
)

if(LUFUS_LIBARCHIVE_FOUND)
  target_compile_definitions(tst_windowsinfo PRIVATE LUFUS_HAVE_LIBARCHIVE=1)
  target_link_libraries(tst_windowsinfo PRIVATE PkgConfig::LIBARCHIVE)
endif()

add_test(NAME windowsinfo COMMAND tst_windowsinfo)

#--- tst_wimtool: обёртка над wimlib-imagex и применение WIM-правок ---
qt_add_executable(tst_wimtool
  tst_wimtool.cpp
  ${CMAKE_SOURCE_DIR}/src/core/windows/WimTool.cpp
  ${CMAKE_SOURCE_DIR}/src/core/BootConfigPatcher.cpp
  ${CMAKE_SOURCE_DIR}/src/core/windows/WindowsApplier.cpp
  ${CMAKE_SOURCE_DIR}/src/core/windows/RegistryHive.cpp
)

target_include_directories(tst_wimtool PRIVATE
  ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(tst_wimtool PRIVATE PkgConfig::LIBARCHIVE
  
  Qt6::Test
  Qt6::Core
)

add_test(NAME wimtool COMMAND tst_wimtool)

#--- tst_windowsunattend: генератор autounattend.xml ---#
qt_add_executable(tst_windowsunattend
  tst_windowsunattend.cpp
  ${CMAKE_SOURCE_DIR}/src/core/windows/WindowsUnattend.cpp
)

target_include_directories(tst_windowsunattend PRIVATE
  ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(tst_windowsunattend PRIVATE PkgConfig::LIBARCHIVE
  
  Qt6::Test
  Qt6::Core
)

add_test(NAME windowsunattend COMMAND tst_windowsunattend)

#--- tst_windowscustomizer: оркестратор Windows-модификаций ---#
qt_add_executable(tst_windowscustomizer
  tst_windowscustomizer.cpp
  ${CMAKE_SOURCE_DIR}/src/core/windows/WindowsCustomizer.cpp
  ${CMAKE_SOURCE_DIR}/src/core/windows/WindowsUnattend.cpp
  ${CMAKE_SOURCE_DIR}/src/core/windows/WindowsImage.cpp
  ${CMAKE_SOURCE_DIR}/src/core/windows/RegistryHive.cpp
)

target_include_directories(tst_windowscustomizer PRIVATE
  ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(tst_windowscustomizer PRIVATE PkgConfig::LIBARCHIVE
  
  Qt6::Test
  Qt6::Core
)

add_test(NAME windowscustomizer COMMAND tst_windowscustomizer)

#--- tst_windowsoptionspanel: UI панель Windows опций ---#
qt_add_executable(tst_windowsoptionspanel
  tst_windowsoptionspanel.cpp
  ${CMAKE_SOURCE_DIR}/src/ui/WindowsOptionsPanel.cpp
  ${CMAKE_SOURCE_DIR}/src/core/windows/WindowsUnattend.cpp
)

target_include_directories(tst_windowsoptionspanel PRIVATE
  ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(tst_windowsoptionspanel PRIVATE PkgConfig::LIBARCHIVE
  
  Qt6::Test
  Qt6::Widgets
  Qt6::Core
)

add_test(NAME windowsoptionspanel COMMAND tst_windowsoptionspanel)
#--- Панель — виджет, поэтому тесту нужен offscreen: в сборке пакета (nix build)
#    дисплея нет, и QApplication без платформы падает с abort ---
set_tests_properties(windowsoptionspanel PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

#--- tst_registry: офлайн-правка реестра через reged ---#
qt_add_executable(tst_registry
  tst_registry.cpp
  ${CMAKE_SOURCE_DIR}/src/core/windows/RegistryHive.cpp
)

target_include_directories(tst_registry PRIVATE
  ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(tst_registry PRIVATE PkgConfig::LIBARCHIVE
  
  Qt6::Test
  Qt6::Core
)
target_compile_options(tst_registry PRIVATE -O0)


add_test(NAME registry COMMAND tst_registry)

#--- tst_windowsisodownload: каталог и цепочка запросов загрузки Windows ---#
qt_add_executable(tst_windowsisodownload
  tst_windowsisodownload.cpp
  ${CMAKE_SOURCE_DIR}/src/core/download/WindowsIsoCatalog.cpp
  ${CMAKE_SOURCE_DIR}/src/core/download/WindowsIsoService.cpp
)

target_include_directories(tst_windowsisodownload PRIVATE
  ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(tst_windowsisodownload PRIVATE
  Qt6::Test
  Qt6::Core
)

add_test(NAME windowsisodownload COMMAND tst_windowsisodownload)

#--- tst_checksum: контрольные суммы образа за один проход ---#
qt_add_executable(tst_checksum
  tst_checksum.cpp
  ${CMAKE_SOURCE_DIR}/src/core/ImageChecksum.cpp
)

target_include_directories(tst_checksum PRIVATE
  ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(tst_checksum PRIVATE
  Qt6::Test
  Qt6::Core
  Qt6::Concurrent
)

add_test(NAME checksum COMMAND tst_checksum)

#--- tst_i18n: каталоги переводов и совпадение контекстов с .ts ---
qt_add_executable(tst_i18n
  tst_i18n.cpp
  ${CMAKE_SOURCE_DIR}/src/resources/lufus.qrc
)

target_include_directories(tst_i18n PRIVATE
  ${CMAKE_SOURCE_DIR}/src
  ${CMAKE_BINARY_DIR}/generated
)

target_link_libraries(tst_i18n PRIVATE PkgConfig::LIBARCHIVE
  
  Qt6::Test
  Qt6::Core
  Qt6::Concurrent
)

add_test(NAME i18n COMMAND tst_i18n)

#--- tst_versioncompare: сравнение версий (v-префикс, сегменты, суффиксы) ---#
qt_add_executable(tst_versioncompare
  tst_versioncompare.cpp
  ${CMAKE_SOURCE_DIR}/src/core/VersionCompare.cpp
)

target_include_directories(tst_versioncompare PRIVATE
  ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(tst_versioncompare PRIVATE
  Qt6::Test
  Qt6::Core
)

add_test(NAME versioncompare COMMAND tst_versioncompare)

#--- tst_updatechecker: разбор релизов altlinux.space и определение новой версии ---#
qt_add_executable(tst_updatechecker
  tst_updatechecker.cpp
  ${CMAKE_SOURCE_DIR}/src/core/UpdateChecker.cpp
  ${CMAKE_SOURCE_DIR}/src/core/VersionCompare.cpp
)

target_include_directories(tst_updatechecker PRIVATE
  ${CMAKE_SOURCE_DIR}/src
  ${CMAKE_BINARY_DIR}/generated
)

target_link_libraries(tst_updatechecker PRIVATE
  Qt6::Test
  Qt6::Core
)

add_test(NAME updatechecker COMMAND tst_updatechecker)

#--- tst_wtg: Windows To Go — device-element/BCD, план GPT, apply-команда, извлечение WIM ---
qt_add_executable(tst_wtg
  tst_wtg.cpp
  ${LUFUS_CORE_SOURCES}
  ${CMAKE_SOURCE_DIR}/src/core/windows/WindowsToGoWriter.cpp
  ${CMAKE_SOURCE_DIR}/src/IsoImageBuilder.cpp
  ${CMAKE_SOURCE_DIR}/src/resources/lufus.qrc
)

target_include_directories(tst_wtg PRIVATE
  ${CMAKE_SOURCE_DIR}/src
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_BINARY_DIR}/generated
)

#--- Эталонные данные тестов (`tests/data`): BCD с флешки Rufus под Windows 11 ---
target_compile_definitions(tst_wtg PRIVATE
  LUFUS_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")

if(LUFUS_LIBARCHIVE_FOUND)
  target_compile_definitions(tst_wtg PRIVATE LUFUS_HAVE_LIBARCHIVE=1)
  target_link_libraries(tst_wtg PRIVATE PkgConfig::LIBARCHIVE)
endif()

target_link_libraries(tst_wtg PRIVATE
  Qt6::Test
  Qt6::Core
  Qt6::Concurrent
  Threads::Threads
)

add_test(NAME wtg COMMAND tst_wtg)

#--- tst_cli: разбор опций полного CLI-режима и проверка сочетаний ---#
qt_add_executable(tst_cli
  tst_cli.cpp
  ${CMAKE_SOURCE_DIR}/src/cli/CliOptions.cpp
)

target_include_directories(tst_cli PRIVATE
  ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(tst_cli PRIVATE
  Qt6::Test
  Qt6::Core
)

add_test(NAME cli COMMAND tst_cli)
