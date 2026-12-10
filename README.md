# MarathonRecomp for PS5

A native PS5 port of [MarathonRecomp](https://github.com/sonicnext-dev/MarathonRecomp), the static recompilation of *Sonic the Hedgehog* (2006) for Xbox 360. It runs as a PS5 title (`PPSA90606`) with Vulkan through RADV, and you launch it from the home screen like any other game.

**No game files are included.** You need your own copy of the game, installed with MarathonRecomp's PC installer. The release's `eboot.bin` contains code recompiled from the game, so keep this repository private.

### PS5 defaults

| Setting | Value |
|---|---|
| Output resolution | 2560×1440 at 100% scale, scaled to the 4K video mode |
| Anti-aliasing | 8x MSAA, with transparency anti-aliasing |
| Shadows | 8192 |
| Reflections | Full |
| Radial blur | Enhanced |
| Cutscene aspect ratio | Unlocked |

You can change all of them in the game's options. They're saved in `/data/homebrew/PPSA90606/user/config.toml`.

### Debug overlay

Press **L3 + R3** to show or hide the overlay. It shows FPS, frame time, and CPU and SoC temperatures. A PS5 game can't read the temperatures itself, so the title sends a small helper (`tempd`) to the console's ELF loader on port 9021 while the overlay is on. Without an ELF loader, the temperatures show as `n/a`.

## Installing the release

You need a PS5 that can run homebrew, with:

- **ftpsrv** (port 2121) or another way to copy files to `/data`
- **ShadowMountPlus**, to put `/data/homebrew` titles on the home screen

Then:

1. **Install the game on a PC** with [MarathonRecomp's installer](https://github.com/sonicnext-dev/MarathonRecomp#installation), using your own copy of the game (the [dumping guide](https://github.com/sonicnext-dev/MarathonRecomp/blob/main/docs/DUMPING-en.md) explains how to get it). The installer makes a `game` folder, plus a `dlc` folder if you added DLC.
2. **Copy the game files to the PS5:**

   | From the PC install | To the PS5 |
   |---|---|
   | `game/` (contains `default.xex`, `xenon/`, `win32/`) | `/data/marathon/game/` |
   | `dlc/` (one folder per DLC, optional) | `/data/marathon/dlc/` |

3. **Copy the title:** unzip `PPSA90606.zip` from the release into `/data/homebrew/`, so that you have `/data/homebrew/PPSA90606/eboot.bin`.
4. **Add the tile** for `/data/homebrew/PPSA90606` with ShadowMountPlus, then launch it from the home screen.

The title keeps its settings and saves in `/data/homebrew/PPSA90606/user/`, and the log of the last run in `/data/homebrew/PPSA90606/marathon.log`. When you update the title, replace only `eboot.bin`, `sce_module/` and `sce_sys/`: your saves stay where they are.

## Building

Builds run on Linux or in WSL (Ubuntu 24.04), as root.

### Build tools

Ubuntu 24.04 has everything but LLVM 22, which comes from [apt.llvm.org](https://apt.llvm.org):

```sh
sudo install -d /etc/apt/keyrings
wget -qO- https://apt.llvm.org/llvm-snapshot.gpg.key | sudo tee /etc/apt/keyrings/apt.llvm.org.asc >/dev/null
echo "deb [signed-by=/etc/apt/keyrings/apt.llvm.org.asc] http://apt.llvm.org/noble/ llvm-toolchain-noble-22 main" | sudo tee /etc/apt/sources.list.d/llvm-22.list
sudo apt update
sudo apt install clang-18 lld-18 llvm-18 clang-20 llvm-20 libclang-20-dev libclang-cpp20-dev libclc-20-dev \
    llvm-spirv-20 libllvmspirvlib-20-dev clang-22 lld-22 llvm-22 cmake ninja-build git pkg-config bison flex \
    nasm glslang-tools python3-mako python3-pil python3-numpy zlib1g-dev libzstd-dev xxd zip unzip lftp pipx
sudo pipx install meson
```

### Build

```sh
git clone https://github.com/hitagila/MarathonRecomp-PS5.git
cd MarathonRecomp-PS5
sudo ./build.sh all "/path/to/your/game"
```

`/path/to/your/game` is the `game` folder from step 1 above. The game code is recompiled from your `default.xex` and its shaders. The result is `out/PPSA90606/` and `out/PPSA90606.zip`.

`all` runs these steps, which you can also run one at a time:

| Command | What it does |
|---|---|
| `./build.sh prepare` | Fetches upstream's submodules and applies `patches/` |
| `./build.sh deps` | Builds the PS5 SDK, RADV, the title tools and FFmpeg into `deps/` (once, slow) |
| `./build.sh codegen <game>` | Recompiles the game code and shaders into `out/codegen/` |
| `./build.sh title [configure]` | Builds `eboot.bin` |
| `./build.sh package` | Assembles `out/PPSA90606/` and the zip |
| `PS5_IP=… ./build.sh upload` | Copies the title to the console over FTP (keeps `user/`) |
| `PS5_IP=… ./build.sh log` | Fetches `marathon.log` into `out/` |

`deps` downloads PS5_Vulkan, PS5_Mesa, PS5_PayloadSDK and FFmpeg at pinned revisions, so the first build needs internet access. Set `MR_PS5_DEPS` to keep `deps/` somewhere else.

## Repository layout

| Path | Contents |
|---|---|
| `marathonrecomp/` | Upstream MarathonRecomp (submodule, pinned) |
| `patches/` | The port's changes to upstream, its SDL (PS5 audio driver) and plume (Vulkan) |
| `ps5/` | The title's CMake project and PS5 platform code: pad, threads, libc gaps, guest fixes |
| `tempd/` | The temperature helper payload for the debug overlay |
| `codegen/` | Runs upstream's code generators on your game files, without the desktop build |
| `toolchain/` | Compiler and linker wrappers for the PS5 title |
| `tools/` | Dependency setup (PS5 SDK, RADV, FFmpeg) |
| `title/` | `sce_sys/param.json`, and the home screen background `pic0.png` (converted to `pic0.dds`/`pic1.dds` by `make_bc7_dds.py`) |
| `LICENSES/` | Third-party licences |

## Credits

- [sonicnext-dev](https://github.com/sonicnext-dev) for MarathonRecomp, and [hedge-dev](https://github.com/hedge-dev) for XenonRecomp and XenosRecomp
- [mpereiraesaa](https://github.com/mpereiraesaa) for PS5_Vulkan and PS5_Mesa (RADV on the PS5)
- [mihawk-99](https://github.com/mihawk-99) for the PS5_PayloadSDK fork

## Licence

GPL-3.0, like MarathonRecomp: see [LICENSE](LICENSE). Third-party licences are in [LICENSES](LICENSES/README.md).

This project isn't affiliated with or endorsed by SEGA. *Sonic the Hedgehog* is a trademark of SEGA.
