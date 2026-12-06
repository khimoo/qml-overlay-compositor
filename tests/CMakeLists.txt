# SPDX-License-Identifier: GPL-3.0-or-later
find_package(Qt6 REQUIRED COMPONENTS Test GuiPrivate WaylandScannerTools)
pkg_check_modules(WAYLAND_CLIENT REQUIRED IMPORTED_TARGET wayland-client)

function(qoc_add_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE qoc_core Qt6::Test)
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endfunction()

qoc_add_test(tst_layoutfile)
qoc_add_test(tst_cardgeometry)
qoc_add_test(tst_outputidentity)
qoc_add_test(tst_controlprotocol)
qoc_add_test(tst_dismissalpolicy)
qoc_add_test(tst_resizethrottle)
qoc_add_test(tst_textinputv3)
qoc_add_test(tst_clipboardsync)
qoc_add_test(tst_focusswitcher)

# Runs the real compositor from a hidden start with a Wayland client inside it.
add_executable(qoc_test_client integration/client.cpp)
target_link_libraries(qoc_test_client PRIVATE Qt6::GuiPrivate PkgConfig::WAYLAND_CLIENT)
qt6_generate_wayland_protocol_client_sources(qoc_test_client PRIVATE_CODE
    FILES "${WAYLAND_PROTOCOLS_DIR}/unstable/text-input/text-input-unstable-v3.xml"
          "${WAYLAND_PROTOCOLS_DIR}/staging/xdg-activation/xdg-activation-v1.xml")
add_test(NAME integration_windowcards
    COMMAND ${CMAKE_COMMAND} -E env --unset=QT_WAYLAND_HARDWARE_INTEGRATION
            --unset=QT_WAYLAND_CLIENT_BUFFER_INTEGRATION
            ${CMAKE_COMMAND} -DCOMPOSITOR=$<TARGET_FILE:qml-overlay-compositor>
            -P ${CMAKE_CURRENT_SOURCE_DIR}/integration/windowcards.cmake)
set_tests_properties(integration_windowcards PROPERTIES
    TIMEOUT 30
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen:configfile=${CMAKE_CURRENT_SOURCE_DIR}/integration/twoscreens.json;QT_QUICK_BACKEND=software;QT_FORCE_STDERR_LOGGING=1;XDG_RUNTIME_DIR=${CMAKE_CURRENT_BINARY_DIR}/runtime;XDG_STATE_HOME=${CMAKE_CURRENT_BINARY_DIR}/state-windowcards;QOC_TEST_CLIENT=$<TARGET_FILE:qoc_test_client>;QOC_TEST_NO_DMABUF=1"
    FIXTURES_REQUIRED runtime_dir)
add_test(NAME integration_crossoutput
    COMMAND qml-overlay-compositor --show --socket-name qoc-crossoutput
            --config ${CMAKE_CURRENT_SOURCE_DIR}/integration/crossoutput.qml)
set_tests_properties(integration_crossoutput PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION "qml: PASS"
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen:configfile=${CMAKE_CURRENT_SOURCE_DIR}/integration/twoscreens.json;QT_QUICK_BACKEND=software;QT_FORCE_STDERR_LOGGING=1;XDG_RUNTIME_DIR=${CMAKE_CURRENT_BINARY_DIR}/runtime-xout;XDG_STATE_HOME=${CMAKE_CURRENT_BINARY_DIR}/state-crossoutput"
    FIXTURES_REQUIRED runtime_dir)
add_test(NAME integration_runtime_dir
    COMMAND sh -c "mkdir -p runtime runtime-xout runtime-dismissal runtime-focus runtime-clipboard runtime-apps runtime-ptr runtime-frames runtime-ime runtime-activation runtime-close && chmod 700 runtime runtime-xout runtime-dismissal runtime-focus runtime-clipboard runtime-apps runtime-ptr runtime-frames runtime-ime runtime-activation runtime-close")
set_tests_properties(integration_runtime_dir PROPERTIES FIXTURES_SETUP runtime_dir)

add_test(NAME integration_focus
    COMMAND ${CMAKE_COMMAND} -E env --unset=QT_WAYLAND_HARDWARE_INTEGRATION
            --unset=QT_WAYLAND_CLIENT_BUFFER_INTEGRATION
            $<TARGET_FILE:qml-overlay-compositor> --socket-name qoc-focus
            --config ${CMAKE_CURRENT_SOURCE_DIR}/integration/focus.qml)
set_tests_properties(integration_focus PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION "qml: PASS"
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen:configfile=${CMAKE_CURRENT_SOURCE_DIR}/integration/twoscreens.json;QT_QUICK_BACKEND=software;QT_FORCE_STDERR_LOGGING=1;XDG_RUNTIME_DIR=${CMAKE_CURRENT_BINARY_DIR}/runtime-focus;XDG_STATE_HOME=${CMAKE_CURRENT_BINARY_DIR}/state-focus;QOC_TEST_CLIENT=$<TARGET_FILE:qoc_test_client>;QOC_TEST_CTL=$<TARGET_FILE:qml-overlay-ctl>"
    FIXTURES_REQUIRED runtime_dir)

add_library(qoc_test_input_context MODULE integration/inputcontext.cpp)
target_link_libraries(qoc_test_input_context PRIVATE Qt6::GuiPrivate)
set_target_properties(qoc_test_input_context PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/plugins/platforminputcontexts")
add_test(NAME integration_ime
    COMMAND ${CMAKE_COMMAND} -E env --unset=QT_WAYLAND_HARDWARE_INTEGRATION
            --unset=QT_WAYLAND_CLIENT_BUFFER_INTEGRATION
            $<TARGET_FILE:qml-overlay-compositor> --show --socket-name qoc-ime
            --config ${CMAKE_CURRENT_SOURCE_DIR}/integration/ime.qml)
set_tests_properties(integration_ime PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION "qml: PASS"
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen:configfile=${CMAKE_CURRENT_SOURCE_DIR}/integration/twoscreens.json;QT_QUICK_BACKEND=software;QT_FORCE_STDERR_LOGGING=1;XDG_RUNTIME_DIR=${CMAKE_CURRENT_BINARY_DIR}/runtime-ime;XDG_STATE_HOME=${CMAKE_CURRENT_BINARY_DIR}/state-ime;QOC_TEST_CLIENT=$<TARGET_FILE:qoc_test_client>;QT_IM_MODULE=qoc-test"
    ENVIRONMENT_MODIFICATION "QT_PLUGIN_PATH=path_list_prepend:${CMAKE_CURRENT_BINARY_DIR}/plugins"
    FIXTURES_REQUIRED runtime_dir)

add_test(NAME integration_activation
    COMMAND ${CMAKE_COMMAND} -E env --unset=QT_WAYLAND_HARDWARE_INTEGRATION
            --unset=QT_WAYLAND_CLIENT_BUFFER_INTEGRATION
            $<TARGET_FILE:qml-overlay-compositor> --socket-name qoc-activation
            --config ${CMAKE_CURRENT_SOURCE_DIR}/integration/activation.qml)
set_tests_properties(integration_activation PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION "qml: PASS"
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_FORCE_STDERR_LOGGING=1;XDG_RUNTIME_DIR=${CMAKE_CURRENT_BINARY_DIR}/runtime-activation;XDG_STATE_HOME=${CMAKE_CURRENT_BINARY_DIR}/state-activation;QOC_TEST_CLIENT=$<TARGET_FILE:qoc_test_client>"
    FIXTURES_REQUIRED runtime_dir)

add_test(NAME integration_closecard
    COMMAND ${CMAKE_COMMAND} -E env --unset=QT_WAYLAND_HARDWARE_INTEGRATION
            --unset=QT_WAYLAND_CLIENT_BUFFER_INTEGRATION
            $<TARGET_FILE:qml-overlay-compositor> --show --socket-name qoc-closecard
            --config ${CMAKE_CURRENT_SOURCE_DIR}/integration/closecard.qml)
set_tests_properties(integration_closecard PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION "qml: PASS"
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_FORCE_STDERR_LOGGING=1;XDG_RUNTIME_DIR=${CMAKE_CURRENT_BINARY_DIR}/runtime-close;XDG_STATE_HOME=${CMAKE_CURRENT_BINARY_DIR}/state-close;QOC_TEST_CLIENT=$<TARGET_FILE:qoc_test_client>"
    FIXTURES_REQUIRED runtime_dir)

add_test(NAME integration_apps
    COMMAND ${CMAKE_COMMAND} -E env --unset=QT_WAYLAND_HARDWARE_INTEGRATION
            --unset=QT_WAYLAND_CLIENT_BUFFER_INTEGRATION
            $<TARGET_FILE:qml-overlay-compositor> --socket-name qoc-apps
            --config ${CMAKE_CURRENT_SOURCE_DIR}/integration/apps.qml)
set_tests_properties(integration_apps PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION "qml: PASS"
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen:configfile=${CMAKE_CURRENT_SOURCE_DIR}/integration/twoscreens.json;QT_QUICK_BACKEND=software;QT_FORCE_STDERR_LOGGING=1;XDG_RUNTIME_DIR=${CMAKE_CURRENT_BINARY_DIR}/runtime-apps;XDG_STATE_HOME=${CMAKE_CURRENT_BINARY_DIR}/state-apps;QOC_TEST_CLIENT=$<TARGET_FILE:qoc_test_client>;QOC_TEST_CTL=$<TARGET_FILE:qml-overlay-ctl>;DISPLAY=:99;XAUTHORITY=${CMAKE_CURRENT_BINARY_DIR}/Xauthority"
    FIXTURES_REQUIRED runtime_dir)

add_test(NAME integration_dismissal
    COMMAND qml-overlay-compositor --show --socket-name qoc-dismissal
            --config ${CMAKE_CURRENT_SOURCE_DIR}/integration/dismissal.qml)
set_tests_properties(integration_dismissal PROPERTIES
    TIMEOUT 30
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen:configfile=${CMAKE_CURRENT_SOURCE_DIR}/integration/twoscreens.json;QT_QUICK_BACKEND=software;QT_FORCE_STDERR_LOGGING=1;XDG_RUNTIME_DIR=${CMAKE_CURRENT_BINARY_DIR}/runtime-dismissal;XDG_STATE_HOME=${CMAKE_CURRENT_BINARY_DIR}/state-dismissal;QOC_TEST_CLIENT=$<TARGET_FILE:qoc_test_client>;QT_WAYLAND_HARDWARE_INTEGRATION=;QOC_TEST_HARDWARE_INTEGRATION="
    FIXTURES_REQUIRED runtime_dir)

add_test(NAME integration_pointerisolation
    COMMAND ${CMAKE_COMMAND} -E env --unset=QT_WAYLAND_HARDWARE_INTEGRATION
            --unset=QT_WAYLAND_CLIENT_BUFFER_INTEGRATION
            $<TARGET_FILE:qml-overlay-compositor> --show --socket-name qoc-pointerisolation
            --config ${CMAKE_CURRENT_SOURCE_DIR}/integration/pointerisolation.qml)
set_tests_properties(integration_pointerisolation PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION "qml: PASS"
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen:configfile=${CMAKE_CURRENT_SOURCE_DIR}/integration/twoscreens.json;QT_QUICK_BACKEND=software;QT_QUICK_FRAME_SYNCHRONOUS_HOVER_INTERVAL=0;QT_FORCE_STDERR_LOGGING=1;XDG_RUNTIME_DIR=${CMAKE_CURRENT_BINARY_DIR}/runtime-ptr;XDG_STATE_HOME=${CMAKE_CURRENT_BINARY_DIR}/state-pointerisolation;QOC_TEST_CLIENT=$<TARGET_FILE:qoc_test_client>"
    FIXTURES_REQUIRED runtime_dir)

add_test(NAME integration_pointerframes
    COMMAND ${CMAKE_COMMAND} -E env --unset=QT_WAYLAND_HARDWARE_INTEGRATION
            --unset=QT_WAYLAND_CLIENT_BUFFER_INTEGRATION
            $<TARGET_FILE:qml-overlay-compositor> --show --socket-name qoc-pointerframes
            --config ${CMAKE_CURRENT_SOURCE_DIR}/integration/pointerframes.qml)
set_tests_properties(integration_pointerframes PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION "qml: PASS"
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_FORCE_STDERR_LOGGING=1;XDG_RUNTIME_DIR=${CMAKE_CURRENT_BINARY_DIR}/runtime-frames;XDG_STATE_HOME=${CMAKE_CURRENT_BINARY_DIR}/state-pointerframes;QOC_TEST_CLIENT=$<TARGET_FILE:qoc_test_client>"
    FIXTURES_REQUIRED runtime_dir)

# The real wl-clipboard tools: they map a window unless the compositor offers data control.
find_program(WL_COPY wl-copy REQUIRED)
find_program(WL_PASTE wl-paste REQUIRED)
add_test(NAME integration_clipboard
    COMMAND ${CMAKE_COMMAND} -E env --unset=QT_WAYLAND_HARDWARE_INTEGRATION
            --unset=QT_WAYLAND_CLIENT_BUFFER_INTEGRATION
            $<TARGET_FILE:qml-overlay-compositor> --socket-name qoc-clipboard
            --config ${CMAKE_CURRENT_SOURCE_DIR}/integration/clipboard.qml)
set_tests_properties(integration_clipboard PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION "qml: PASS"
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen:configfile=${CMAKE_CURRENT_SOURCE_DIR}/integration/twoscreens.json;QT_QUICK_BACKEND=software;QT_FORCE_STDERR_LOGGING=1;XDG_RUNTIME_DIR=${CMAKE_CURRENT_BINARY_DIR}/runtime-clipboard;XDG_STATE_HOME=${CMAKE_CURRENT_BINARY_DIR}/state-clipboard;QOC_TEST_WL_COPY=${WL_COPY};QOC_TEST_WL_PASTE=${WL_PASTE};QOC_TEST_CLIENT=$<TARGET_FILE:qoc_test_client>"
    FIXTURES_REQUIRED runtime_dir)
