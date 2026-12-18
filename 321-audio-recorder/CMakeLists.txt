cmake_minimum_required(VERSION 3.15)
if(CMAKE_HOST_WIN32)
    # Leave room for compiler dependency-file suffixes under Windows MAX_PATH.
    set(CMAKE_OBJECT_PATH_MAX 180)
endif()
set(PICO_BOARD pico)
set(PICO_PLATFORM rp2040)
include(pico_sdk_import.cmake)
project(321_audio_recorder)
pico_sdk_init()
add_compile_options(-Wall -Os)
add_subdirectory(../libs ${CMAKE_BINARY_DIR}/libs)
if(DEFINED PROFILING_ENABLED)
    target_compile_definitions(profiling PUBLIC PROFILING_ENABLED=${PROFILING_ENABLED})
else()
    target_compile_definitions(profiling PUBLIC PROFILING_ENABLED=1)
endif()
add_library(platform STATIC platform/platform.c)
target_include_directories(platform PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(platform PRIVATE pico_stdlib hardware_adc hardware_dma hardware_pwm hardware_watchdog)
add_library(logic STATIC
    logic/api/api.c logic/api/api-callbacks.c
    logic/led-task/led-task.c logic/button-task/button-task.c logic/pi-task/pi-task.c
    logic/telemetry-task/telemetry-task.c logic/block-task/block-task.c
    logic/stream-task/stream-task.c)
target_include_directories(logic PUBLIC logic)
target_link_libraries(logic PUBLIC stdio_text_protocol
    PRIVATE platform systime profiling device logging m)
add_executable(${PROJECT_NAME} main.c)
# Fit a complete 1030-byte frame in USB's transmit FIFO without waiting for the host.
target_compile_definitions(${PROJECT_NAME} PRIVATE CFG_TUD_CDC_TX_BUFSIZE=2048)
target_link_libraries(${PROJECT_NAME} PRIVATE pico_stdlib logic platform profiling logging)
pico_enable_stdio_usb(${PROJECT_NAME} 1)
pico_enable_stdio_uart(${PROJECT_NAME} 0)
pico_add_extra_outputs(${PROJECT_NAME})
