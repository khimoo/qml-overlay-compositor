# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.24)
set(layout "$ENV{XDG_STATE_HOME}/qml-overlay-compositor/layout.json")
file(REMOVE "${layout}")
file(MAKE_DIRECTORY "$ENV{XDG_STATE_HOME}")

foreach(phase save restore)
    # A forked client can inherit stdout and stderr. Do not wait on its pipes.
    set(log "$ENV{XDG_STATE_HOME}/windowcards-${phase}.log")
    execute_process(
        COMMAND "${COMPOSITOR}" --socket-name qoc-integration
                --config "${CMAKE_CURRENT_LIST_DIR}/windowcards.qml"
        RESULT_VARIABLE status
        OUTPUT_FILE "${log}"
        ERROR_FILE "${log}"
        TIMEOUT 12)
    file(READ "${log}" output)
    message("${output}")
    if(NOT status STREQUAL "0" OR NOT output MATCHES "qml: PASS ${phase}")
        message(FATAL_ERROR "window cards (${phase}): ${status}")
    endif()
    file(READ "${layout}" data)
    if(phase STREQUAL "save")
        string(JSON card_count LENGTH "${data}" cards)
        if(NOT card_count EQUAL 2)
            message(FATAL_ERROR "Expected only the two real windows in the layout; got ${card_count} cards")
        endif()
        set(saved "${data}")
    elseif(NOT data STREQUAL saved)
        message(FATAL_ERROR "Restoring the windows changed the saved layout")
    endif()
endforeach()
