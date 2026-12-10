# PS5 build of MarathonRecomp, as a native title (eboot.bin) with RADV Vulkan.
#
# toolchain/ps5-title.toolchain.cmake compiles with toolchain/ps5-clang and links with
# toolchain/ps5-title-link, which links RADV statically and fake-signs eboot.bin.
# Dependencies: tools/setup-deps.sh and tools/build-ffmpeg.sh (into deps/). Build: ../build.sh.
#
# Host tools (XenonRecomp, XenosRecomp, ...) are NOT built here. The recompiled game
# code comes from ../codegen, which runs them on your game files into out/codegen
# (see MARATHON_GENERATED_BUILD_DIR); the generated C++ is platform independent.

cmake_minimum_required(VERSION 3.20)
project(MarathonRecompPS5 C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(MR_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../marathonrecomp") # upstream, patched by build.sh
set(MR_THIRDPARTY "${MR_ROOT}/thirdparty")
set(MR_TOOLS "${MR_ROOT}/tools")

set(MARATHON_GENERATED_BUILD_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../out/codegen" CACHE PATH
    "Directory with the generated game code (../codegen's build directory)")
set(MR_LIB_GENERATED "${MARATHON_GENERATED_BUILD_DIR}/MarathonRecompLib/generated")
set(MR_APP_GENERATED "${MARATHON_GENERATED_BUILD_DIR}/MarathonRecomp/generated")

if (NOT EXISTS "${MR_LIB_GENERATED}/ppc/ppc_recomp.0.cpp")
    message(FATAL_ERROR "Generated game code not found in ${MR_LIB_GENERATED}. Run ./build.sh codegen first.")
endif()

# PS5 CPU is Zen 2.
add_compile_options(-march=znver2 -fno-strict-aliasing)

# ---------------------------------------------------------------------------
# MarathonRecompLib: the recompiled game code + shader cache.
# ---------------------------------------------------------------------------
file(GLOB MR_PPC_SOURCES "${MR_LIB_GENERATED}/ppc/*.cpp")

add_library(MarathonRecompLib STATIC
    ${MR_PPC_SOURCES}
    "${MR_LIB_GENERATED}/shader/shader_cache.cpp"
)
target_include_directories(MarathonRecompLib PUBLIC "${MR_LIB_GENERATED}")
target_include_directories(MarathonRecompLib PRIVATE "${MR_TOOLS}/XenonRecomp/thirdparty/simde")
target_compile_options(MarathonRecompLib PRIVATE -ffp-model=strict -Wno-everything)
target_precompile_headers(MarathonRecompLib PUBLIC "${MR_LIB_GENERATED}/ppc/ppc_recomp_shared.h")

option(MR_PS5_LIB_ONLY "Only build the recompiled game code (porting milestone)" OFF)
if (MR_PS5_LIB_ONLY)
    return()
endif()

# ---------------------------------------------------------------------------
# Third-party libraries (cross-compiled from the submodules).
# ---------------------------------------------------------------------------
set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)

# SDL3: built-in dummy video/audio drivers only (no PS5 backends exist yet).
set(SDL_SHARED OFF)
set(SDL_STATIC ON)
set(SDL_TEST_LIBRARY OFF)
set(SDL_TESTS OFF)
set(SDL_EXAMPLES OFF)
set(SDL_UNIX_CONSOLE_BUILD ON)
foreach(opt X11 WAYLAND KMSDRM OPENGL OPENGLES VULKAN RENDER GPU CAMERA DIALOG TRAY HIDAPI
            ALSA PULSEAUDIO PIPEWIRE JACK SNDIO OSS DBUS IBUS LIBUDEV LIBURING)
    set(SDL_${opt} OFF)
endforeach()
set(SDL_DUMMYVIDEO ON)
set(SDL_DUMMYAUDIO ON)
# The title toolchain's configure checks only compile, so "library exists"
# checks pass for libraries the PS5 doesn't have. FreeBSD's usbhid is one.
set(LIBUSBHID OFF CACHE INTERNAL "")
set(HAVE_USBHID OFF CACHE INTERNAL "")  # and with it the BSD joystick driver
add_subdirectory("${MR_THIRDPARTY}/SDL" sdl EXCLUDE_FROM_ALL)
# PS5 audio: an sceAudioOut driver added to SDL (src/audio/ps5).
target_sources(SDL3-static PRIVATE "${MR_THIRDPARTY}/SDL/src/audio/ps5/SDL_ps5audio.c")
target_compile_definitions(SDL3-static PRIVATE SDL_AUDIO_DRIVER_PS5=1)
# PS5 controller: ps5_pad.cpp feeds scePad into SDL's virtual-joystick driver.
# SDL only offers that driver with HIDAPI, which the title can't use, so add it directly.
target_sources(SDL3-static PRIVATE "${MR_THIRDPARTY}/SDL/src/joystick/virtual/SDL_virtualjoystick.c")
target_compile_definitions(SDL3-static PRIVATE SDL_JOYSTICK_VIRTUAL=1)

# SDL3_mixer: only the formats upstream uses (OGG via stb_vorbis, WAV).
set(SDLMIXER_DEPS_SHARED OFF)
set(SDLMIXER_VENDORED ON)
foreach(opt FLAC MOD MP3 MIDI OPUS WAVPACK GME SAMPLES TESTS INSTALL)
    set(SDLMIXER_${opt} OFF)
endforeach()
add_subdirectory("${MR_THIRDPARTY}/SDL_mixer" sdl_mixer EXCLUDE_FROM_ALL)

add_subdirectory("${MR_TOOLS}/XenonRecomp/thirdparty/fmt" fmt EXCLUDE_FROM_ALL)

set(ZSTD_BUILD_PROGRAMS OFF)
set(ZSTD_BUILD_SHARED OFF)
set(ZSTD_BUILD_STATIC ON)
set(ZSTD_BUILD_TESTS OFF)
set(ZSTD_MULTITHREAD_SUPPORT OFF)
add_subdirectory("${MR_TOOLS}/XenosRecomp/thirdparty/zstd/build/cmake" zstd EXCLUDE_FROM_ALL)

add_library(o1heap STATIC "${MR_THIRDPARTY}/o1heap/o1heap.c")
target_include_directories(o1heap PUBLIC "${MR_THIRDPARTY}/o1heap")

add_library(xxhash STATIC "${MR_TOOLS}/XenonRecomp/thirdparty/xxHash/xxhash.c")
target_include_directories(xxhash PUBLIC "${MR_TOOLS}/XenonRecomp/thirdparty/xxHash")

set(XR_THIRDPARTY "${MR_TOOLS}/XenonRecomp/thirdparty")
add_subdirectory("${XR_THIRDPARTY}/disasm" disasm EXCLUDE_FROM_ALL)
add_library(XenonUtils STATIC
    "${MR_TOOLS}/XenonRecomp/XenonUtils/disasm.cpp"
    "${MR_TOOLS}/XenonRecomp/XenonUtils/xex.cpp"
    "${MR_TOOLS}/XenonRecomp/XenonUtils/image.cpp"
    "${MR_TOOLS}/XenonRecomp/XenonUtils/xdbf_wrapper.cpp"
    "${MR_TOOLS}/XenonRecomp/XenonUtils/xex_patcher.cpp"
    "${MR_TOOLS}/XenonRecomp/XenonUtils/memory_mapped_file.cpp"
    "${XR_THIRDPARTY}/libmspack/libmspack/mspack/lzxd.c"
    "${XR_THIRDPARTY}/tiny-AES-c/aes.c"
)
target_compile_definitions(XenonUtils PRIVATE NOMINMAX)
target_include_directories(XenonUtils
    PUBLIC "${MR_TOOLS}/XenonRecomp/XenonUtils" "${XR_THIRDPARTY}/simde"
    PRIVATE "${XR_THIRDPARTY}/libmspack/libmspack/mspack" "${XR_THIRDPARTY}/tiny-AES-c" "${XR_THIRDPARTY}/TinySHA1")
target_link_libraries(XenonUtils PUBLIC disasm)

# ---------------------------------------------------------------------------
# The runtime (MarathonRecomp sources) as a PS5 payload.
# ---------------------------------------------------------------------------
set(MR_SRC "${MR_ROOT}/MarathonRecomp")

file(GLOB_RECURSE MR_RUNTIME_SOURCES CONFIGURE_DEPENDS
    "${MR_SRC}/*.cpp"
    "${MR_SRC}/res/*.c")

# Platform layers and desktop-only features replaced on PS5.
list(FILTER MR_RUNTIME_SOURCES EXCLUDE REGEX "/os/(win32|linux|macos)/")
list(FILTER MR_RUNTIME_SOURCES EXCLUDE REGEX "/apu/driver/(xaudio|avfoundation)")
list(FILTER MR_RUNTIME_SOURCES EXCLUDE REGEX "/install/update_checker\\.cpp$")      # libcurl
list(FILTER MR_RUNTIME_SOURCES EXCLUDE REGEX "/gpu/imgui/imgui_font_builder\\.cpp$") # msdf-atlas-gen + freetype

set(MR_IMGUI "${MR_THIRDPARTY}/imgui")
set(MR_RUNTIME_THIRDPARTY_SOURCES
    "${MR_IMGUI}/backends/imgui_impl_sdl3.cpp"
    "${MR_IMGUI}/imgui.cpp"
    "${MR_IMGUI}/imgui_demo.cpp"
    "${MR_IMGUI}/imgui_draw.cpp"
    "${MR_IMGUI}/imgui_tables.cpp"
    "${MR_IMGUI}/imgui_widgets.cpp"
    "${MR_THIRDPARTY}/implot/implot.cpp"
    "${MR_THIRDPARTY}/implot/implot_demo.cpp"
    "${MR_THIRDPARTY}/implot/implot_items.cpp"
    "${MR_TOOLS}/XenosRecomp/thirdparty/smol-v/source/smolv.cpp"
)
set_source_files_properties(${MR_RUNTIME_THIRDPARTY_SOURCES} PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
file(GLOB MR_RES_C_SOURCES "${MR_SRC}/res/*.c" "${MR_SRC}/res/*/*.c" "${MR_SRC}/res/*/*/*.c")
set_source_files_properties(${MR_RES_C_SOURCES} PROPERTIES SKIP_PRECOMPILE_HEADERS ON)

add_executable(MarathonRecomp
    ${MR_RUNTIME_SOURCES}
    ${MR_RUNTIME_THIRDPARTY_SOURCES}
    "${MR_APP_GENERATED}/version.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/ps5_stubs.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/ps5_title.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/ps5_libc_compat.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/ps5_pad.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/ps5_thread_atexit.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/ps5_temps.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/ps5_guest_patches.cpp"
    "${MR_THIRDPARTY}/plume/plume_vulkan.cpp"
)
set_source_files_properties("${MR_THIRDPARTY}/plume/plume_vulkan.cpp" PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/ps5_libc_compat.c" "${CMAKE_CURRENT_SOURCE_DIR}/ps5_thread_atexit.c" PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
set_target_properties(MarathonRecomp PROPERTIES OUTPUT_NAME "MarathonRecomp" SUFFIX ".elf")

target_compile_definitions(MarathonRecomp PRIVATE
    SDL_MAIN_HANDLED
    MARATHON_RECOMP_PS5
    "GAME_INSTALL_DIRECTORY=\"/data/marathon\""
    MARATHON_TITLE_ID="PPSA90606")

target_compile_options(MarathonRecomp PRIVATE
    "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-include ${CMAKE_CURRENT_SOURCE_DIR}/compat/ps5_compat.h>"
    -ffp-model=strict
    -Wno-switch -Wno-unused-function -Wno-unused-variable -Wno-unused-but-set-variable
    -Wno-void-pointer-to-int-cast -Wno-int-to-void-pointer-cast -Wno-invalid-offsetof
    -Wno-null-arithmetic -Wno-null-conversion -Wno-tautological-undefined-compare
    -Wno-deprecated-declarations -Wno-nonportable-include-path)

target_include_directories(MarathonRecomp PRIVATE
    "${MR_SRC}"
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_BINARY_DIR}/generated" # tempd_elf.h, made by build-title.sh
    "${MR_SRC}/api"
    "${MR_APP_GENERATED}"
    "${MR_THIRDPARTY}/concurrentqueue"
    "${MR_THIRDPARTY}/ddspp"
    "${MR_IMGUI}"
    "${MR_THIRDPARTY}/implot"
    "${MR_THIRDPARTY}/json/include"
    "${MR_THIRDPARTY}/magic_enum/include"
    "${MR_THIRDPARTY}/stb"
    "${MR_THIRDPARTY}/unordered_dense/include"
    "${MR_THIRDPARTY}/plume"
    "${MR_THIRDPARTY}/plume/contrib/volk"
    "${MR_THIRDPARTY}/plume/contrib/Vulkan-Headers/include"
    "${MR_THIRDPARTY}/plume/contrib/VulkanMemoryAllocator/include"
    "${MR_THIRDPARTY}/ffmpeg-core/include"
    "${MR_THIRDPARTY}/nativefiledialog-extended/src/include"
    "${MR_THIRDPARTY}/msdf-atlas-gen"
    "${MR_THIRDPARTY}/msdf-atlas-gen/msdfgen"
    "${MR_TOOLS}/bc_diff"
    "${MR_TOOLS}/XenosRecomp/thirdparty/smol-v/source"
    "${XR_THIRDPARTY}/tomlplusplus/include"
)

target_link_libraries(MarathonRecomp PRIVATE
    # FFmpeg n8.1.2 + xmaframes, built by build-ffmpeg.sh (XMA audio, WMV movies)
    "${MR_PS5_DEPS}/ffmpeg-ps5/lib/libavformat.a"
    "${MR_PS5_DEPS}/ffmpeg-ps5/lib/libavcodec.a"
    "${MR_PS5_DEPS}/ffmpeg-ps5/lib/libswscale.a"
    "${MR_PS5_DEPS}/ffmpeg-ps5/lib/libswresample.a"
    "${MR_PS5_DEPS}/ffmpeg-ps5/lib/libavutil.a"
    MarathonRecompLib
    XenonUtils
    fmt::fmt
    libzstd_static
    o1heap
    xxhash
    SDL3_mixer::SDL3_mixer
    SDL3::SDL3-static
)
# ps5-title-link links every system library stub of the SDK itself.
# A title must never exit (see ps5_title.cpp).
target_link_options(MarathonRecomp PRIVATE -Wl,--wrap=exit,--wrap=_Exit,--wrap=_exit)

target_precompile_headers(MarathonRecomp PRIVATE "${MR_SRC}/stdafx.h")
