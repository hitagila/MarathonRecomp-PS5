# CMake toolchain for the Sonic 2006 PS5 title (native eboot.bin with RADV).
# Compiles with ps5-clang and links executables with ps5-title-link.
# Dependencies come from tools/setup-deps.sh and tools/build-ffmpeg.sh.

# Dependencies (tools/setup-deps.sh): $MR_PS5_DEPS, or deps/ next to this folder.
if (DEFINED ENV{MR_PS5_DEPS})
    set(MR_PS5_DEPS "$ENV{MR_PS5_DEPS}" CACHE PATH "")
else()
    get_filename_component(_mr_deps "${CMAKE_CURRENT_LIST_DIR}/../deps" ABSOLUTE)
    set(MR_PS5_DEPS "${_mr_deps}" CACHE PATH "")
endif()
set(MR_PS5_SDK "${MR_PS5_DEPS}/PS5_Vulkan/.deps/native/ps5-payload-sdk" CACHE PATH "")

set(PS5 TRUE)
set(PROSPERO TRUE)

# FreeBSD 11 based kernel on Zen 2. FreeBSD gives UNIX; PS5 code checks __PROSPERO__ first.
set(CMAKE_SYSTEM_NAME FreeBSD)
set(CMAKE_SYSTEM_VERSION 11)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(CMAKE_CROSSCOMPILING TRUE)

set(CMAKE_SYSROOT "${MR_PS5_SDK}/target")
set(CMAKE_FIND_ROOT_PATH "${MR_PS5_SDK}/target")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

set(CMAKE_C_COMPILER "${CMAKE_CURRENT_LIST_DIR}/ps5-clang")
set(CMAKE_CXX_COMPILER "${CMAKE_CURRENT_LIST_DIR}/ps5-clang++")
set(CMAKE_ASM_COMPILER "${CMAKE_CURRENT_LIST_DIR}/ps5-clang")
set(CMAKE_AR "${MR_PS5_SDK}/bin/llvm-ar" CACHE FILEPATH "")
set(CMAKE_RANLIB "${MR_PS5_SDK}/bin/llvm-ranlib" CACHE FILEPATH "")
set(CMAKE_C_COMPILER_AR "${CMAKE_AR}" CACHE FILEPATH "")
set(CMAKE_CXX_COMPILER_AR "${CMAKE_AR}" CACHE FILEPATH "")
set(CMAKE_C_COMPILER_RANLIB "${CMAKE_RANLIB}" CACHE FILEPATH "")
set(CMAKE_CXX_COMPILER_RANLIB "${CMAKE_RANLIB}" CACHE FILEPATH "")

# Configure checks only compile; only the title link knows how to link.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(_mr_link "${CMAKE_CURRENT_LIST_DIR}/ps5-title-link")
set(CMAKE_C_LINK_EXECUTABLE "${_mr_link} <OBJECTS> -o <TARGET> <LINK_LIBRARIES> <LINK_FLAGS>")
set(CMAKE_CXX_LINK_EXECUTABLE "${_mr_link} <OBJECTS> -o <TARGET> <LINK_LIBRARIES> <LINK_FLAGS>")
