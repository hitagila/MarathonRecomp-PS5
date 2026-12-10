#!/usr/bin/env bash
# MarathonRecomp for PS5: builds the native title PPSA90606 from upstream
# MarathonRecomp, this port's patches and sources, and your own game files.
#
#   ./build.sh all <game folder>   everything below, in order
#   ./build.sh prepare             fetch upstream's submodules and apply patches/
#   ./build.sh deps                build the PS5 toolchain, RADV and FFmpeg (once)
#   ./build.sh codegen <game>      recompile the game: <game> holds default.xex and
#                                  xenon/archives/shader.arc (your "game" folder)
#   ./build.sh title [configure]   build eboot.bin
#   ./build.sh package             assemble out/PPSA90606 and out/PPSA90606.zip
#   ./build.sh upload              send out/PPSA90606 to the PS5 (ftpsrv, $PS5_IP)
#   ./build.sh log                 fetch marathon.log from the PS5 into out/
#
# Linux or WSL (Ubuntu 24.04), run as root (bind mounts). See README.md.
set -euo pipefail

title_id=PPSA90606
repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)

# The PS5 tools break on spaces in paths: work from a bind mount if needed.
if [[ $repo == *" "* ]]; then
    mnt=/opt/marathonrecomp-ps5
    mkdir -p "$mnt"
    mountpoint -q "$mnt" || mount --bind "$repo" "$mnt"
    exec bash "$mnt/build.sh" "$@"
fi

mr=$repo/marathonrecomp
out=$repo/out
export MR_PS5_DEPS=${MR_PS5_DEPS:-$repo/deps}
PS5_IP=${PS5_IP:-}
PS5_FTP_PORT=${PS5_FTP_PORT:-2121}

die() { echo "build.sh: $*" >&2; exit 1; }

# Applies a patch once: skipped when it is already applied.
apply_patch() {
    local dir=$1 patch=$2
    if git -C "$dir" apply --reverse --check "$patch" 2>/dev/null; then
        echo "  $(basename "$patch"): already applied"
    else
        git -C "$dir" apply --whitespace=nowarn "$patch"
        echo "  $(basename "$patch"): applied"
    fi
}

cmd_prepare() {
    echo "== prepare"
    git -C "$repo" submodule update --init marathonrecomp
    # Every upstream submodule but vcpkg: the PS5 build doesn't use it.
    git -C "$mr" -c submodule.thirdparty/vcpkg.update=none submodule update --init --recursive
    apply_patch "$mr" "$repo/patches/marathonrecomp.patch"
    apply_patch "$mr/thirdparty/SDL" "$repo/patches/SDL.patch"
    apply_patch "$mr/thirdparty/plume" "$repo/patches/plume.patch"
}

cmd_deps() {
    echo "== deps (into $MR_PS5_DEPS)"
    bash "$repo/tools/setup-deps.sh"
    bash "$repo/tools/build-ffmpeg.sh"
}

cmd_codegen() {
    local game=${1:-}
    local private=$mr/MarathonRecompLib/private
    echo "== codegen"
    if [[ -n $game ]]; then
        [[ -f $game/default.xex ]] || die "no default.xex in $game (give the game's \"game\" folder)"
        cp "$game/default.xex" "$private/"
        cp "$game/xenon/archives/shader.arc" "$game/xenon/archives/shader_lt.arc" "$private/"
    fi
    for f in default.xex shader.arc shader_lt.arc; do
        [[ -f $private/$f ]] || die "missing $private/$f: run ./build.sh codegen <game folder>"
    done

    local build=$out/codegen
    if [[ ! -f $build/build.ninja ]]; then
        CC=clang-18 CXX=clang++-18 cmake -S "$repo/codegen" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release
    fi
    # Only the generated files: the game code is compiled by the PS5 build.
    local lib=MarathonRecompLib/generated
    local targets=("$lib/ppc/ppc_recomp_shared.h" "$lib/ppc/ppc_func_mapping.cpp"
                   "$lib/shader/shader_cache.cpp" "$lib/shader/shader_cache.h")
    for i in $(seq 0 145); do targets+=("$lib/ppc/ppc_recomp.$i.cpp"); done
    ninja -C "$build" "${targets[@]}" runtime_shaders resources
}

cmd_title() {
    echo "== title"
    local build=$out/build/ps5-title
    [[ -x $MR_PS5_DEPS/PS5_Vulkan/build/host/ps5-native-tool ]] ||
        die "PS5 dependencies aren't built: run ./build.sh deps"
    export LLVM_CONFIG=/usr/bin/llvm-config-18
    export CC=clang-18 CXX=clang++-18   # host compilers; the toolchain file sets the PS5 ones

    # The temperature helper payload (tempd), embedded in the title as a header.
    local sdk=$MR_PS5_DEPS/PS5_Vulkan/.deps/native/ps5-payload-sdk
    mkdir -p "$build/generated"
    if [[ ! -f $build/generated/tempd_elf.h || $repo/tempd/main.c -nt $build/generated/tempd_elf.h ]]; then
        "$sdk/bin/prospero-clang" -Wall -Werror -O2 -o "$build/generated/tempd.elf" "$repo/tempd/main.c" -lkernel_sys
        "$sdk/bin/prospero-strip" "$build/generated/tempd.elf"
        (cd "$build/generated" && xxd -i -n g_tempdElf tempd.elf > tempd_elf.h.tmp && mv tempd_elf.h.tmp tempd_elf.h)
    fi

    if [[ ${1:-} == configure || ! -f $build/build.ninja ]]; then
        cmake -S "$repo/ps5" -B "$build" -G Ninja \
            -DCMAKE_TOOLCHAIN_FILE="$repo/toolchain/ps5-title.toolchain.cmake" \
            -DCMAKE_BUILD_TYPE=Release \
            -DMARATHON_GENERATED_BUILD_DIR="$out/codegen"
    fi
    cmake --build "$build" --target MarathonRecomp --parallel "$(nproc)"
    ls -l "$build/MarathonRecomp.elf" "$build/eboot.bin"
}

cmd_package() {
    echo "== package"
    local build=$out/build/ps5-title pv=$MR_PS5_DEPS/PS5_Vulkan dest=$out/$title_id
    [[ -f $build/eboot.bin ]] || die "no eboot.bin: run ./build.sh title"
    (cd "$pv/runtime" && sha256sum --check --strict --quiet libc.prx.sha256)
    rm -rf "$dest" "$dest.zip"
    mkdir -p "$dest/sce_module" "$dest/sce_sys"
    cp "$build/eboot.bin" "$dest/eboot.bin"
    cp "$pv/runtime/libc.prx" "$dest/sce_module/"
    cp "$repo/title/sce_sys/param.json" "$dest/sce_sys/param.json"
    python3 - "$mr/MarathonRecompResources/images/game_icon.png" "$dest/sce_sys/icon0.png" <<'EOF'
import sys
from PIL import Image
Image.open(sys.argv[1]).convert("RGB").resize((512, 512), Image.LANCZOS).save(sys.argv[2])
EOF
    # Home screen background: title/pic0.png as BC7 DDS (slow, so cached in out/).
    if [[ ! -f $out/pic0.dds || $repo/title/pic0.png -nt $out/pic0.dds ]]; then
        python3 "$repo/title/make_bc7_dds.py" "$repo/title/pic0.png" "$out/pic0.dds"
    fi
    cp "$out/pic0.dds" "$dest/sce_sys/pic0.dds"
    cp "$out/pic0.dds" "$dest/sce_sys/pic1.dds"
    (cd "$out" && zip -qr "$title_id.zip" "$title_id")
    ls -la "$dest" "$dest/sce_sys" "$dest/sce_module" "$dest.zip"
}

need_ip() { [[ -n $PS5_IP ]] || die "set PS5_IP to the console's address (ftpsrv on port $PS5_FTP_PORT)"; }

cmd_upload() {
    need_ip
    local dest=$out/$title_id dir=/data/homebrew/$title_id
    [[ -f $dest/eboot.bin ]] || die "nothing to upload: run ./build.sh package"
    # Replace only the title's own files: user/ (settings, saves), the shader
    # cache and marathon.log stay. eboot.bin and param.json go up last.
    lftp -e "set net:max-retries 3; set net:timeout 30; mkdir -p $dir/sce_sys; mkdir -p $dir/sce_module; \
        put -O $dir/sce_module '$dest/sce_module/libc.prx'; put -O $dir/sce_sys '$dest/sce_sys/icon0.png'; \
        put -O $dir/sce_sys '$dest/sce_sys/pic0.dds'; put -O $dir/sce_sys '$dest/sce_sys/pic1.dds'; \
        put -O $dir '$dest/eboot.bin'; put -O $dir/sce_sys '$dest/sce_sys/param.json'; \
        cls -l $dir; bye" "ftp://$PS5_IP:$PS5_FTP_PORT"
}

cmd_log() {
    need_ip
    mkdir -p "$out"
    lftp -e "set net:timeout 20; set xfer:clobber on; get /data/homebrew/$title_id/marathon.log -o $out/marathon.log; bye" \
        "ftp://$PS5_IP:$PS5_FTP_PORT"
    echo "$out/marathon.log"
}

case ${1:-} in
    prepare) cmd_prepare ;;
    deps)    cmd_deps ;;
    codegen) cmd_codegen "${2:-}" ;;
    title)   cmd_title "${2:-}" ;;
    package) cmd_package ;;
    upload)  cmd_upload ;;
    log)     cmd_log ;;
    all)
        [[ -n ${2:-} ]] || die "usage: ./build.sh all <game folder>"
        cmd_prepare
        [[ -x $MR_PS5_DEPS/PS5_Vulkan/build/host/ps5-native-tool && -f $MR_PS5_DEPS/ffmpeg-ps5/lib/libavcodec.a ]] || cmd_deps
        cmd_codegen "$2"
        cmd_title configure
        cmd_package ;;
    *) sed -n '2,15p' "$0" | sed 's/^# \{0,1\}//'; exit 1 ;;
esac
