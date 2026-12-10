# Third-party licences

The port itself is GPL-3.0, like MarathonRecomp (see `../LICENSE`). These are the
licences of what the PS5 title is built from or links into `eboot.bin`:

| Component | Licence | File |
|---|---|---|
| MarathonRecomp (sonicnext-dev) | GPL-3.0 | `MarathonRecomp.txt` |
| XenonRecomp, XenosRecomp (hedge-dev) | MIT | `XenonRecomp.txt`, `XenosRecomp.txt` |
| SIMDe | MIT | `simde.txt` |
| smol-v | MIT / Public domain | `smol-v.txt` |
| SDL 3, SDL_mixer | zlib | `SDL.txt`, `SDL_mixer.txt` |
| plume (renderer) | MIT | `plume.txt` |
| Dear ImGui, ImPlot | MIT | `imgui.txt`, `implot.txt` |
| nlohmann/json | MIT | `nlohmann-json.txt` |
| magic_enum | MIT | `magic_enum.txt` |
| stb | MIT / Public domain | `stb.txt` |
| unordered_dense | MIT | `unordered_dense.txt` |
| concurrentqueue | Simplified BSD / Boost | `concurrentqueue.txt` |
| ddspp | MIT | `ddspp.txt` |
| o1heap | MIT | in `marathonrecomp/thirdparty/o1heap/o1heap.h` |
| FFmpeg (built LGPL-only) | LGPL-2.1-or-later | `FFmpeg.txt` |
| Mesa (RADV, via PS5_Mesa) | MIT | `Mesa.txt` |
| PS5_Vulkan (title tooling, libc.prx) | GPL-3.0 | `PS5_Vulkan.txt` |
| PS5_PayloadSDK | GPL-3.0 | `PS5_PayloadSDK.txt` |
| `title/make_bc7_dds.py` (from the Sonic Dream Team PS5 port) | LGPL-2.1-or-later | `FFmpeg.txt` (same licence text) |

Sonic the Hedgehog (2006) is © SEGA. No game data is part of this repository.
