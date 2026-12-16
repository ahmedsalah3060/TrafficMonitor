cmake_minimum_required(VERSION 3.16)
project(trafficmonitor VERSION 1.86.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(TM_ENABLE_HARDENING "Enable ELF hardening compiler/linker flags" ON)
option(TM_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(TM_BUNDLE_RPATH "Embed private bundle RPATH for self-contained packaging" OFF)

add_library(tm_build_options INTERFACE)
target_compile_options(tm_build_options INTERFACE
    -Wall -Wextra -Wpedantic
)

add_library(tm_plugin_build_options INTERFACE)
target_compile_options(tm_plugin_build_options INTERFACE
    -Wall -Wextra -Wpedantic
    -fPIC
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
    target_compile_options(tm_plugin_build_options INTERFACE
        -fstack-protector-strong
        $<$<NOT:$<CONFIG:Debug>>:-D_FORTIFY_SOURCE=2>
    )
    target_link_options(tm_plugin_build_options INTERFACE
        -Wl,-z,relro
        -Wl,-z,now
    )
endif()

if(TM_ENABLE_SANITIZERS)
    target_compile_options(tm_build_options INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(tm_build_options INTERFACE -fsanitize=address,undefined)
    target_compile_options(tm_plugin_build_options INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(tm_plugin_build_options INTERFACE -fsanitize=address,undefined)
endif()

# Phase 1: Telemetry Library
add_library(tm_telemetry STATIC
    src/telemetry/net_monitor.cpp
    src/telemetry/net_details.cpp
    src/telemetry/process_net_monitor.cpp
    src/telemetry/sys_monitor.cpp
    src/telemetry/hwmon_monitor.cpp
)
target_include_directories(tm_telemetry PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(tm_telemetry PUBLIC tm_build_options ${CMAKE_DL_LIBS})

# Phase 2: Core Library (XDG Paths, Skins, Languages, History, URL Guard)
find_package(tinyxml2 CONFIG QUIET)
if(TARGET tinyxml2::tinyxml2)
    set(TM_TINYXML2_TARGET tinyxml2::tinyxml2)
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(TINYXML2 REQUIRED IMPORTED_TARGET tinyxml2)
    set(TM_TINYXML2_TARGET PkgConfig::TINYXML2)
endif()

add_library(tm_core STATIC
    src/core/paths.cpp
    src/core/skin_loader.cpp
    src/core/lang_loader.cpp
    src/core/history_store.cpp
    src/core/app_history_store.cpp
    src/core/url_guard.cpp
    src/core/app_config.cpp
    src/core/alert_engine.cpp
    src/core/plugin_manager.cpp
)
target_include_directories(tm_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_link_libraries(tm_core PUBLIC tm_build_options ${TM_TINYXML2_TARGET} ${CMAKE_DL_LIBS})

# Phase P5: Built-in Native Linux Plugins
include(GNUInstallDirs)
set(TM_PLUGIN_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/plugins")

function(tm_add_plugin target_name src_file)
    add_library(${target_name} SHARED ${src_file})
    target_include_directories(${target_name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_link_libraries(${target_name} PRIVATE tm_plugin_build_options)
    set_target_properties(${target_name} PROPERTIES
        LIBRARY_OUTPUT_DIRECTORY "${TM_PLUGIN_OUTPUT_DIR}"
        CXX_VISIBILITY_PRESET hidden
    )
    install(TARGETS ${target_name}
            LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}/trafficmonitor/plugins)
endfunction()

tm_add_plugin(tm_plugin_battery plugins/battery/battery_plugin.cpp)
tm_add_plugin(tm_plugin_local_ip plugins/local_ip/local_ip_plugin.cpp)
tm_add_plugin(tm_plugin_demo plugins/demo/demo_plugin.cpp)

install(FILES include/tm_plugin_api.h
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/trafficmonitor)
install(DIRECTORY applets
        DESTINATION ${CMAKE_INSTALL_DATADIR}/trafficmonitor
        USE_SOURCE_PERMISSIONS)

# Phase 3: Qt 6 Desktop Application + Platform Integration
option(TM_BUILD_UI "Build Qt 6 desktop application" ON)
if(TM_BUILD_UI)
    set(CMAKE_AUTOMOC ON)
    find_package(Qt6 REQUIRED COMPONENTS Widgets DBus Network)
    find_package(X11 REQUIRED)

    add_library(tm_platform STATIC
        src/platform/fullscreen_detector.cpp
        src/platform/hotkey_manager.cpp
        src/platform/dbus_service.cpp
        src/platform/xfce_panel_helper.cpp
        src/core/update_checker.cpp
    )
    target_include_directories(tm_platform PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(tm_platform PUBLIC
        tm_core
        Qt6::Core
        Qt6::DBus
        Qt6::Network
        X11::X11
        tm_build_options
    )

    add_executable(trafficmonitor
        src/ui/autostart.cpp
        src/ui/floating_window.cpp
        src/ui/taskbar_window.cpp
        src/ui/skin_dialog.cpp
        src/ui/icon_select_dialog.cpp
        src/ui/options_dialog.cpp
        src/ui/connection_details_dialog.cpp
        src/ui/process_traffic_dialog.cpp
        src/ui/history_dialog.cpp
        src/ui/tray_controller.cpp
        src/ui/main.cpp
    )
    target_include_directories(trafficmonitor PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(trafficmonitor PRIVATE
        tm_telemetry
        tm_core
        tm_platform
        Qt6::Widgets
        Qt6::DBus
        Qt6::Network
        tm_build_options
    )
    if(TM_BUNDLE_RPATH)
        set_target_properties(trafficmonitor PROPERTIES
            INSTALL_RPATH "\$ORIGIN/../lib"
            BUILD_WITH_INSTALL_RPATH TRUE
        )
        target_link_options(trafficmonitor PRIVATE "-Wl,--disable-new-dtags")
    endif()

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

    if(TM_BUILD_UI)
        add_executable(test_platform tests/test_platform.cpp)
        target_link_libraries(test_platform PRIVATE tm_platform tm_build_options)
        add_test(NAME platform_unit_tests COMMAND test_platform)
    endif()

    add_library(tm_plugin_bad_abi SHARED tests/bad_abi_plugin.cpp)
    target_link_libraries(tm_plugin_bad_abi PRIVATE tm_plugin_build_options)
    set_target_properties(tm_plugin_bad_abi PROPERTIES
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/bad_plugins"
    )

    add_executable(test_plugins tests/test_plugins.cpp)
    target_compile_definitions(test_plugins PRIVATE
        TM_PLUGIN_BUILD_DIR="${TM_PLUGIN_OUTPUT_DIR}"
        TM_BAD_PLUGIN_PATH="$<TARGET_FILE:tm_plugin_bad_abi>"
    )
    target_link_libraries(test_plugins PRIVATE tm_core tm_build_options)
    add_dependencies(test_plugins tm_plugin_battery tm_plugin_local_ip tm_plugin_demo tm_plugin_bad_abi)
    add_test(NAME plugin_unit_tests COMMAND test_plugins)
endif()
