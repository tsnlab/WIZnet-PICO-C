set(TARGET_BASE_NAME wizchip_udp_throughput)
set(TARGET_COMMON_SOURCE ${TARGET_BASE_NAME}_common.c)

foreach(ROLE server client)
        set(TARGET_NAME ${TARGET_BASE_NAME}_${ROLE})

        add_executable(${TARGET_NAME}
                ${TARGET_BASE_NAME}_${ROLE}.c
                ${TARGET_COMMON_SOURCE}
                )

        target_link_libraries(${TARGET_NAME} PRIVATE
                pico_stdlib
                hardware_spi
                hardware_dma
                ETHERNET_FILES
                IOLIBRARY_FILES
                )

        pico_enable_stdio_usb(${TARGET_NAME} 1)
        pico_enable_stdio_uart(${TARGET_NAME} 0)

        pico_add_extra_outputs(${TARGET_NAME})
endforeach()
