# SPDX-License-Identifier: GPL-3.0-or-later
# Policy and file-format code with no Wayland dependency, so the tests run headless.
add_library(qoc_core STATIC
    cardgeometry.cpp
    clipboardsync.cpp
    controlprotocol.cpp
    dismissalpolicy.cpp
    focusswitcher.cpp
    layoutfile.cpp
    outputidentity.cpp
    resizethrottle.cpp
    textinputv3.cpp
)
target_include_directories(qoc_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(qoc_core PUBLIC Qt6::Core Qt6::Gui)
