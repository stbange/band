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
    "${CMAKE_CURRENT_SOURCE_DIR}/src/band_bridge.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/band_ui.c"
)

add_library(band_core STATIC ${BAND_CORE_SOURCES})
target_include_directories(band_core
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/engine/third_party/stb"
        "${CMAKE_CURRENT_SOURCE_DIR}/engine/third_party/nuklear"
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
elseif(MSVC)
    target_compile_definitions(band_core PRIVATE _CRT_SECURE_NO_WARNINGS)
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
        "-sALLOW_MEMORY_GROWTH=1"
        "-sSTACK_SIZE=2097152"
        "-sINITIAL_MEMORY=33554432"
        "-sEXPORTED_FUNCTIONS=['_main','_malloc','_free','_band_http_em_done','_band_web_resize','_band_web_inject_action','_band_web_set_touch','_band_web_open_modal','_band_web_drop_file','_band_web_export_card','_band_web_submit_xr_frame','_band_web_end_xr','_eng_web_toggle_help','_eng_web_wants_mouse_lock','_eng_web_set_mouse_lock_state','_eng_web_inject_action','_eng_web_inject_axis','_eng_web_set_touch_stick','_eng_web_inject_mouse_delta','_eng_web_resize','_eng_web_submit_xr_frame','_eng_web_end_xr','_eng_web_request_screenshot']"
        "-sEXPORTED_RUNTIME_METHODS=['callMain','FS','IDBFS','ccall','cwrap','HEAPF32','HEAP32','GL','UTF8ToString','stringToUTF8','lengthBytesUTF8']"
    )
endif()

if(BAND_BUILD_TESTS AND NOT EMSCRIPTEN)
    enable_testing()
    foreach(tname test_emotions test_rules test_decision test_http_ai test_char_io test_bridge test_ui)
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
        add_test(NAME ${tname} COMMAND ${tname} WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
    endforeach()

    find_package(PkgConfig QUIET)
    set(BAND_FOUND_LUAJIT OFF)
    if(PkgConfig_FOUND)
        pkg_check_modules(BAND_LUAJIT QUIET IMPORTED_TARGET luajit)
        if(BAND_LUAJIT_FOUND)
            set(BAND_FOUND_LUAJIT ON)
        endif()
    endif()
    if(BAND_FOUND_LUAJIT)
        add_executable(test_lua_scripts "${CMAKE_CURRENT_SOURCE_DIR}/tests/unit/test_lua_scripts.c")
        target_compile_definitions(test_lua_scripts PRIVATE BAND_USING_LUAJIT=1)
        target_link_libraries(test_lua_scripts PRIVATE PkgConfig::BAND_LUAJIT m)
    else()
        file(GLOB BAND_LUA51_SRCS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/engine/third_party/lua51/*.c")
        add_executable(test_lua_scripts
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/unit/test_lua_scripts.c"
            ${BAND_LUA51_SRCS}
            "${CMAKE_CURRENT_SOURCE_DIR}/engine/third_party/luabitop/bit.c"
        )
        target_include_directories(test_lua_scripts PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/engine/third_party/lua51"
            "${CMAKE_CURRENT_SOURCE_DIR}/engine/third_party/luabitop"
        )
        if(UNIX AND NOT APPLE)
            target_compile_definitions(test_lua_scripts PRIVATE LUA_USE_LINUX _XOPEN_SOURCE=700)
            target_link_libraries(test_lua_scripts PRIVATE dl m)
        elseif(APPLE)
            target_compile_definitions(test_lua_scripts PRIVATE LUA_USE_MACOSX)
            target_link_libraries(test_lua_scripts PRIVATE m)
        endif()
    endif()
    target_compile_definitions(test_lua_scripts PRIVATE
        BAND_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
        BAND_BINARY_DIR="${CMAKE_CURRENT_BINARY_DIR}"
    )
    add_test(NAME test_lua_scripts COMMAND test_lua_scripts WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")

    add_test(NAME band_cli_smoke COMMAND $<TARGET_FILE:band> --version)
    add_test(NAME band_doctor_smoke
        COMMAND $<TARGET_FILE:band> --repo-root engine --headless --doctor --fuzz-seeds 2 --game game
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    )
    add_test(NAME band_playtest_smoke
        COMMAND $<TARGET_FILE:band> --repo-root engine --headless --game game --test tests/playtest.lua --seed 42 --max-frames 200
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    )
    add_test(NAME band_headless_ui_smoke
        COMMAND $<TARGET_FILE:band> --repo-root engine --headless --game game --seed 42 --width 640 --height 360 --frames 3 --capture-sheet "${CMAKE_CURRENT_BINARY_DIR}/smoke_sheet.png" --screenshot "${CMAKE_CURRENT_BINARY_DIR}/smoke_hud.png"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    )
endif()
