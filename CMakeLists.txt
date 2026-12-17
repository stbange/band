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

set(BAND_CORE_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/band_emotions.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/band_rules.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/band_decision.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/band_http.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/band_ai.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/band_char_io.c"
)

add_library(band_core STATIC ${BAND_CORE_SOURCES})
target_include_directories(band_core
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/engine/third_party/stb"
)
target_link_libraries(band_core PUBLIC engine::core)

if(NOT EMSCRIPTEN)
    if(WIN32)
        target_link_libraries(band_core PUBLIC winhttp)
    else()
        find_package(CURL REQUIRED)
        target_link_libraries(band_core PUBLIC CURL::libcurl)
    endif()
endif()

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(band_core PRIVATE -Wall -Wextra -Wpedantic -Werror=implicit-function-declaration)
endif()

if(BAND_ENABLE_COVERAGE AND NOT EMSCRIPTEN)
    target_compile_options(band_core PRIVATE --coverage -O0 -g)
    target_link_options(band_core PUBLIC --coverage)
endif()

add_executable(band
    "${CMAKE_CURRENT_SOURCE_DIR}/src/main.c"
)
target_link_libraries(band PRIVATE band_core engine::core)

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
    foreach(tname test_emotions test_rules test_decision test_http_ai test_char_io)
        add_executable(${tname} "${CMAKE_CURRENT_SOURCE_DIR}/tests/unit/${tname}.c")
        target_compile_definitions(${tname} PRIVATE
            BAND_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
            BAND_BINARY_DIR="${CMAKE_CURRENT_BINARY_DIR}"
        )
        target_include_directories(${tname} PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/engine/third_party/stb"
        )
        target_link_libraries(${tname} PRIVATE band_core)
        if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
            target_compile_options(${tname} PRIVATE -Wall -Wextra -Wpedantic -Werror=implicit-function-declaration)
        endif()
        add_test(NAME ${tname} COMMAND ${tname})
    endforeach()
    add_test(NAME band_cli_smoke COMMAND $<TARGET_FILE:band> --version)
endif()
