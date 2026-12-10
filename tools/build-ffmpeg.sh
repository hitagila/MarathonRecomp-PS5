#!/usr/bin/env bash
# Builds FFmpeg for the PS5 title the way upstream's ffmpeg-core does for the
# desktop: FFmpeg n8.1.2 plus the xmaframes decoder patch, with only the
# decoders/demuxers/parsers MarathonRecomp uses. Static libraries go to
# $MR_PS5_DEPS/ffmpeg-ps5 (build.sh sets it; deps/ in the repo by default).
#
#   ./build.sh deps
set -euo pipefail
repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
src_root=$repo/marathonrecomp
tc=$repo/toolchain
deps=${MR_PS5_DEPS:-$repo/deps}
sdk=$deps/PS5_Vulkan/.deps/native/ps5-payload-sdk
src=$deps/ffmpeg-src
prefix=$deps/ffmpeg-ps5
tag=n8.1.2

if [[ ! -d $src/.git ]]; then
    git clone -q --depth 1 --branch "$tag" https://github.com/FFmpeg/FFmpeg.git "$src"
fi
# The xmaframes decoder patch is nested inside ffmpeg-core's vcpkg port patch.
if [[ ! -f $src/.xmaframes-applied ]]; then
    awk '/^\+\+\+ b\/ports\/ffmpeg\/0008-xmaframes.patch/{on=1; next}
         on && /^diff --git a\/ports/{exit}
         on && /^@@/{next}
         on {l = substr($0, 2); sub(/\r$/, "", l)
             if (l ~ /^@@/) hunk = 1
             else if (l ~ /^(diff --git|-- ?$)/) hunk = 0
             if (hunk && l == "") l = " "   # blank context lines lost their space
             print l}' "$src_root/thirdparty/ffmpeg-core/ffmpeg.patch" > "$src/xmaframes.patch"
    git -C "$src" apply --whitespace=nowarn xmaframes.patch
    touch "$src/.xmaframes-applied"
fi

build=$deps/ffmpeg-build
mkdir -p "$build"
cd "$build"
"$src/configure" \
    --prefix="$prefix" \
    --enable-cross-compile --target-os=freebsd --arch=x86_64 \
    --cc="$tc/ps5-clang" --cxx="$tc/ps5-clang++" --ld="$tc/configure-ld" \
    --ar="$sdk/bin/llvm-ar" --ranlib="$sdk/bin/llvm-ranlib" --nm=llvm-nm-18 \
    --enable-static --disable-shared --enable-pic \
    --disable-programs --disable-doc --disable-debug \
    --disable-avdevice --disable-avfilter --disable-network \
    --disable-autodetect --enable-pthreads --disable-x86asm --enable-runtime-cpudetect \
    --disable-everything \
    --enable-decoder=xmaframes,xma1,xma2,wmv3,wmav2,wmapro,theora,vorbis,h264,aac,flac,opus,mp3float,pcm_s16le,pcm_s24le,pcm_f32le \
    --enable-demuxer=asf,ogg,mov,wav,flac,mp3 \
    --enable-parser=vorbis,h264,aac,flac,opus,mpegaudio \
    --enable-protocol=file \
    --enable-swresample --enable-swscale
make -j"$(nproc)"
make install
ls -l "$prefix/lib"
