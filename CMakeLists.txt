# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.24)
project(qml-overlay-compositor VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

include(GNUInstallDirs)
include(CTest)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Network Qml Quick WaylandCompositor)
find_package(LayerShellQt REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_get_variable(WAYLAND_PROTOCOLS_DIR wayland-protocols pkgdatadir)
if(NOT WAYLAND_PROTOCOLS_DIR)
    message(FATAL_ERROR "wayland-protocols not found")
endif()
pkg_get_variable(WLR_PROTOCOLS_DIR wlr-protocols pkgdatadir)
if(NOT WLR_PROTOCOLS_DIR)
    message(FATAL_ERROR "wlr-protocols not found")
endif()

qt_standard_project_setup(REQUIRES 6.8)

set(QOC_LIBEXEC_DIR "${CMAKE_INSTALL_FULL_LIBEXECDIR}/qml-overlay-compositor")

add_subdirectory(src/core)
add_subdirectory(src/app)
add_subdirectory(src/ctl)

install(PROGRAMS scripts/xdg-open DESTINATION "${QOC_LIBEXEC_DIR}/bin")
install(DIRECTORY examples/ DESTINATION "${CMAKE_INSTALL_DATADIR}/qml-overlay-compositor/examples")

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
