# fear2_switch.cmake - what the codegen-emitted rexglue.cmake and dll_targets.cmake give a title, for the Switch build.
#
#   FEAR2_CODEGEN_DIR tools/codegen.sh's output: generated/default/ (default.xex, the game), made from your executable
#
# The generated trees are used as they are, with one exception: their PCH. Their files include "fear2_pch.h" with
# quotes, which finds the copy next to them first, so the build compiles mirrors of symlinks (tools/prepare_tree.py)
# whose PCH is the Switch one (tools/make_nx_pch.py).

set(FEAR2_CODEGEN_DIR "" CACHE PATH "tools/codegen.sh output folder (holds generated/default/)")
foreach(_fear2_m default)
    if(NOT EXISTS "${FEAR2_CODEGEN_DIR}/generated/${_fear2_m}/sources.cmake")
        message(FATAL_ERROR
            "FEAR2_CODEGEN_DIR must point at tools/codegen.sh's output "
            "(no generated/${_fear2_m}/sources.cmake under '${FEAR2_CODEGEN_DIR}')")
    endif()
endforeach()

set(REXSDK_DIR "" CACHE PATH "Path to the rexglue-sdk(-nx) source tree")
if(NOT REXSDK_DIR)
    get_filename_component(REXSDK_DIR "${CMAKE_CURRENT_LIST_DIR}/../../sdk" ABSOLUTE)
endif()
add_subdirectory("${REXSDK_DIR}" rexglue-sdk)
message(STATUS "fear2: ReXGlue SDK from ${REXSDK_DIR}")

# The mirrors of the generated trees with the Switch PCH.
find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)
set(FEAR2_TREE "${CMAKE_BINARY_DIR}/generated_nx/default")
foreach(_fear2_m default)
    execute_process(
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/../tools/prepare_tree.py"
                "${FEAR2_CODEGEN_DIR}/generated/${_fear2_m}" "${CMAKE_BINARY_DIR}/generated_nx/${_fear2_m}"
        RESULT_VARIABLE _fear2_tree_rc)
    if(NOT _fear2_tree_rc EQUAL 0)
        message(FATAL_ERROR "fear2: tools/prepare_tree.py failed (${_fear2_tree_rc})")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        "${FEAR2_CODEGEN_DIR}/generated/${_fear2_m}/fear2_pch.h"
        "${FEAR2_CODEGEN_DIR}/generated/${_fear2_m}/sources.cmake")
endforeach()

set(REXGLUE_RECOMP_DEBUG_INFO "none" CACHE STRING
    "Debug info level for generated code: line-tables-only, full, or none")
set(REXGLUE_RECOMP_OPTIONS "")
if(REXGLUE_RECOMP_DEBUG_INFO STREQUAL "none")
    list(APPEND REXGLUE_RECOMP_OPTIONS $<$<CXX_COMPILER_ID:Clang,AppleClang,GNU>:-g0>)
elseif(REXGLUE_RECOMP_DEBUG_INFO STREQUAL "line-tables-only")
    list(APPEND REXGLUE_RECOMP_OPTIONS $<$<CXX_COMPILER_ID:Clang,AppleClang>:-gline-tables-only>)
endif()

# sources.cmake: the support units and the recompiled ones. CMAKE_CURRENT_LIST_DIR there is the mirror.
include("${FEAR2_TREE}/sources.cmake")
set(FEAR2_GUEST_SOURCES ${GENERATED_SOURCES})
unset(GENERATED_SOURCES)
set_source_files_properties(${FEAR2_GUEST_SOURCES} PROPERTIES COMPILE_OPTIONS "${REXGLUE_RECOMP_OPTIONS}")
# The game's registration unit is one function of ~55,000 SetFunction calls, run once at startup: at -O3 GCC spends
# ~6 minutes on it alone, on one core, longer than all the other units together on ten. -O1 takes seconds. It needs
# nothing from the PCH (its own includes), and a PCH built at -O3 cannot be used at -O1.
set_source_files_properties("${FEAR2_TREE}/fear2_register.cpp" PROPERTIES
    COMPILE_OPTIONS "${REXGLUE_RECOMP_OPTIONS};-O1"
    SKIP_PRECOMPILE_HEADERS ON)
list(LENGTH FEAR2_GUEST_SOURCES _fear2_n)
message(STATUS "fear2: ${_fear2_n} recompiled sources for default.xex")

# Usage: fear2_setup_target(<target>): the title, with default.xex's code.
macro(fear2_setup_target target_name)
    add_library(${target_name}_recomp OBJECT ${FEAR2_GUEST_SOURCES} ${FEAR2_GAME_HOOKS})
    target_include_directories(${target_name}_recomp PRIVATE "${FEAR2_TREE}" "${CMAKE_CURRENT_SOURCE_DIR}/src"
                               "${CMAKE_CURRENT_SOURCE_DIR}/../shaders" "${REXSDK_DIR}/thirdparty/xxHash")
    target_link_libraries(${target_name}_recomp PRIVATE rex::runtime)
    rexglue_apply_target_settings(${target_name}_recomp)
    target_precompile_headers(${target_name}_recomp PRIVATE "${FEAR2_TREE}/fear2_pch.h")
    target_compile_options(${target_name}_recomp PRIVATE ${REXGLUE_RECOMP_OPTIONS})
    target_link_libraries(${target_name} PRIVATE ${target_name}_recomp)
    target_include_directories(${target_name} PRIVATE "${FEAR2_TREE}" "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_link_libraries(${target_name} PRIVATE rex::runtime)
    rexglue_configure_target(${target_name})
endmacro()
