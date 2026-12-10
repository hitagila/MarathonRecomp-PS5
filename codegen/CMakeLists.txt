# Generates everything the PS5 build takes from upstream's desktop build, on
# Linux, without the desktop build itself (and without its vcpkg dependencies):
#
#   MarathonRecompLib/generated/ppc/      XenonRecomp: the recompiled game code
#   MarathonRecompLib/generated/shader/   XenosRecomp: the game's shaders
#   MarathonRecomp/generated/gpu/shader/  dxc: the runtime's own shaders (SPIR-V)
#   MarathonRecomp/generated/version.*    version information
#   marathonrecomp/MarathonRecomp/res/*.c embedded resources (file_to_c), next to
#                                         their sources, as the desktop build does
#
# Needs default.xex, shader.arc and shader_lt.arc from your copy of the game in
# marathonrecomp/MarathonRecompLib/private (build.sh codegen <game folder> copies them).
# Run through build.sh, which builds exactly the generated files.

cmake_minimum_required(VERSION 3.20)
project(MarathonRecompCodegen C CXX)

set(CMAKE_CXX_STANDARD 20)
set(BUILD_SHARED_LIBS OFF)

get_filename_component(MR_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../marathonrecomp" ABSOLUTE)
set(MARATHON_RECOMP_THIRDPARTY_ROOT "${MR_ROOT}/thirdparty")
set(MARATHON_RECOMP_TOOLS_ROOT "${MR_ROOT}/tools")

# The tools only; upstream's tools/CMakeLists.txt also builds ones that need vcpkg.
add_compile_options(-O2)
add_subdirectory("${MARATHON_RECOMP_TOOLS_ROOT}/XenonRecomp" tools/XenonRecomp)
add_subdirectory("${MARATHON_RECOMP_TOOLS_ROOT}/XenosRecomp" tools/XenosRecomp)
add_subdirectory("${MARATHON_RECOMP_TOOLS_ROOT}/u8extract" tools/u8extract)
add_subdirectory("${MARATHON_RECOMP_TOOLS_ROOT}/xexshaderextract" tools/xexshaderextract)
add_subdirectory("${MARATHON_RECOMP_TOOLS_ROOT}/file_to_c" tools/file_to_c)

# Upstream's own rules for the game code and shader cache. The library itself is
# never built here (the PS5 build compiles the generated files).
add_subdirectory("${MR_ROOT}/MarathonRecompLib" MarathonRecompLib EXCLUDE_FROM_ALL)

# ---------------------------------------------------------------------------
# The runtime's shaders, as upstream's compile_shader() makes them for Vulkan.
# ---------------------------------------------------------------------------
set(MR_SRC "${MR_ROOT}/MarathonRecomp")
set(APP_GENERATED "${CMAKE_CURRENT_BINARY_DIR}/MarathonRecomp/generated")
set(HLSL_IN "${MR_SRC}/gpu/shader/hlsl")
set(HLSL_OUT "${APP_GENERATED}/gpu/shader/hlsl")
file(MAKE_DIRECTORY "${HLSL_OUT}")

set(SHADER_OUTPUTS)
set(SHADER_HEADER_CONTENT "#pragma once\n\n")
function(compile_shader NAME PROFILE)
    set(out "${HLSL_OUT}/${NAME}.hlsl.spirv.h")
    add_custom_command(
        OUTPUT "${out}"
        COMMAND ${DIRECTX_DXC_TOOL} -T ${PROFILE} -HV 2021 -all-resources-bound -spirv -fvk-use-dx-layout ${ARGN}
            -DMARATHON_RECOMP -E shaderMain -Fh "${out}" "${HLSL_IN}/${NAME}.hlsl" -Vn g_${NAME}_spirv
        DEPENDS "${HLSL_IN}/${NAME}.hlsl")
    set(SHADER_OUTPUTS ${SHADER_OUTPUTS} "${out}" PARENT_SCOPE)
    set(SHADER_HEADER_CONTENT "${SHADER_HEADER_CONTENT}#include \"gpu/shader/hlsl/${NAME}.hlsl.spirv.h\"\n" PARENT_SCOPE)
endfunction()
macro(compile_vertex_shader NAME)
    compile_shader(${NAME} vs_6_0 -fvk-invert-y)
endmacro()
macro(compile_pixel_shader NAME)
    compile_shader(${NAME} ps_6_0)
endmacro()

# The same list as upstream's MarathonRecomp/CMakeLists.txt.
file(STRINGS "${MR_SRC}/CMakeLists.txt" SHADER_CALLS REGEX "^compile_(vertex|pixel)_shader\\(")
foreach(call IN LISTS SHADER_CALLS)
    string(STRIP "${call}" call)
    cmake_language(EVAL CODE "${call}")
endforeach()
file(CONFIGURE OUTPUT "${APP_GENERATED}/gpu/shader/shaders.h" CONTENT "${SHADER_HEADER_CONTENT}" @ONLY)
add_custom_target(runtime_shaders ALL DEPENDS ${SHADER_OUTPUTS})

# ---------------------------------------------------------------------------
# Version information.
# ---------------------------------------------------------------------------
include("${MR_SRC}/version.cmake")
GenerateVersionSources(
    OUTPUT_DIR "${APP_GENERATED}"
    VERSION_TXT "${MR_SRC}/res/version.txt"
    H_TEMPLATE "${MR_SRC}/res/version.h.template"
    CXX_TEMPLATE "${MR_SRC}/res/version.cpp.template"
    BUILD_TYPE Release
    SHOW_GIT_INFO 0
    SHOW_BUILD_TYPE 0
)

# ---------------------------------------------------------------------------
# Embedded resources: upstream's BIN2C() calls, run with file_to_c.
# ---------------------------------------------------------------------------
set(RESOURCES_SOURCE_PATH "${MR_ROOT}/MarathonRecompResources")
set(RESOURCES_OUTPUT_PATH "${MR_SRC}/res")
set(RESOURCE_OUTPUTS)
function(BIN2C)
    cmake_parse_arguments(ARGS "" "TARGET_OBJ;SOURCE_FILE;DEST_FILE;ARRAY_NAME;COMPRESSION_TYPE" "" ${ARGN})
    if (NOT ARGS_DEST_FILE)
        set(ARGS_DEST_FILE "${ARGS_SOURCE_FILE}")
    endif()
    if (NOT ARGS_COMPRESSION_TYPE)
        set(ARGS_COMPRESSION_TYPE "none")
    endif()
    get_filename_component(dir "${ARGS_DEST_FILE}" DIRECTORY)
    add_custom_command(
        OUTPUT "${ARGS_DEST_FILE}.c" "${ARGS_DEST_FILE}.h"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${dir}"
        COMMAND $<TARGET_FILE:file_to_c> "${ARGS_SOURCE_FILE}" "${ARGS_ARRAY_NAME}" "${ARGS_COMPRESSION_TYPE}"
            "${ARGS_DEST_FILE}.c" "${ARGS_DEST_FILE}.h"
        DEPENDS file_to_c "${ARGS_SOURCE_FILE}")
    set(RESOURCE_OUTPUTS ${RESOURCE_OUTPUTS} "${ARGS_DEST_FILE}.c" PARENT_SCOPE)
endfunction()

# Indented ones too (the game icon's is inside if (APPLE)); skip macOS-only ones.
file(STRINGS "${MR_SRC}/CMakeLists.txt" BIN2C_CALLS REGEX "^[ \t]*BIN2C\\(")
foreach(call IN LISTS BIN2C_CALLS)
    string(STRIP "${call}" call)
    if (call MATCHES "MSL_|_mac\\.")
        continue()
    endif()
    # Upstream's calls are written for MarathonRecomp/, not this project.
    string(REPLACE "\${PROJECT_SOURCE_DIR}" "${MR_SRC}" call "${call}")
    cmake_language(EVAL CODE "${call}")
endforeach()
add_custom_target(resources ALL DEPENDS ${RESOURCE_OUTPUTS})
