cmake_minimum_required(VERSION 3.24)
project(Atoll VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# Explicitly ensure _reference/ is never scanned or included
set(ATOLL_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src")
set(ATOLL_QML_DIR "${CMAKE_CURRENT_SOURCE_DIR}/qml")

find_package(Qt6 REQUIRED COMPONENTS
    Core
    Gui
    Quick
    QuickControls2
    QuickLayouts
    Network
    Svg
    Concurrent
    Sql
    Widgets
)

if(UNIX AND NOT APPLE)
    find_package(Qt6 REQUIRED COMPONENTS DBus)
    find_package(LayerShellQt QUIET)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(X11 QUIET x11)
        pkg_check_modules(XFIXES QUIET xfixes)
        pkg_check_modules(OPENSSL QUIET openssl)
    endif()
endif()

qt_standard_project_setup(REQUIRES 6.5)
if(COMMAND qt_policy)
    qt_policy(SET QTP0004 NEW)
endif()

set(ATOLL_CORE_SOURCES
    src/main.cpp
    src/core/SettingsManager.h
    src/core/SettingsManager.cpp
    src/core/ThemeManager.h
    src/core/ThemeManager.cpp
    src/core/SecurityVault.h
    src/core/SecurityVault.cpp
    src/core/AppController.h
    src/core/AppController.cpp
    src/platform/IPlatformWindow.h
    src/platform/IFullscreenDetector.h
    src/platform/IGlobalShortcuts.h
    src/platform/ISystemStatsProvider.h
    src/platform/IMediaProvider.h
    src/platform/IDeviceBatteryProvider.h
    src/platform/INotificationListener.h
    src/modules/SystemMonitorModule.h
    src/modules/SystemMonitorModule.cpp
    src/modules/ClipboardShelfModule.h
    src/modules/ClipboardShelfModule.cpp
    src/modules/PlannerModule.h
    src/modules/PlannerModule.cpp
    src/modules/WeatherModule.h
    src/modules/WeatherModule.cpp
    src/modules/MediaModule.h
    src/modules/MediaModule.cpp
    src/modules/DeviceBatteriesModule.h
    src/modules/DeviceBatteriesModule.cpp
    src/modules/AiUsageModule.h
    src/modules/AiUsageModule.cpp
    src/modules/NoticesAgentsModule.h
    src/modules/NoticesAgentsModule.cpp
)

set(ATOLL_PLATFORM_SOURCES)
if(WIN32)
    list(APPEND ATOLL_PLATFORM_SOURCES
        packaging/windows/atoll.rc
        src/platform/windows/WinPlatformWindow.h
        src/platform/windows/WinPlatformWindow.cpp
        src/platform/windows/WinFullscreenDetector.h
        src/platform/windows/WinFullscreenDetector.cpp
        src/platform/windows/WinGlobalShortcuts.h
        src/platform/windows/WinGlobalShortcuts.cpp
        src/platform/windows/WinSystemStatsProvider.h
        src/platform/windows/WinSystemStatsProvider.cpp
        src/platform/windows/SmtcMediaProvider.h
        src/platform/windows/SmtcMediaProvider.cpp
        src/platform/windows/WinDeviceBatteryProvider.h
        src/platform/windows/WinDeviceBatteryProvider.cpp
        src/platform/windows/WinNotificationListener.h
        src/platform/windows/WinNotificationListener.cpp
    )
elseif(UNIX AND NOT APPLE)
    list(APPEND ATOLL_PLATFORM_SOURCES
        src/platform/linux/LinuxPlatformWindow.h
        src/platform/linux/LinuxPlatformWindow.cpp
        src/platform/linux/LinuxFullscreenDetector.h
        src/platform/linux/LinuxFullscreenDetector.cpp
        src/platform/linux/LinuxGlobalShortcuts.h
        src/platform/linux/LinuxGlobalShortcuts.cpp
        src/platform/linux/LinuxSystemStatsProvider.h
        src/platform/linux/LinuxSystemStatsProvider.cpp
        src/platform/linux/MprisMediaProvider.h
        src/platform/linux/MprisMediaProvider.cpp
        src/platform/linux/LinuxDeviceBatteryProvider.h
        src/platform/linux/LinuxDeviceBatteryProvider.cpp
        src/platform/linux/LinuxNotificationListener.h
        src/platform/linux/LinuxNotificationListener.cpp
    )
endif()

qt_add_executable(atoll
    ${ATOLL_CORE_SOURCES}
    ${ATOLL_PLATFORM_SOURCES}
)

qt_add_qml_module(atoll
    URI Atoll
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    QML_FILES
        qml/Main.qml
        qml/components/AtollIcon.qml
        qml/components/Sparkline.qml
        qml/components/ConcentricRing.qml
        qml/components/SevenSegmentClock.qml
        qml/components/CollapsedIsland.qml
        qml/components/ExpandedPanel.qml
        qml/pages/AiUsagePage.qml
        qml/pages/MediaPage.qml
        qml/pages/SystemMonitorPage.qml
        qml/pages/DeviceBatteriesPage.qml
        qml/pages/ClipboardShelfPage.qml
        qml/pages/NoticesAgentsPage.qml
        qml/pages/PlannerPage.qml
        qml/pages/WeatherPage.qml
        qml/pages/SettingsPage.qml
)

target_include_directories(atoll PRIVATE "${ATOLL_SRC_DIR}")

target_link_libraries(atoll PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::QuickLayouts
    Qt6::Network
    Qt6::Svg
    Qt6::Concurrent
    Qt6::Sql
    Qt6::Widgets
)

if(UNIX AND NOT APPLE)
    target_link_libraries(atoll PRIVATE Qt6::DBus)
    if(LayerShellQt_FOUND)
        message(STATUS "Atoll: LayerShellQt found - enabling Wayland layer-shell anchoring")
        target_link_libraries(atoll PRIVATE LayerShellQt::Interface)
        target_compile_definitions(atoll PRIVATE ATOLL_HAS_LAYERSHELLQT=1)
    else()
        message(STATUS "Atoll: LayerShellQt not found - using standard Qt Wayland fallback")
    endif()
    if(X11_FOUND)
        target_include_directories(atoll PRIVATE ${X11_INCLUDE_DIRS})
        target_link_libraries(atoll PRIVATE ${X11_LIBRARIES})
        target_compile_definitions(atoll PRIVATE ATOLL_HAS_X11=1)
    endif()
    if(XFIXES_FOUND)
        target_include_directories(atoll PRIVATE ${XFIXES_INCLUDE_DIRS})
        target_link_libraries(atoll PRIVATE ${XFIXES_LIBRARIES})
        target_compile_definitions(atoll PRIVATE ATOLL_HAS_XFIXES=1)
    endif()
    if(OPENSSL_FOUND)
        target_include_directories(atoll PRIVATE ${OPENSSL_INCLUDE_DIRS})
        target_link_libraries(atoll PRIVATE ${OPENSSL_LIBRARIES})
        target_compile_definitions(atoll PRIVATE ATOLL_HAS_OPENSSL=1)
    endif()
elseif(WIN32)
    target_compile_definitions(atoll PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(atoll PRIVATE
        user32 shell32 crypt32 advapi32 dwmapi psapi pdh iphlpapi setupapi hid xinput ws2_32
    )
    set_target_properties(atoll PROPERTIES WIN32_EXECUTABLE TRUE)
endif()

if(MSVC)
    target_compile_options(atoll PRIVATE /W4 /permissive-)
else()
    target_compile_options(atoll PRIVATE -Wall -Wextra -Wpedantic)
endif()

include(GNUInstallDirs)
install(TARGETS atoll
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
if(UNIX AND NOT APPLE)
    install(FILES packaging/atoll.desktop
        DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/applications
    )
    install(FILES packaging/atoll.desktop
        DESTINATION ${CMAKE_INSTALL_FULL_SYSCONFDIR}/xdg/autostart
    )
    install(FILES assets/atoll.svg
        DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/scalable/apps
    )
    install(FILES LICENSE THIRD_PARTY_NOTICES.md
        DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/licenses/atoll
    )
endif()

option(ATOLL_BUILD_TESTS "Build Atoll unit tests" ON)
if(ATOLL_BUILD_TESTS)
    find_package(Qt6 QUIET COMPONENTS Test)
    if(Qt6Test_FOUND)
        enable_testing()
        qt_add_executable(test_autostart
            tests/test_autostart.cpp
            src/core/SettingsManager.h
            src/core/SettingsManager.cpp
        )
        target_include_directories(test_autostart PRIVATE "${ATOLL_SRC_DIR}")
        target_link_libraries(test_autostart PRIVATE Qt6::Core Qt6::Test)
        add_test(NAME autostart COMMAND test_autostart)
    endif()
endif()
