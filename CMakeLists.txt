cmake_minimum_required(VERSION 3.21)

project(GPSGen VERSION 1.0.2 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    # The signal generator must run faster than real time: never default to Debug.
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2)
qt_standard_project_setup()
include(GNUInstallDirs)

# Android-specific deployment paths may use generator expressions (Qt 6.6+).
if(QT_KNOWN_POLICY_QTP0002)
    qt_policy(SET QTP0002 NEW)
endif()

option(GPSGEN_BUILD_TESTS "Build the command-line test tools" ON)

# ---------------------------------------------------------------------------
# Signal core (no Qt): gps-sdr-sim port, RINEX reader, motion model
add_library(gpsgen_core STATIC
    src/gnss/GpsCore.cpp
    src/gnss/GpsCore.h
    src/gnss/GpsSimulator.cpp
    src/gnss/GpsSimulator.h
    src/gnss/EphemerisStore.cpp
    src/gnss/EphemerisStore.h
    src/gnss/RinexNav.cpp
    src/gnss/RinexNav.h
    src/gnss/MotionModel.cpp
    src/gnss/MotionModel.h
    src/gnss/Gzip.cpp
    src/gnss/Gzip.h
    third_party/tinf/tinflate.c
    third_party/tinf/tinfgzip.c
    third_party/tinf/crc32.c
)
target_include_directories(gpsgen_core PUBLIC src/gnss third_party/tinf)
set_target_properties(gpsgen_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    target_compile_options(gpsgen_core PRIVATE /O2 /fp:precise)
    target_compile_definitions(gpsgen_core PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
    # -O3 for the per-sample loop; no -ffast-math (keeps bit-exact output)
    target_compile_options(gpsgen_core PRIVATE $<$<CONFIG:Release,RelWithDebInfo>:-O3>)
endif()

# ---------------------------------------------------------------------------
# Application
qt_add_executable(gpsgen
    src/main.cpp
    src/app/AppController.cpp
    src/app/AppController.h
    src/app/LogModel.cpp
    src/app/LogModel.h
    src/app/SatelliteModel.cpp
    src/app/SatelliteModel.h
    src/app/TileNetworkFactory.cpp
    src/app/TileNetworkFactory.h
    src/app/WaypointModel.cpp
    src/app/WaypointModel.h
    src/engine/GpsTime.cpp
    src/engine/GpsTime.h
    src/engine/SignalGenerator.cpp
    src/engine/SignalGenerator.h
    src/engine/TxWorker.cpp
    src/engine/TxWorker.h
    src/hackrf/HackRfApi.cpp
    src/hackrf/HackRfApi.h
    src/hackrf/RingBuffer.h
    src/net/EphemerisManager.cpp
    src/net/EphemerisManager.h
)

set(GPSGEN_QML_FILES
    qml/GPSGenUi/Main.qml
    qml/GPSGenUi/AboutDialog.qml
    qml/GPSGenUi/AmpDialog.qml
    qml/GPSGenUi/AppHeader.qml
    qml/GPSGenUi/ControlPanel.qml
    qml/GPSGenUi/DotsButton.qml
    qml/GPSGenUi/EphemerisChip.qml
    qml/GPSGenUi/LiveStatus.qml
    qml/GPSGenUi/LogPage.qml
    qml/GPSGenUi/MapButton.qml
    qml/GPSGenUi/MapPanel.qml
    qml/GPSGenUi/NumberField.qml
    qml/GPSGenUi/OutputPage.qml
    qml/GPSGenUi/PositionPin.qml
    qml/GPSGenUi/ReceiverMarker.qml
    qml/GPSGenUi/RouteScenario.qml
    qml/GPSGenUi/SatelliteRow.qml
    qml/GPSGenUi/SatellitesPage.qml
    qml/GPSGenUi/ScenarioPage.qml
    qml/GPSGenUi/Section.qml
    qml/GPSGenUi/SlippyMap.qml
    qml/GPSGenUi/StartTimeSection.qml
    qml/GPSGenUi/StaticScenario.qml
    qml/GPSGenUi/TargetMarker.qml
    qml/GPSGenUi/WaypointMarker.qml
    qml/GPSGenUi/WaypointRow.qml
)
foreach(qml_file IN LISTS GPSGEN_QML_FILES)
    get_filename_component(qml_name ${qml_file} NAME)
    set_source_files_properties(${qml_file} PROPERTIES QT_RESOURCE_ALIAS ${qml_name})
endforeach()

qt_add_qml_module(gpsgen
    URI GPSGenUi
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    QML_FILES ${GPSGEN_QML_FILES}
)

qt_add_resources(gpsgen "icons"
    PREFIX /
    BASE resources
    FILES
        resources/icons/gpsgen.svg
        resources/icons/gpsgen-256.png
)

target_compile_definitions(gpsgen PRIVATE GPSGEN_VERSION="${PROJECT_VERSION}")
target_link_libraries(gpsgen PRIVATE
    gpsgen_core
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
)

if(WIN32)
    target_sources(gpsgen PRIVATE packaging/windows/gpsgen.rc)
    set_target_properties(gpsgen PROPERTIES WIN32_EXECUTABLE ON)
endif()

if(ANDROID)
    target_sources(gpsgen PRIVATE src/android/AndroidUsb.cpp src/android/AndroidUsb.h)
    set_property(TARGET gpsgen APPEND PROPERTY QT_ANDROID_PACKAGE_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/android)
    set_target_properties(gpsgen PROPERTIES
        QT_ANDROID_PACKAGE_NAME org.gpsgen.app
        QT_ANDROID_APP_NAME GPSGen
        QT_ANDROID_MIN_SDK_VERSION 24
        QT_ANDROID_TARGET_SDK_VERSION 34
        QT_ANDROID_VERSION_NAME ${PROJECT_VERSION}
        QT_ANDROID_VERSION_CODE 1)
    # libusb + patched libhackrf built by packaging/android/build_android.sh
    if(GPSGEN_ANDROID_LIBS_DIR)
        set_property(TARGET gpsgen APPEND PROPERTY QT_ANDROID_EXTRA_LIBS
            ${GPSGEN_ANDROID_LIBS_DIR}/libusb1.0.so
            ${GPSGEN_ANDROID_LIBS_DIR}/libhackrf.so)
    endif()
    # OpenSSL for HTTPS (ephemerides and map tiles), from KDAB android_openssl
    if(GPSGEN_ANDROID_OPENSSL)
        include(${GPSGEN_ANDROID_OPENSSL}/android_openssl.cmake)
        add_android_openssl_libraries(gpsgen)
    endif()
endif()

install(TARGETS gpsgen
    BUNDLE DESTINATION .
    # On Android a Qt "executable" is a shared library (loaded by the Java
    # activity), so a LIBRARY destination is required there.
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# ---------------------------------------------------------------------------
# Test tools
if(GPSGEN_BUILD_TESTS AND NOT ANDROID)
    add_executable(sim_compare tests/sim_compare.cpp)
    target_link_libraries(sim_compare PRIVATE gpsgen_core)
    add_executable(rinex_test tests/rinex_test.cpp)
    target_link_libraries(rinex_test PRIVATE gpsgen_core)
    add_executable(motion_test tests/motion_test.cpp)
    target_link_libraries(motion_test PRIVATE gpsgen_core)
    if(UNIX AND NOT APPLE)
        find_package(Threads REQUIRED)
        add_library(mock_hackrf SHARED tests/mock_hackrf/mock_hackrf.cpp)
        set_target_properties(mock_hackrf PROPERTIES OUTPUT_NAME hackrf_mock)
        target_link_libraries(mock_hackrf PRIVATE Threads::Threads)
    endif()
endif()
