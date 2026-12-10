cmake_minimum_required(VERSION 3.16)
project(memory-control VERSION 0.2.4 LANGUAGES C CXX
        DESCRIPTION "Lightweight RAM monitor and control app for Deepin and Debian-based desktops")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
include(GNUInstallDirs)

option(MC_QT6       "Build against Qt 6 instead of Qt 5" OFF)
set(MC_DTK "AUTO" CACHE STRING "Use Deepin Tool Kit for native Deepin look (ON/OFF/AUTO)")
option(MC_BUILD_TESTS "Build unit tests" ON)

set(MC_APP_ID      "io.github.realact.MemoryControl")
set(MC_POLKIT_ID   "io.github.realact.memorycontrol")
set(MC_HELPER_DIR  "${CMAKE_INSTALL_FULL_LIBEXECDIR}/memory-control")
set(MC_HELPER_PATH "${MC_HELPER_DIR}/memory-control-helper")

# ---- Hardening flags (applied to every target) ---------------------------
add_compile_options(-Wall -Wextra -Wformat=2 -Werror=format-security
                    -fstack-protector-strong -fstack-clash-protection
                    -fno-strict-overflow -fno-delete-null-pointer-checks)
if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|amd64|i.86")
  add_compile_options(-fcf-protection=full)
endif()
if(NOT CMAKE_BUILD_TYPE STREQUAL "Debug" AND NOT "${CMAKE_CXX_FLAGS} ${CMAKE_C_FLAGS}" MATCHES "_FORTIFY_SOURCE")
  add_compile_definitions(_FORTIFY_SOURCE=2) # distro builds (dpkg-buildflags) bring their own
endif()
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
include(CheckPIESupported)
check_pie_supported()
add_link_options(-Wl,-z,relro -Wl,-z,now -Wl,-z,noexecstack -Wl,--as-needed)

# ---- Qt / DTK ------------------------------------------------------------
if(MC_QT6)
  set(QT_MAJOR 6)
  set(DTK_PREFIX Dtk6)
else()
  set(QT_MAJOR 5)
  set(DTK_PREFIX Dtk)
endif()
find_package(Qt${QT_MAJOR} REQUIRED COMPONENTS Core Gui Widgets DBus Svg LinguistTools)

set(MC_HAVE_DTK OFF)
if(NOT MC_DTK STREQUAL "OFF")
  find_package(${DTK_PREFIX}Widget QUIET)
  if(${DTK_PREFIX}Widget_FOUND)
    set(MC_HAVE_DTK ON)
  elseif(MC_DTK STREQUAL "ON")
    message(FATAL_ERROR "MC_DTK=ON but ${DTK_PREFIX}Widget was not found")
  endif()
endif()
message(STATUS "Memory Control: Qt ${QT_MAJOR}, DTK: ${MC_HAVE_DTK}")

# ---- Core library (no GUI, unit-testable) --------------------------------
add_library(mc_core STATIC
  src/core/meminfo.cpp src/core/meminfo.h
  src/core/processscanner.cpp src/core/processscanner.h
  src/core/format.cpp src/core/format.h)
target_include_directories(mc_core PUBLIC src)
target_link_libraries(mc_core PUBLIC Qt${QT_MAJOR}::Core)

# ---- Application ---------------------------------------------------------
configure_file(src/config.h.in ${CMAKE_CURRENT_BINARY_DIR}/config.h @ONLY)

# ---- Translations (compiled to .qm and embedded as resources) -----------
file(GLOB MC_TS_FILES ${CMAKE_CURRENT_SOURCE_DIR}/translations/*.ts)
set_source_files_properties(${MC_TS_FILES} PROPERTIES OUTPUT_LOCATION ${CMAKE_CURRENT_BINARY_DIR}/i18n)
if(QT_MAJOR EQUAL 6)
  qt6_add_translation(MC_QM_FILES ${MC_TS_FILES})
else()
  qt5_add_translation(MC_QM_FILES ${MC_TS_FILES})
endif()
set(MC_I18N_QRC ${CMAKE_CURRENT_BINARY_DIR}/i18n.qrc)
set(_qrc "<RCC><qresource prefix=\"/i18n\">\n")
foreach(qm ${MC_QM_FILES})
  get_filename_component(_n ${qm} NAME)
  string(APPEND _qrc "  <file alias=\"${_n}\">${qm}</file>\n")
endforeach()
string(APPEND _qrc "</qresource></RCC>\n")
file(WRITE ${MC_I18N_QRC} "${_qrc}")
set_source_files_properties(${MC_I18N_QRC} PROPERTIES SKIP_AUTORCC ON)
# Not AUTORCC: this rule knows the .qm files must be compiled first.
if(QT_MAJOR EQUAL 6)
  qt6_add_resources(MC_I18N_SRC ${MC_I18N_QRC})
else()
  qt5_add_resources(MC_I18N_SRC ${MC_I18N_QRC})
endif()

add_executable(memory-control
  src/main.cpp
  src/controller.cpp src/controller.h
  src/memorymonitor.cpp src/memorymonitor.h
  src/settings.cpp src/settings.h
  src/theme.cpp src/theme.h
  src/dockicon.cpp src/dockicon.h
  src/launchericon.cpp src/launchericon.h
  src/privileged.cpp src/privileged.h
  src/sisterapp.cpp src/sisterapp.h
  src/notifier.cpp src/notifier.h
  src/autostart.cpp src/autostart.h
  src/ui/mainwindow.cpp src/ui/mainwindow.h
  src/ui/overviewpage.cpp src/ui/overviewpage.h
  src/ui/appspage.cpp src/ui/appspage.h
  src/ui/diskpage.cpp src/ui/diskpage.h
  src/ui/optionsdialog.cpp src/ui/optionsdialog.h
  src/ui/aboutdialog.cpp src/ui/aboutdialog.h
  src/ui/widgets.cpp src/ui/widgets.h
  data/resources.qrc
  ${MC_I18N_SRC})
target_include_directories(memory-control PRIVATE src ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(memory-control PRIVATE mc_core
  Qt${QT_MAJOR}::Widgets Qt${QT_MAJOR}::DBus Qt${QT_MAJOR}::Svg)
if(MC_HAVE_DTK)
  target_compile_definitions(memory-control PRIVATE MC_WITH_DTK=1)
  if(TARGET ${DTK_PREFIX}::Widget)
    target_link_libraries(memory-control PRIVATE ${DTK_PREFIX}::Widget)
  else() # older DTK 5 releases only export variables
    target_include_directories(memory-control PRIVATE ${${DTK_PREFIX}Widget_INCLUDE_DIRS})
    target_link_libraries(memory-control PRIVATE ${${DTK_PREFIX}Widget_LIBRARIES})
  endif()
endif()

# ---- Privileged helper (plain C, no Qt, run only through pkexec) ---------
add_executable(memory-control-helper helper/memory-control-helper.c)
set_target_properties(memory-control-helper PROPERTIES AUTOMOC OFF AUTORCC OFF LINKER_LANGUAGE C)

# ---- Install -------------------------------------------------------------
install(TARGETS memory-control RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(TARGETS memory-control-helper RUNTIME DESTINATION ${MC_HELPER_DIR}
        PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
configure_file(data/${MC_POLKIT_ID}.policy.in ${CMAKE_CURRENT_BINARY_DIR}/${MC_POLKIT_ID}.policy @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${MC_POLKIT_ID}.policy
        DESTINATION ${CMAKE_INSTALL_DATADIR}/polkit-1/actions)
configure_file(data/${MC_POLKIT_ID}.rules.in ${CMAKE_CURRENT_BINARY_DIR}/50-${MC_POLKIT_ID}.rules @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/50-${MC_POLKIT_ID}.rules
        DESTINATION ${CMAKE_INSTALL_DATADIR}/polkit-1/rules.d)
install(FILES data/${MC_APP_ID}.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/memory-control.1 DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)
install(FILES data/${MC_APP_ID}.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
install(FILES data/icons/memory-control.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps RENAME ${MC_APP_ID}.svg)

if(MC_BUILD_TESTS)
  enable_testing()
  find_package(Qt${QT_MAJOR} REQUIRED COMPONENTS Test)
  add_executable(test_core tests/test_core.cpp)
  target_link_libraries(test_core PRIVATE mc_core Qt${QT_MAJOR}::Test)
  add_test(NAME core COMMAND test_core)
  add_test(NAME helper COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_helper.sh $<TARGET_FILE:memory-control-helper>)
endif()
