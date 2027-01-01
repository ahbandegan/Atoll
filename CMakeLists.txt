cmake_minimum_required(VERSION 3.24)
project(Atoll VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# Explicitly ensure _reference/ is never scanned or included
set(ATOLL_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src")
set(ATOLL_QML_DIR "${CMAKE_CURRENT_SOURCE_DIR}/qml")

option(ATOLL_ENABLE_MULTIMEDIA "Enable built-in Local Music player and Ambient Soundscape via Qt6::Multimedia" ON)
option(ATOLL_ENABLE_LAYERSHELLQT "Enable native Wayland layer-shell anchoring via LayerShellQt" ON)

find_package(Qt6 REQUIRED COMPONENTS
    Core
    Gui
    Quick
    QuickControls2
    QuickLayouts
    Network
    Concurrent
    Sql
    Widgets
)
if(ATOLL_ENABLE_MULTIMEDIA)
    find_package(Qt6 QUIET COMPONENTS Multimedia)
endif()

if(UNIX AND NOT APPLE)
    find_package(Qt6 REQUIRED COMPONENTS DBus)
    if(ATOLL_ENABLE_LAYERSHELLQT)
        find_package(LayerShellQt QUIET)
    endif()
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(X11 QUIET x11)
        pkg_check_modules(XFIXES QUIET xfixes)
        pkg_check_modules(LIBCRYPTO QUIET libcrypto)
        if(NOT LIBCRYPTO_FOUND)
            pkg_check_modules(LIBCRYPTO QUIET openssl)
        endif()
    endif()
endif()

qt_standard_project_setup(REQUIRES 6.5)
if(COMMAND qt_policy)
    qt_policy(SET QTP0004 NEW)
endif()

set(ATOLL_CORE_SOURCES
    src/main.cpp
    assets/resources.qrc
    src/core/SettingsManager.h
    src/core/SettingsManager.cpp
    src/core/LocalizationManager.h
    src/core/LocalizationManager.cpp
    src/core/SolarCalendar.h
    src/core/SolarCalendar.cpp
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
    src/modules/LocalMusicModule.h
    src/modules/LocalMusicModule.cpp
    src/modules/MediaModule.h
    src/modules/MediaModule.cpp
    src/modules/DeviceBatteriesModule.h
    src/modules/DeviceBatteriesModule.cpp
    src/modules/AiUsageModule.h
    src/modules/AiUsageModule.cpp
    src/modules/NoticesAgentsModule.h
    src/modules/NoticesAgentsModule.cpp
    src/modules/SolarExtrasModule.h
    src/modules/SolarExtrasModule.cpp
    src/modules/FocusToolsModule.h
    src/modules/FocusToolsModule.cpp
    src/modules/TranslateModule.h
    src/modules/TranslateModule.cpp
    src/atena/core/TextDirectionHelper.h
    src/atena/core/TextDirectionHelper.cpp
    src/atena/core/StreamParser.h
    src/atena/core/StreamParser.cpp
    src/atena/core/MarkdownParser.h
    src/atena/core/MarkdownParser.cpp
    src/atena/core/AttachmentManager.h
    src/atena/core/AttachmentManager.cpp
    src/atena/core/OllamaClient.h
    src/atena/core/OllamaClient.cpp
    src/atena/data/DatabaseManager.h
    src/atena/data/DatabaseManager.cpp
    src/atena/models/ConversationListModel.h
    src/atena/models/ConversationListModel.cpp
    src/atena/models/MessageListModel.h
    src/atena/models/MessageListModel.cpp
    src/atena/AtenaController.h
    src/atena/AtenaController.cpp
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
        qml/components/AtollSlider.qml
        qml/components/RoundedCover.qml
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
        qml/pages/FocusToolsPage.qml
        qml/pages/TranslatePage.qml
        qml/pages/AtenaPage.qml
        qml/pages/SettingsPage.qml
        qml/components/atena/AtenaAttachmentChip.qml
        qml/components/atena/AtenaCodeBlock.qml
        qml/components/atena/AtenaThinkingAccordion.qml
        qml/components/atena/AtenaMessageBubble.qml
        qml/components/atena/AtenaComposer.qml
        qml/components/atena/AtenaSidebar.qml
        qml/components/atena/AtenaSettingsPanel.qml
)

target_include_directories(atoll PRIVATE "${ATOLL_SRC_DIR}")

target_link_libraries(atoll PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::QuickLayouts
    Qt6::Network
    Qt6::Concurrent
    Qt6::Sql
    Qt6::Widgets
)

if(ATOLL_ENABLE_MULTIMEDIA AND Qt6Multimedia_FOUND)
    message(STATUS "Atoll: Qt6::Multimedia found - enabling built-in Local Music player & Ambient Soundscape")
    target_link_libraries(atoll PRIVATE Qt6::Multimedia)
    target_compile_definitions(atoll PRIVATE ATOLL_HAS_MULTIMEDIA=1)
else()
    message(STATUS "Atoll: Qt6::Multimedia disabled or not found - Local Music audio backend disabled")
endif()

if(UNIX AND NOT APPLE)
    target_link_libraries(atoll PRIVATE Qt6::DBus)
    if(ATOLL_ENABLE_LAYERSHELLQT AND LayerShellQt_FOUND)
        message(STATUS "Atoll: LayerShellQt found - enabling Wayland layer-shell anchoring")
        target_link_libraries(atoll PRIVATE LayerShellQt::Interface)
        target_compile_definitions(atoll PRIVATE ATOLL_HAS_LAYERSHELLQT=1)
    else()
        message(STATUS "Atoll: LayerShellQt disabled or not found - using standard Qt Wayland fallback")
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
    if(LIBCRYPTO_FOUND)
        target_include_directories(atoll PRIVATE ${LIBCRYPTO_INCLUDE_DIRS})
        target_link_libraries(atoll PRIVATE ${LIBCRYPTO_LIBRARIES})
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
    target_compile_options(atoll PRIVATE /W4 /permissive- $<$<CONFIG:Release>:/Gw>)
    target_link_options(atoll PRIVATE $<$<CONFIG:Release>:/OPT:REF /OPT:ICF>)
else()
    set_target_properties(atoll PROPERTIES
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON
    )
    target_compile_options(atoll PRIVATE
        -Wall -Wextra -Wpedantic
        $<$<CONFIG:Release>:-ffunction-sections -fdata-sections>
    )
    target_link_options(atoll PRIVATE
        LINKER:--as-needed
        $<$<CONFIG:Release>:LINKER:--gc-sections>
    )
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
        target_link_libraries(test_autostart PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Test)
        add_test(NAME autostart COMMAND test_autostart)

        qt_add_executable(test_solar_i18n
            tests/test_solar_i18n.cpp
            src/core/SettingsManager.h
            src/core/SettingsManager.cpp
            src/core/LocalizationManager.h
            src/core/LocalizationManager.cpp
            src/core/SolarCalendar.h
            src/core/SolarCalendar.cpp
            src/core/AppController.h
            src/core/AppController.cpp
            src/platform/IFullscreenDetector.h
            src/modules/FocusToolsModule.h
            src/modules/FocusToolsModule.cpp
        )
        target_include_directories(test_solar_i18n PRIVATE "${ATOLL_SRC_DIR}")
        target_link_libraries(test_solar_i18n PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Test)
        if(ATOLL_ENABLE_MULTIMEDIA AND Qt6Multimedia_FOUND)
            target_link_libraries(test_solar_i18n PRIVATE Qt6::Multimedia)
            target_compile_definitions(test_solar_i18n PRIVATE ATOLL_HAS_MULTIMEDIA=1)
        endif()
        add_test(NAME solar_i18n COMMAND test_solar_i18n)

        qt_add_executable(test_atena
            tests/test_atena.cpp
            src/atena/core/TextDirectionHelper.h
            src/atena/core/TextDirectionHelper.cpp
            src/atena/core/StreamParser.h
            src/atena/core/StreamParser.cpp
            src/atena/core/MarkdownParser.h
            src/atena/core/MarkdownParser.cpp
            src/atena/core/AttachmentManager.h
            src/atena/core/AttachmentManager.cpp
            src/atena/core/OllamaClient.h
            src/atena/core/OllamaClient.cpp
            src/atena/data/DatabaseManager.h
            src/atena/data/DatabaseManager.cpp
            src/atena/models/ConversationListModel.h
            src/atena/models/ConversationListModel.cpp
            src/atena/models/MessageListModel.h
            src/atena/models/MessageListModel.cpp
            src/atena/AtenaController.h
            src/atena/AtenaController.cpp
            src/core/SettingsManager.h
            src/core/SettingsManager.cpp
            src/core/LocalizationManager.h
            src/core/LocalizationManager.cpp
            src/core/SolarCalendar.h
            src/core/SolarCalendar.cpp
            src/core/AppController.h
            src/core/AppController.cpp
            src/platform/IFullscreenDetector.h
        )
        target_include_directories(test_atena PRIVATE "${ATOLL_SRC_DIR}")
        target_link_libraries(test_atena PRIVATE Qt6::Core Qt6::Gui Qt6::Network Qt6::Sql Qt6::Widgets Qt6::Test)
        add_test(NAME atena COMMAND test_atena)
    endif()
endif()
