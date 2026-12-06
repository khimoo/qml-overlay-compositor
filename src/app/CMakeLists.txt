# SPDX-License-Identifier: GPL-3.0-or-later
find_package(Qt6 REQUIRED COMPONENTS GuiPrivate QuickPrivate WaylandScannerTools WaylandCompositorPrivate)

qt_add_executable(qml-overlay-compositor
    configurethrottle.cpp configurethrottle.h
    controlserver.cpp controlserver.h
    datacontrolmanagerv1.cpp datacontrolmanagerv1.h
    imesurfaceitem.cpp imesurfaceitem.h
    main.cpp
    managedprocess.cpp managedprocess.h
    overlaycompositor.cpp overlaycompositor.h
    overlaydismissalfilter.cpp overlaydismissalfilter.h
    overlayruntime.cpp overlayruntime.h
    pointertracker.cpp pointertracker.h
    resizedraghandler.h
    textinputmanagerv3.cpp textinputmanagerv3.h
    xdgactivationv1.cpp xdgactivationv1.h
)

qt6_generate_wayland_protocol_server_sources(qml-overlay-compositor
    PRIVATE_CODE
    FILES "${WAYLAND_PROTOCOLS_DIR}/unstable/text-input/text-input-unstable-v3.xml"
          "${WAYLAND_PROTOCOLS_DIR}/staging/xdg-activation/xdg-activation-v1.xml"
          "${WLR_PROTOCOLS_DIR}/unstable/wlr-data-control-unstable-v1.xml"
)

target_compile_definitions(qml-overlay-compositor PRIVATE QOC_VERSION="${PROJECT_VERSION}")
target_include_directories(qml-overlay-compositor PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(qml-overlay-compositor PRIVATE
    qoc_core
    Qt6::Gui
    Qt6::GuiPrivate
    Qt6::Network
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickPrivate
    Qt6::WaylandCompositor
    Qt6::WaylandCompositorPrivate
    LayerShellQt::Interface
)

qt_add_qml_module(qml-overlay-compositor
    URI QmlOverlay
    NO_IMPORT_SCAN
    VERSION 1.0
    QML_FILES
        qml/DesktopCard.qml
        qml/ManagedApp.qml
        qml/OverlayShell.qml
        qml/ToplevelCard.qml
    DEPENDENCIES
        QtQuick
        QtWayland.Compositor
)

qt_add_resources(qml-overlay-compositor default_shell
    PREFIX /qml-overlay-compositor
    BASE ../../examples/basic
    FILES ../../examples/basic/shell.qml
)

install(TARGETS qml-overlay-compositor)
