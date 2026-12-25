cmake_minimum_required(VERSION 3.13 FATAL_ERROR)

if(NOT TARGET score_lib_base)
  include(ScoreExternalAddon)
endif()

project(score_addon_openzen LANGUAGES CXX)

score_common_setup()

include(openzen.cmake)
if(NOT TARGET score_openzen)
  message(STATUS "score-addon-openzen: OpenZen unavailable, skipping")
  return()
endif()

add_library(score_addon_openzen
  "${CMAKE_CURRENT_SOURCE_DIR}/OpenZen/Device.hpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/OpenZen/Manager.hpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/OpenZen/Protocol.hpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/OpenZen/ProtocolFactory.hpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/OpenZen/ProtocolSettingsWidget.hpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/OpenZen/SpecificSettings.hpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/score_addon_openzen.hpp"

  "${CMAKE_CURRENT_SOURCE_DIR}/OpenZen/Device.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/OpenZen/Manager.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/OpenZen/Protocol.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/OpenZen/ProtocolFactory.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/OpenZen/ProtocolSettingsWidget.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/OpenZen/SpecificSettingsSerialization.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/score_addon_openzen.cpp"
)

target_include_directories(score_addon_openzen
  PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_link_libraries(score_addon_openzen
  PUBLIC
    score_plugin_deviceexplorer
  PRIVATE
    score_openzen
)

if(COMMAND score_register_license)
  score_register_license(OpenZen URL "https://bitbucket.org/lpresearch/openzen" FILES "${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/openzen/LICENSE")
  score_register_license(GSL URL "https://github.com/microsoft/GSL" FILES "${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/GSL/LICENSE")
  score_register_license(expected-lite URL "https://github.com/martinmoene/expected-lite" FILES "${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/expected-lite/LICENSE.txt")
  if(OPENZEN_BLUETOOTH)
    score_register_license(bluetooth-serial-port URL "https://github.com/Agamnentzar/bluetooth-serial-port"
      FILES "${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/openzen/src/utility/bluetooth-serial-port/LICENSE.md")
  endif()
endif()

setup_score_plugin(score_addon_openzen)

# Tests. `test_mapping` needs nothing at all; `test_backend` runs the real
# backend, and the cases tagged [hardware] are skipped when no sensor is
# attached. `manager_smoke` is a standalone harness that prints a readable
# trace and pauses so the cable can be pulled - handy when bringing up a new
# sensor, but not something to run in CI.
option(SCORE_ADDON_OPENZEN_TESTS "Build the OpenZen tests" OFF)
if(SCORE_ADDON_OPENZEN_TESTS)
  if(NOT TARGET Catch2::Catch2WithMain)
    include(FetchContent)
    FetchContent_Declare(
      Catch2openzen
      GIT_REPOSITORY https://github.com/catchorg/Catch2.git
      GIT_TAG v3.16.1
      GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(Catch2openzen)
  endif()

  add_executable(score_addon_openzen_tests
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_backend.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/OpenZen/Manager.cpp"
  )
  target_include_directories(score_addon_openzen_tests
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
  target_link_libraries(score_addon_openzen_tests
    PRIVATE Catch2::Catch2WithMain score_openzen ossia)
  target_compile_features(score_addon_openzen_tests PRIVATE cxx_std_20)

  # Only the cases that need no sensor, so this is safe to run anywhere.
  add_test(NAME score_addon_openzen_tests
           COMMAND score_addon_openzen_tests "~[hardware]")

  # libbluetooth is opened at run time on Linux (OpenZen's LibBluetooth).
  # - score_addon_openzen_bluetooth: whatever libbluetooth.so.3 the loader
  #   finds; with a complete BlueZ, every entry point is checked.
  # - score_addon_openzen_bluetooth_partial: the loader finds a libbluetooth.so.3
  #   that exports only ba2str, so the Bluetooth system must not be registered.
  # - score_addon_openzen_bluetooth_not_linked: the program with OpenZen in it
  #   does not need libbluetooth.so.3 to start.
  if(OPENZEN_BLUETOOTH AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_library(score_openzen_partial_libbluetooth SHARED
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/partial_libbluetooth.c")
    set_target_properties(score_openzen_partial_libbluetooth PROPERTIES
      OUTPUT_NAME bluetooth
      SOVERSION 3
      C_VISIBILITY_PRESET default
      LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/partial-libbluetooth")

    add_executable(score_addon_openzen_bluetooth_tests
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_bluetooth.cpp")
    # The test reaches OpenZen's internal loader and registry.
    target_include_directories(score_addon_openzen_bluetooth_tests SYSTEM
      PRIVATE
        "${OPENZEN_ROOT}/src"
        "${OPENZEN_GSL}/include"
        "${OPENZEN_EXPECTED}/include"
        "${OPENZEN_LIBBLUETOOTH_INCLUDE_DIR}")
    target_compile_definitions(score_addon_openzen_bluetooth_tests
      PRIVATE
        SCORE_OPENZEN_TEST_PARTIAL_LIBBLUETOOTH="$<TARGET_FILE:score_openzen_partial_libbluetooth>")
    target_link_libraries(score_addon_openzen_bluetooth_tests
      PRIVATE Catch2::Catch2WithMain score_openzen ${CMAKE_DL_LIBS})
    target_compile_features(score_addon_openzen_bluetooth_tests PRIVATE cxx_std_20)
    add_dependencies(score_addon_openzen_bluetooth_tests score_openzen_partial_libbluetooth)

    add_test(NAME score_addon_openzen_bluetooth
             COMMAND score_addon_openzen_bluetooth_tests)
    add_test(NAME score_addon_openzen_bluetooth_partial
             COMMAND score_addon_openzen_bluetooth_tests)
    set_tests_properties(score_addon_openzen_bluetooth_partial PROPERTIES
      ENVIRONMENT_MODIFICATION
        "LD_LIBRARY_PATH=path_list_prepend:$<TARGET_FILE_DIR:score_openzen_partial_libbluetooth>;SCORE_OPENZEN_TEST_EXPECT_PARTIAL_LIBBLUETOOTH=set:1")
    if(CMAKE_READELF)
      add_test(NAME score_addon_openzen_bluetooth_not_linked
               COMMAND "${CMAKE_COMMAND}"
                 "-DREADELF=${CMAKE_READELF}"
                 "-DPROGRAM=$<TARGET_FILE:score_addon_openzen_bluetooth_tests>"
                 -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_bluetooth_not_linked.cmake")
    endif()
  endif()

  add_executable(score_addon_openzen_smoke
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/manager_smoke.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/OpenZen/Manager.cpp"
  )
  target_include_directories(score_addon_openzen_smoke
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
  target_link_libraries(score_addon_openzen_smoke PRIVATE score_openzen ossia)
  target_compile_features(score_addon_openzen_smoke PRIVATE cxx_std_20)
endif()
