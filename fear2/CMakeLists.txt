# fear2 - F.E.A.R. 2: Project Origin (Xbox 360) on the Nintendo Switch. Adapted from ds3-nx (GPL-3.0).
#
# The recompiled code is generated from your own default.xex by tools/codegen.sh (ReXGlue's codegen, with
# codegen/names.toml), never committed. Point FEAR2_CODEGEN_DIR at its output. tools/build.sh does all of it.
#
# Configure (Switch):
#   cmake -S fear2 -B fear2/out/sw -G Ninja -DCMAKE_BUILD_TYPE=Release \
#     -DCMAKE_TOOLCHAIN_FILE=tools/switch/cmake/switch-devkitA64.cmake \
#     -DREXSDK_DIR=$PWD/sdk -DFEAR2_CODEGEN_DIR=$PWD/fear2/out/codegen -DREXGLUE_SWITCH_DEKO3D=ON
#   cmake --build fear2/out/sw

cmake_minimum_required(VERSION 3.25)
project(fear2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(cmake/fear2_switch.cmake)

if(NOT REXGLUE_SWITCH_DEKO3D)
    message(FATAL_ERROR "fear2: only the deko3d build exists (-DREXGLUE_SWITCH_DEKO3D=ON)")
endif()

# Hooks on game functions are compiled only when codegen/names.toml names them (the names exist in the generated code
# only then). One executable: they build with the recompiled code (cmake/fear2_switch.cmake).
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/codegen/names.toml" FEAR2_NAMES)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/codegen/names.toml")
set(FEAR2_GAME_HOOKS "")
function(fear2_add_hook source)
    foreach(name IN LISTS ARGN)
        if(NOT FEAR2_NAMES MATCHES "\nname = \"${name}\"")
            message(STATUS "fear2: ${source} off (codegen/names.toml has no ${name})")
            return()
        endif()
    endforeach()
    list(APPEND FEAR2_GAME_HOOKS ${CMAKE_CURRENT_SOURCE_DIR}/${source})
    set(FEAR2_GAME_HOOKS ${FEAR2_GAME_HOOKS} PARENT_SCOPE)
    message(STATUS "fear2: ${source} on")
endfunction()
fear2_add_hook(src/fear2_shader_dump.cpp fear2_D3DDevice_CreateVertexShader fear2_D3DDevice_CreatePixelShader
               fear2_XGRegisterVertexShader fear2_XGRegisterPixelShader)
fear2_add_hook(src/fear2_resolution.cpp fear2_ConfigureDisplay)
fear2_add_hook(src/fear2_tiling.cpp fear2_FillPresentParameters)

add_executable(fear2
    src/main.cpp
    src/fear2_gpu.cpp
    src/fear2_shaders.cpp
    src/fear2_cpu.cpp
    src/fear2_menu.cpp
    src/fear2_shader_scan.cpp
    # The shader library reader, shared with the PC tools (shaders/).
    ${CMAKE_CURRENT_SOURCE_DIR}/../shaders/ds_shader_library.cpp
)

fear2_setup_target(fear2)
rexglue_switch_add_deko3d(fear2)
target_compile_definitions(fear2 PRIVATE FEAR2_DEKO3D=1)
# Debug modes (src/fear2_gpu.cpp, from ds2-nx): ZL + ZR shortcuts (frame dump and draw trace, captures, draw-skipping
# modes), telemetria.flag next to the NRO. On while the port is brought up; a release build sets it OFF.
option(FEAR2_DEPURACION "Debug modes: ZL + ZR shortcuts, telemetria.flag" ON)
target_compile_definitions(fear2 PRIVATE FEAR2_DEPURACION=$<BOOL:${FEAR2_DEPURACION}>)
target_include_directories(fear2 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../shaders ${REXSDK_DIR}/thirdparty/xxHash)


# The version (Homebrew Menu and the first lines of the log) and the commit it was built from, so a log a player sends
# says which build made it. The commit is read when CMake configures (build_mac.sh RECONFIGURE=1 refreshes it).
# fear2/VERSION: 0.<build>.<fix>, raised with every NRO handed out (CHANGELOG.md says what each has).
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" FEAR2_VERSION LIMIT_COUNT 1)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")
execute_process(COMMAND git rev-parse --short=10 HEAD WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
                OUTPUT_VARIABLE FEAR2_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
execute_process(COMMAND git status --porcelain --untracked-files=no --ignore-submodules=all WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
                OUTPUT_VARIABLE FEAR2_SUCIO OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(NOT FEAR2_COMMIT)
    set(FEAR2_COMMIT "unknown")
elseif(FEAR2_SUCIO)
    string(APPEND FEAR2_COMMIT "+changes")
endif()
target_compile_definitions(fear2 PRIVATE FEAR2_VERSION="${FEAR2_VERSION}" FEAR2_COMMIT="${FEAR2_COMMIT}")

# Nintendo Switch: fear2.nro -> sdmc:/switch/fear2-nx/fear2-nx.nro, with game/ beside it (src/fear2_app.h).
if(REXGLUE_PLATFORM_SWITCH)
    # The icon carries the version (tools/make_icon.py); res/icon.jpg if Python or Pillow is missing.
    set(FEAR2_ICON "${CMAKE_CURRENT_SOURCE_DIR}/res/icon.jpg")
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_FOUND)
        execute_process(COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/make_icon.py"
                                "${FEAR2_VERSION}" "${CMAKE_CURRENT_BINARY_DIR}/icon.jpg"
                                "${FEAR2_CODEGEN_DIR}/image.bin"
                        RESULT_VARIABLE FEAR2_ICON_RESULT OUTPUT_QUIET ERROR_QUIET)
        if(FEAR2_ICON_RESULT EQUAL 0)
            set(FEAR2_ICON "${CMAKE_CURRENT_BINARY_DIR}/icon.jpg")
        endif()
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tools/make_icon.py")
    rexglue_switch_add_nro(fear2
        NAME "F.E.A.R. 2 NX"
        AUTHOR "Ipungsx"
        ICON "${FEAR2_ICON}"
        VERSION "${FEAR2_VERSION}")
endif()
