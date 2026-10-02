find_package(Qt6 REQUIRED COMPONENTS Test)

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
)

#--- tst_core: типы, задание, журнал ---
qt_add_executable(tst_core
  tst_core.cpp
  ${CMAKE_SOURCE_DIR}/src/core/Types.cpp
  ${CMAKE_SOURCE_DIR}/src/core/Progress.cpp
  ${CMAKE_SOURCE_DIR}/src/core/Job.cpp
)

target_include_directories(tst_core PRIVATE
  ${CMAKE_SOURCE_DIR}/src
  ${CMAKE_BINARY_DIR}/generated
)

target_link_libraries(tst_core PRIVATE Qt6::Test Qt6::Core)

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

target_link_libraries(tst_devices PRIVATE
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

target_link_libraries(tst_deviceselector PRIVATE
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

target_link_libraries(tst_rawwriter PRIVATE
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

target_link_libraries(tst_blockcheck PRIVATE
  Qt6::Test
  Qt6::Core
  Qt6::Concurrent
  Qt6::Widgets
  Threads::Threads
)

add_test(NAME blockcheck COMMAND tst_blockcheck)
set_tests_properties(blockcheck PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
