#!/usr/bin/env bash
# One-time setup of the PS5 title dependencies, all inside $MR_PS5_DEPS
# (build.sh sets it; deps/ in the repo by default):
#   PS5_PayloadSDK  mihawk-99/PS5_PayloadSDK   (SDK fork with the PS5 platform layer)
#   PS5_Mesa        mpereiraesaa/PS5_Mesa      (RADV for the PS5)       @ 01d7057
#   PS5_Vulkan      mpereiraesaa/PS5_Vulkan    (title tooling, RADV link recipe, libc.prx) @ 27f6d61
# then builds RADV, the title converter (ps5-native-tool) and libc.prx.
#
#   ./build.sh deps
#
# Needs clang-18/20/22, lld-22, llvm-20 with libclc and llvm-spirv-20, meson
# (pipx) and the usual build tools in WSL.
set -euo pipefail
tools=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
deps=${MR_PS5_DEPS:-$tools/../deps}
mkdir -p "$deps"

# Clone one commit of a repository (no full history: Mesa's is huge).
fetch() {
    local url=$1 dir=$2 rev=$3
    if [[ -d $dir/.git ]] && git -C "$dir" cat-file -e "$rev^{commit}" 2>/dev/null; then
        git -C "$dir" checkout -q "$rev"
        return
    fi
    mkdir -p "$dir"
    git -C "$dir" init -q
    git -C "$dir" remote add origin "$url" 2>/dev/null || true
    git -C "$dir" fetch -q --depth 1 origin "$rev"
    git -C "$dir" checkout -q FETCH_HEAD
}

fetch https://github.com/mpereiraesaa/PS5_Vulkan.git "$deps/PS5_Vulkan" 27f6d6174891abf027ecb41cf44dfa91720ad215
fetch https://github.com/mpereiraesaa/PS5_Mesa.git "$deps/PS5_Mesa" 01d70579b8d410d6a482e36c6f184798ae4c83ad
# PS5_Vulkan pins the SDK fork revision it exports with git archive.
sdk_rev=$(sed -n 's/^sdk_revision=//p' "$deps/PS5_Vulkan/tools/setup-native-dependencies.sh")
fetch https://github.com/mihawk-99/PS5_PayloadSDK.git "$deps/PS5_PayloadSDK" "$sdk_rev"

export PATH="$HOME/.local/bin:$PATH"
export LLVM_CONFIG=/usr/bin/llvm-config-18   # the PS5 target's compiler is clang 18

cd "$deps/PS5_Vulkan"
bash tools/setup-native-dependencies.sh
MESON="$tools/meson-llvm20" bash tools/build-radv.sh release
ls -l .deps/native/radv-release/lib/

tool=build/host/ps5-native-tool
if [[ ! -x $tool ]]; then
    zlib_root=.deps/native/zlib/root
    mkdir -p "$(dirname "$tool")"
    clang++-18 -std=c++20 -O2 -I "$zlib_root/usr/include" \
        tooling/native/native_app_builder.cpp tooling/native/self_container.cpp \
        tooling/native/elf_object.cpp tooling/native/sce_module_writer.cpp \
        "$zlib_root/usr/lib/libz.a" -o "$tool"
fi
[[ -f runtime/libc.prx ]] || bash tools/rebuild-libc.sh
(cd runtime && sha256sum --check --strict libc.prx.sha256)
echo "setup-deps done"
