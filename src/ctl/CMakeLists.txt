# SPDX-License-Identifier: GPL-3.0-or-later
add_executable(qml-overlay-ctl main.cpp)
target_link_libraries(qml-overlay-ctl PRIVATE qoc_core Qt6::Network)
install(TARGETS qml-overlay-ctl)
