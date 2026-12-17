cmake_minimum_required(VERSION 3.20)
project(band VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(BAND_ENABLE_COVERAGE "Enable gcov/lcov coverage on first-party Band C sources" OFF)
option(BAND_BUILD_TESTS "Build Band unit tests" ON)

set(ENG_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ENG_BUILD_RUNNER OFF CACHE BOOL "" FORCE)
set(ENG_ENABLE_COVERAGE OFF CACHE BOOL "" FORCE)

add_subdirectory(engine)

add_executable(band
    "${CMAKE_CURRENT_SOURCE_DIR}/src/main.c"
)
target_link_libraries(band PRIVATE engine::core)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(band PRIVATE -Wall -Wextra -Wpedantic -Werror=implicit-function-declaration)
endif()

if(BAND_ENABLE_COVERAGE AND NOT EMSCRIPTEN)
    target_compile_options(band PRIVATE --coverage -O0 -g)
    target_link_options(band PRIVATE --coverage)
endif()

if(EMSCRIPTEN)
    target_link_options(band PRIVATE
        "-lidbfs.js"
        "-lwebsocket.js"
        "-sFORCE_FILESYSTEM=1"
        "-sSTACK_SIZE=2097152"
        "-sINITIAL_MEMORY=33554432"
        "-sEXPORTED_FUNCTIONS=['_main','_malloc','_free','_eng_web_toggle_help','_eng_web_wants_mouse_lock','_eng_web_set_mouse_lock_state','_eng_web_inject_action','_eng_web_inject_axis','_eng_web_set_touch_stick','_eng_web_inject_mouse_delta','_eng_web_resize','_eng_web_submit_xr_frame','_eng_web_end_xr','_eng_web_request_screenshot']"
        "-sEXPORTED_RUNTIME_METHODS=['callMain','FS','IDBFS','ccall','cwrap','HEAPF32','HEAP32','GL']"
    )
endif()

if(BAND_BUILD_TESTS AND NOT EMSCRIPTEN)
    enable_testing()
endif()
