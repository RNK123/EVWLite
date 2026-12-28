cmake_minimum_required(VERSION 3.22)
project(EVWLite VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network Concurrent WebEngineCore WebEngineWidgets)

set(EVWLITE_VERSION "1.0.0" CACHE STRING "Application display version")
set(EVWLITE_MARCH "native" CACHE STRING "Target CPU architecture for -march")
set(EVWLITE_TUNE "native" CACHE STRING "Target CPU tuning for -mtune")
option(EVWLITE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

add_compile_options(-Wall -Wextra -Wpedantic -Wno-unused-parameter)
if(EVWLITE_SANITIZERS)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -g1)
    add_link_options(-fsanitize=address,undefined)
endif()
add_compile_options(
    $<$<CONFIG:Release>:-O3>
    $<$<CONFIG:Release>:-march=${EVWLITE_MARCH}>
    $<$<CONFIG:Release>:-mtune=${EVWLITE_TUNE}>
    $<$<CONFIG:Release>:-flto=auto>
    $<$<CONFIG:Release>:-fno-plt>
    $<$<CONFIG:Release>:-fomit-frame-pointer>
    $<$<CONFIG:Release>:-ffunction-sections>
    $<$<CONFIG:Release>:-fdata-sections>
    $<$<CONFIG:Release>:-fvisibility=hidden>
    $<$<CONFIG:Release>:-fvisibility-inlines-hidden>
)
add_compile_definitions($<$<CONFIG:Release>:QT_NO_DEBUG_OUTPUT>)
add_link_options(
    $<$<CONFIG:Release>:-flto=auto>
    $<$<CONFIG:Release>:-Wl,--as-needed,-O1,--gc-sections,--strip-all>
)

add_library(evwlite_core STATIC
    src/data/EvwParsers.cpp
    src/data/EvwHomeHeroParser.cpp
    src/data/CacheStore.cpp
    src/data/EvwRepository.cpp
    src/data/AppUpdater.cpp
    src/data/MatchMetadata.cpp
    src/util/DiagnosticLogger.cpp
)
target_include_directories(evwlite_core PUBLIC src)
target_link_libraries(evwlite_core PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Concurrent
)

add_executable(evwlite
    src/main.cpp
    src/web/EvwWebProfile.cpp
    src/ui/LivePortalView.cpp
    src/ui/LivePortalBridge.cpp
    src/ui/PlayerControlBar.cpp
    src/ui/PortalCatalogWidget.cpp
    src/ui/EventNativeWidget.cpp
    src/ui/EventsView.cpp
    src/ui/RankingsView.cpp
    src/ui/ResultsView.cpp
    src/ui/AccountView.cpp
    src/ui/MatchDetailModal.cpp
    src/ui/MainWindow.cpp
    packaging/icons.qrc
)
target_include_directories(evwlite PRIVATE src)
target_compile_definitions(evwlite PRIVATE EVWLITE_APP_VERSION="${EVWLITE_VERSION}")
target_link_libraries(evwlite PRIVATE
    evwlite_core
    Qt6::Widgets
    Qt6::WebEngineCore
    Qt6::WebEngineWidgets
)

include(GNUInstallDirs)
install(TARGETS evwlite RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES packaging/evwlite.desktop DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/applications)
install(FILES packaging/evwlite.svg DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/scalable/apps)
install(FILES packaging/evwlite.png DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/256x256/apps)

enable_testing()
add_executable(evwlite_tests
    tests/test_parsers.cpp
)
target_include_directories(evwlite_tests PRIVATE src)
target_link_libraries(evwlite_tests PRIVATE evwlite_core)
add_test(NAME EvwLiteParsersAndCacheTest COMMAND evwlite_tests)

add_executable(evwlite_tracker_tests
    tests/test_tracker_filter.cpp
)
target_include_directories(evwlite_tracker_tests PRIVATE src)
target_link_libraries(evwlite_tracker_tests PRIVATE evwlite_core)
add_test(NAME EvwLiteTrackerFilterTest COMMAND evwlite_tracker_tests)

add_executable(evwlite_portal_bridge_tests
    tests/test_portal_bridge.cpp
)
target_include_directories(evwlite_portal_bridge_tests PRIVATE src)
target_link_libraries(evwlite_portal_bridge_tests PRIVATE evwlite_core Qt6::Widgets)
add_test(NAME EvwLitePortalBridgeAndFormattersTest COMMAND evwlite_portal_bridge_tests)

add_executable(evwlite_diagnostics_tests
    tests/test_diagnostics.cpp
)
target_include_directories(evwlite_diagnostics_tests PRIVATE src)
target_link_libraries(evwlite_diagnostics_tests PRIVATE evwlite_core)
add_test(NAME EvwLiteDiagnosticLoggerTest COMMAND evwlite_diagnostics_tests)

add_executable(evwlite_updater_tests
    tests/test_updater.cpp
)
target_include_directories(evwlite_updater_tests PRIVATE src)
target_link_libraries(evwlite_updater_tests PRIVATE evwlite_core)
add_test(NAME EvwLiteUpdaterTest COMMAND evwlite_updater_tests)

add_executable(evwlite_discovery_tests
    tests/test_discovery_and_metadata.cpp
)
target_include_directories(evwlite_discovery_tests PRIVATE src)
target_link_libraries(evwlite_discovery_tests PRIVATE evwlite_core)
add_test(NAME EvwLiteDiscoveryAndMetadataTest COMMAND evwlite_discovery_tests)

add_executable(evwlite_ui_stress_tests
    tests/test_ui_stress.cpp
    src/ui/EventNativeWidget.cpp
    src/ui/MatchDetailModal.cpp
)
target_include_directories(evwlite_ui_stress_tests PRIVATE src)
target_link_libraries(evwlite_ui_stress_tests PRIVATE evwlite_core Qt6::Widgets)
add_test(NAME EvwLiteUiStressTest COMMAND evwlite_ui_stress_tests)
set_tests_properties(EvwLiteUiStressTest PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

set(EVWLITE_TEST_TARGETS
    evwlite_tests
    evwlite_tracker_tests
    evwlite_portal_bridge_tests
    evwlite_diagnostics_tests
    evwlite_updater_tests
    evwlite_discovery_tests
    evwlite_ui_stress_tests
)
add_custom_target(evwlite_all_tests DEPENDS ${EVWLITE_TEST_TARGETS})

if(EVWLITE_SANITIZERS)
    set(EVWLITE_CTEST_NAMES
        EvwLiteParsersAndCacheTest
        EvwLiteTrackerFilterTest
        EvwLitePortalBridgeAndFormattersTest
        EvwLiteDiagnosticLoggerTest
        EvwLiteUpdaterTest
        EvwLiteDiscoveryAndMetadataTest
        EvwLiteUiStressTest
    )
    # Clear host LD_PRELOAD wrappers (e.g. libwmclass_override.so) so libasan loads first.
    set_property(TEST ${EVWLITE_CTEST_NAMES} APPEND PROPERTY ENVIRONMENT_MODIFICATION "LD_PRELOAD=unset:")
endif()
