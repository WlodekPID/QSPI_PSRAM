add_library(QSPI_PSRAM INTERFACE)

target_sources(QSPI_PSRAM
    INTERFACE
        "${CMAKE_CURRENT_LIST_DIR}/qspi_psram.c"
)
set_source_files_properties(
    "${CMAKE_CURRENT_LIST_DIR}/qspi_psram.c"
    PROPERTIES
        COMPILE_OPTIONS "-Wall;-Wextra"
)

target_include_directories(QSPI_PSRAM
    INTERFACE
        "${CMAKE_CURRENT_LIST_DIR}/include"
)

target_link_libraries(QSPI_PSRAM
    INTERFACE
        hardware_psram
        pico_sync
)

function(qspi_psram_configure_target target)
    cmake_parse_arguments(
        QSPI_PSRAM_CONFIG
        "AUTO_DETECT_SIZE"
        "CS_PIN;SIZE_BYTES"
        ""
        ${ARGN}
    )

    if(NOT TARGET "${target}")
        message(FATAL_ERROR "Unknown target: ${target}")
    endif()
    if(NOT DEFINED QSPI_PSRAM_CONFIG_CS_PIN)
        message(FATAL_ERROR "qspi_psram_configure_target requires CS_PIN")
    endif()
    if(NOT DEFINED QSPI_PSRAM_CONFIG_SIZE_BYTES)
        message(
            FATAL_ERROR
            "qspi_psram_configure_target requires SIZE_BYTES"
        )
    endif()
    if(NOT DEFINED PICO_PSRAM_SIZE_BYTES)
        message(
            FATAL_ERROR
            "Set PICO_PSRAM_SIZE_BYTES before pico_sdk_init()"
        )
    endif()
    if(NOT "${PICO_PSRAM_SIZE_BYTES}"
        STREQUAL "${QSPI_PSRAM_CONFIG_SIZE_BYTES}")
        message(
            FATAL_ERROR
            "SIZE_BYTES must equal the PICO_PSRAM_SIZE_BYTES value "
            "set before pico_sdk_init()"
        )
    endif()

    target_compile_definitions(
        "${target}"
        PRIVATE
            PICO_PSRAM_CS_PIN=${QSPI_PSRAM_CONFIG_CS_PIN}
            PICO_PSRAM_SIZE_BYTES=${QSPI_PSRAM_CONFIG_SIZE_BYTES}
    )
    if(QSPI_PSRAM_CONFIG_AUTO_DETECT_SIZE)
        target_compile_definitions(
            "${target}"
            PRIVATE
                PICO_AUTO_DETECT_PSRAM_SIZE=1
        )
    endif()
    target_link_libraries("${target}" PRIVATE QSPI_PSRAM)
endfunction()
