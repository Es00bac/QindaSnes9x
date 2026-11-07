cmake_minimum_required(VERSION 3.24)

# AGENT-NOTE: QindaSnes9x is a frontend directory for the upstream Snes9x
# source tree, the same way upstream's own gtk/ and qt/ frontends are. The
# Portage recipe unpacks the pristine upstream release and places this tree at
# <snes9x>/qindatk; development builds pass -DSNES9X_SOURCE_DIR instead (see
# tools/fetch-snes9x). No upstream file is copied into this repository.
#
# AGENT-NOTE: this version, the Portage ebuild version, and the git tag move
# together; the ebuild pins the commit it builds.
project(qqsnes9x VERSION 0.1.0 LANGUAGES C CXX)

include(GNUInstallDirs)

set(CMAKE_AUTOMOC ON)

# ---- Upstream Snes9x source tree --------------------------------------------
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../snes9x.h")
    set(_snes9x_default "${CMAKE_CURRENT_SOURCE_DIR}/..")
else()
    set(_snes9x_default "")
endif()
set(SNES9X_SOURCE_DIR "${_snes9x_default}" CACHE PATH
    "Upstream Snes9x source tree (the directory holding snes9x.h)")
if(NOT EXISTS "${SNES9X_SOURCE_DIR}/snes9x.h" OR NOT EXISTS "${SNES9X_SOURCE_DIR}/qt/src/Snes9xController.cpp")
    message(FATAL_ERROR "QindaSnes9x needs the upstream Snes9x 1.63 source tree. "
                        "Run tools/fetch-snes9x and pass -DSNES9X_SOURCE_DIR=<dir>, "
                        "or build from <snes9x>/qindatk.")
endif()
cmake_path(ABSOLUTE_PATH SNES9X_SOURCE_DIR NORMALIZE)

file(STRINGS "${SNES9X_SOURCE_DIR}/snes9x.h" _snes9x_version_line
     REGEX "^#define[ \t]+VERSION[ \t]+\"")
string(REGEX REPLACE ".*\"([^\"]+)\".*" "\\1" SNES9X_CORE_VERSION "${_snes9x_version_line}")
message(STATUS "Snes9x core ${SNES9X_CORE_VERSION} from ${SNES9X_SOURCE_DIR}")

find_package(Qt6 6.11 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 DBus)
find_package(Qt6GuiPrivate 6.11 REQUIRED)
find_package(Qt6CorePrivate 6.11 REQUIRED)
qt_standard_project_setup()

find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
pkg_check_modules(ZLIB REQUIRED IMPORTED_TARGET zlib)

# ---- Snes9x core (upstream sources, compiled unchanged) ---------------------
# The list mirrors upstream qt/CMakeLists.txt's SNES9X_CORE_SOURCES.
set(S ${SNES9X_SOURCE_DIR})
add_library(snes9x-core STATIC
    ${S}/fxinst.cpp ${S}/fxemu.cpp ${S}/fxdbg.cpp ${S}/c4.cpp ${S}/c4emu.cpp
    ${S}/apu/apu.cpp ${S}/apu/bapu/dsp/sdsp.cpp ${S}/apu/bapu/smp/smp.cpp
    ${S}/apu/bapu/smp/smp_state.cpp ${S}/msu1.cpp ${S}/dsp.cpp ${S}/dsp1.cpp
    ${S}/dsp2.cpp ${S}/dsp3.cpp ${S}/dsp4.cpp ${S}/spc7110.cpp ${S}/obc1.cpp
    ${S}/seta.cpp ${S}/seta010.cpp ${S}/seta011.cpp ${S}/seta018.cpp
    ${S}/controls.cpp ${S}/crosshairs.cpp ${S}/cpu.cpp ${S}/sa1.cpp
    ${S}/debug.cpp ${S}/sdd1.cpp ${S}/tile.cpp ${S}/tileimpl-n1x1.cpp
    ${S}/tileimpl-n2x1.cpp ${S}/tileimpl-h2x1.cpp ${S}/srtc.cpp ${S}/gfx.cpp
    ${S}/memmap.cpp ${S}/clip.cpp ${S}/ppu.cpp ${S}/dma.cpp ${S}/snes9x.cpp
    ${S}/globals.cpp ${S}/stream.cpp ${S}/conffile.cpp ${S}/bsx.cpp
    ${S}/snapshot.cpp ${S}/screenshot.cpp ${S}/movie.cpp ${S}/statemanager.cpp
    ${S}/sha256.cpp ${S}/bml.cpp ${S}/cpuops.cpp ${S}/cpuexec.cpp
    ${S}/sa1cpu.cpp ${S}/cheats.cpp ${S}/cheats2.cpp ${S}/sdd1emu.cpp
    ${S}/netplay.cpp ${S}/server.cpp ${S}/loadzip.cpp ${S}/fscompat.cpp
    # AGENT-NOTE: upstream's bundled minizip 1.x, not the system one. Gentoo's
    # virtual/minizip may be minizip-ng, whose compat unzip.h pulls in
    # zlib-ng.h and collides with the zlib.h snes9x includes (redefinition of
    # struct gzFile_s). The bundled copy builds against plain zlib only.
    ${S}/unzip/unzip.c ${S}/unzip/ioapi.c
)
set(SNES9X_DEFINES
    ZLIB UNZIP_SUPPORT HAVE_STDINT_H HAVE_STRINGS_H HAVE_MKSTEMP
    RIGHTSHIFT_IS_SAR ALLOW_CPU_OVERCLOCK SNES9X_QT)
# AGENT-GUARD: the upstream sources are C++17. Under C++20,
# std::filesystem::path::u8string() returns std::u8string and upstream's
# controller no longer compiles; keep both upstream targets at 17.
set_target_properties(snes9x-core PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
                                             CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_include_directories(snes9x-core PUBLIC ${S} ${S}/apu/bapu ${S}/unzip)
target_compile_definitions(snes9x-core PUBLIC ${SNES9X_DEFINES})
target_compile_options(snes9x-core PRIVATE -Wno-unused-parameter -Wno-unused-variable)
target_link_libraries(snes9x-core PUBLIC PkgConfig::ZLIB)

# ---- Upstream frontend glue (also compiled unchanged) -----------------------
# Snes9xController owns the S9x* port callbacks, EmuConfig/EmuBinding the
# shared snes9x-qt configuration and binding format, SDLInputManager the
# joystick devices, and the SDL sound driver the resampling audio ring.
add_library(snes9x-glue STATIC
    ${S}/qt/src/Snes9xController.cpp
    ${S}/qt/src/EmuConfig.cpp
    ${S}/qt/src/EmuBinding.cpp
    ${S}/qt/src/SDLInputManager.cpp
    ${S}/qt/src/SoftwareScalers.cpp
    ${S}/common/audio/s9x_sound_driver_sdl.cpp
)
set_target_properties(snes9x-glue PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
                                             CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_include_directories(snes9x-glue PUBLIC ${S}/qt/src ${S}/common/audio)
target_compile_options(snes9x-glue PRIVATE -Wno-unused-parameter -Wno-unused-variable)
target_link_libraries(snes9x-glue PUBLIC snes9x-core Qt6::Gui PkgConfig::SDL2)

# ---- QindaQt AppShell (owned by gui-wm/qindaqt-desktop) ---------------------
# The desktop ships these archives/headers without CMake package configs, so
# resolve them explicitly. libqindaqt_app_shell.so backs the installed
# QindaQt.AppShell QML module and lives in the module directory.
find_library(QINDAQT_APP_SHELL_LIB NAMES qindaqt_app_shell
    PATH_SUFFIXES qt6/qml/QindaQt/AppShell)
find_library(QINDAQT_MENU_EXPORT_LIB NAMES qindaqt_app_shell_menu_export)
find_library(QINDAQT_MENU_DBUSMENU_LIB NAMES qindaqt_global_menu_dbusmenu)
find_library(QINDAQT_MENU_REGISTRAR_LIB NAMES qindaqt_global_menu_registrar)
find_library(QINDAQT_MENU_EXPORTER_LIB NAMES qindaqt_global_menu_exporter)
find_library(QINDAQT_MENU_OWNERSHIP_LIB NAMES qindaqt_global_menu_ownership)
find_library(QINDAQT_MENU_PROTOCOL_LIB NAMES qindaqt_global_menu_protocol)
find_path(QINDAQT_APP_SHELL_INCLUDE_DIR qindaqt/app_shell/application_coordinator.h)
find_path(QINDAQT_MENU_EXPORT_INCLUDE_DIR qindaqt/app_shell/menu_export/first_party_composition.h)

foreach(dependency IN ITEMS
        QINDAQT_APP_SHELL_LIB QINDAQT_MENU_EXPORT_LIB QINDAQT_MENU_DBUSMENU_LIB
        QINDAQT_MENU_REGISTRAR_LIB QINDAQT_MENU_EXPORTER_LIB QINDAQT_MENU_OWNERSHIP_LIB
        QINDAQT_MENU_PROTOCOL_LIB QINDAQT_APP_SHELL_INCLUDE_DIR QINDAQT_MENU_EXPORT_INCLUDE_DIR)
    if(NOT ${dependency})
        message(FATAL_ERROR "QindaSnes9x requires the QindaQt desktop libraries (${dependency}). "
                            "Install gui-wm/qindaqt-desktop first.")
    endif()
endforeach()
cmake_path(GET QINDAQT_APP_SHELL_LIB PARENT_PATH QINDAQT_APP_SHELL_LIB_DIR)

# ---- The QindaTK frontend ---------------------------------------------------
qt_add_executable(qqsnes9x
    src/main.cpp
    src/app/action_catalog.cpp
    src/app/action_catalog.h
    src/emu/emu_worker.cpp
    src/emu/emu_worker.h
    src/emu/frame_mailbox.cpp
    src/emu/frame_mailbox.h
    src/emu/gamepad_bridge.cpp
    src/emu/gamepad_bridge.h
    src/emu/input_names.cpp
    src/emu/input_names.h
    src/emu/emu_settings.cpp
    src/emu/emu_settings.h
)
set_target_properties(qqsnes9x PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON
                                          CXX_EXTENSIONS OFF)

qt_add_qml_module(qqsnes9x
    URI QindaSnes9x
    VERSION 1.0
    # AGENT-GUARD: the engine resolves module QML from qrc via the default
    # /qt/qml import root. Without this prefix the installed binary fails
    # with "module QindaSnes9x contains no type Main" (QindaMPV precedent).
    RESOURCE_PREFIX /qt/qml
    QML_FILES
        qml/Main.qml
        qml/EmuMenuBar.qml
        qml/StartPanel.qml
        qml/OsdLayer.qml
        qml/SettingsDialog.qml
        qml/SettingsGeneralPage.qml
        qml/SettingsDisplayPage.qml
        qml/SettingsSoundPage.qml
        qml/SettingsEmulationPage.qml
        qml/SettingsFoldersPage.qml
        qml/ControlsPage.qml
        qml/BindingRow.qml
        qml/CheatsDialog.qml
        qml/SettingChoice.qml
        qml/SettingSwitch.qml
    SOURCES
        src/emu/emu_session.cpp
        src/emu/emu_session.h
        src/emu/snes_screen.cpp
        src/emu/snes_screen.h
)

target_include_directories(qqsnes9x PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    # The generated QML type registration includes QML_ELEMENT headers by
    # bare file name.
    ${CMAKE_CURRENT_SOURCE_DIR}/src/emu
    ${QINDAQT_APP_SHELL_INCLUDE_DIR}
    ${QINDAQT_MENU_EXPORT_INCLUDE_DIR}
)
target_compile_definitions(qqsnes9x PRIVATE
    QQSNES9X_VERSION="${PROJECT_VERSION}"
    QQSNES9X_CORE_VERSION="${SNES9X_CORE_VERSION}"
    QT_NO_CAST_FROM_ASCII
)
set_target_properties(qqsnes9x PROPERTIES INSTALL_RPATH "${QINDAQT_APP_SHELL_LIB_DIR}")

# Static-archive order matters: dependents before dependencies.
target_link_libraries(qqsnes9x PRIVATE
    snes9x-glue
    snes9x-core
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Qml
    Qt6::DBus
    Qt6::Gui
    Qt6::GuiPrivate
    Qt6::CorePrivate
    ${QINDAQT_MENU_EXPORT_LIB}
    ${QINDAQT_MENU_DBUSMENU_LIB}
    ${QINDAQT_MENU_REGISTRAR_LIB}
    ${QINDAQT_MENU_EXPORTER_LIB}
    ${QINDAQT_MENU_OWNERSHIP_LIB}
    ${QINDAQT_MENU_PROTOCOL_LIB}
    ${QINDAQT_APP_SHELL_LIB}
    PkgConfig::SDL2
)

install(TARGETS qqsnes9x RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/org.qindaqt.QQSnes9x.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/org.qindaqt.QQSnes9x.metainfo.xml
        DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
install(FILES data/icons/hicolor/scalable/apps/qqsnes9x.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES ${S}/data/cheats.bml DESTINATION ${CMAKE_INSTALL_DATADIR}/qqsnes9x)

# ---- Tests ----------------------------------------------------------------------
include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 6.11 REQUIRED COMPONENTS Test)
    # The smoke test drives the real worker/session/core stack headless; it
    # compiles the engine sources itself so the app target keeps sole
    # ownership of the QML type registrations.
    add_executable(session_smoke
        tests/session_smoke.cpp
        src/emu/emu_worker.cpp
        src/emu/frame_mailbox.cpp
        src/emu/gamepad_bridge.cpp
        src/emu/input_names.cpp
        src/emu/emu_settings.cpp
        src/emu/emu_session.cpp
    )
    set_target_properties(session_smoke PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON
                                                   CXX_EXTENSIONS OFF)
    target_include_directories(session_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_definitions(session_smoke PRIVATE
        QQSNES9X_VERSION="${PROJECT_VERSION}"
        QQSNES9X_CORE_VERSION="${SNES9X_CORE_VERSION}"
        QT_NO_CAST_FROM_ASCII)
    target_link_libraries(session_smoke PRIVATE snes9x-glue snes9x-core
        Qt6::Gui Qt6::Qml Qt6::Test PkgConfig::SDL2)
    add_test(NAME session_smoke COMMAND session_smoke)
    set_tests_properties(session_smoke PROPERTIES TIMEOUT 120)
endif()
