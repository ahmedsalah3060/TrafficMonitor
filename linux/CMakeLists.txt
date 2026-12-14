cmake_minimum_required(VERSION 3.16)
project(trafficmonitor VERSION 1.85.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(TM_ENABLE_HARDENING "Enable ELF hardening compiler/linker flags" ON)
option(TM_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

add_library(tm_build_options INTERFACE)
target_compile_options(tm_build_options INTERFACE
    -Wall -Wextra -Wpedantic
)

if(TM_ENABLE_HARDENING)
    target_compile_options(tm_build_options INTERFACE
        -fstack-protector-strong
        -fPIE
        $<$<NOT:$<CONFIG:Debug>>:-D_FORTIFY_SOURCE=2>
    )
    target_link_options(tm_build_options INTERFACE
        -pie
        -Wl,-z,relro
        -Wl,-z,now
    )
endif()

if(TM_ENABLE_SANITIZERS)
    target_compile_options(tm_build_options INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(tm_build_options INTERFACE -fsanitize=address,undefined)
endif()

# Phase 1: Telemetry Library
add_library(tm_telemetry STATIC
    src/telemetry/net_monitor.cpp
    src/telemetry/sys_monitor.cpp
    src/telemetry/hwmon_monitor.cpp
)
target_include_directories(tm_telemetry PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(tm_telemetry PUBLIC tm_build_options ${CMAKE_DL_LIBS})

# Phase 2: Core Library (XDG Paths, Skins, Languages, History, URL Guard)
find_package(tinyxml2 REQUIRED)

add_library(tm_core STATIC
    src/core/paths.cpp
    src/core/skin_loader.cpp
    src/core/lang_loader.cpp
    src/core/history_store.cpp
    src/core/url_guard.cpp
)
target_include_directories(tm_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(tm_core PUBLIC tm_build_options tinyxml2::tinyxml2)

# Phase 3: Qt 6 Desktop Application
option(TM_BUILD_UI "Build Qt 6 desktop application" ON)
if(TM_BUILD_UI)
    set(CMAKE_AUTOMOC ON)
    find_package(Qt6 REQUIRED COMPONENTS Widgets)

    add_executable(trafficmonitor
        src/ui/autostart.cpp
        src/ui/floating_window.cpp
        src/ui/tray_controller.cpp
        src/ui/main.cpp
    )
    target_include_directories(trafficmonitor PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(trafficmonitor PRIVATE
        tm_telemetry
        tm_core
        Qt6::Widgets
        tm_build_options
    )

    include(GNUInstallDirs)
    install(TARGETS trafficmonitor RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(FILES assets/trafficmonitor.desktop
            DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES assets/trafficmonitor.1
            DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)
    install(DIRECTORY assets/icons/hicolor
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons)

    get_filename_component(TM_ASSET_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../TrafficMonitor" ABSOLUTE)
    if(EXISTS "${TM_ASSET_ROOT}/skins")
        install(DIRECTORY "${TM_ASSET_ROOT}/skins"
                DESTINATION ${CMAKE_INSTALL_DATADIR}/trafficmonitor)
    endif()
    if(EXISTS "${TM_ASSET_ROOT}/language")
        install(DIRECTORY "${TM_ASSET_ROOT}/language"
                DESTINATION ${CMAKE_INSTALL_DATADIR}/trafficmonitor)
    endif()
endif()

# Testing
include(CTest)
if(BUILD_TESTING)
    add_executable(test_telemetry tests/test_telemetry.cpp)
    target_link_libraries(test_telemetry PRIVATE tm_telemetry tm_build_options)
    add_test(NAME telemetry_unit_tests COMMAND test_telemetry)

    get_filename_component(TM_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
    add_executable(test_core tests/test_core.cpp)
    target_compile_definitions(test_core PRIVATE TM_REPO_ROOT="${TM_REPO_ROOT}")
    target_link_libraries(test_core PRIVATE tm_core tm_build_options)
    add_test(NAME core_unit_tests COMMAND test_core)
endif()
