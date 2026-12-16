# Third-party notices

NFS Underground 2 for Mac (GPL-3.0-or-later, `LICENSE`) is built on the work below. The installer ships the license text of
each project that has a license file in `Contents/Resources/kit/licenses/`. nfsu1-sw and nfsu2-ios have none upstream, so
there is nothing to ship for them (see the table). Nothing of reUndr-ps5 is copied: only the idea of checking the
executable by its section digests was used, so there is no text to ship for it either. Since 0.2.0 the engine, the
overlay, the installer and the tools are those of the NFS Underground port (`nfsu-xbox-port` `e5b7d5d`, same authors,
MIT where it is its own code); the rows below say what each project gives through it.

| Project | What it gives | Where | License |
|---|---|---|---|
| [nfsu1-sw](https://github.com/antoxa2584x/nfsu1-sw) by antoxa2584x (a fork of [nfsu2-sw](https://github.com/antoxa2584x/nfsu2-sw), the base of this port's 0.1.x) | how the game is recompiled, and the lifter and runtime fixes in `engine/xboxrecomp`. The game's hooks (`engine/src/nfsu2_*`), and the guest kernel and timing code in `engine/xboxrecomp/src/kernel` and `src/platform`, were written in 2026 and are MIT. Nothing of nfsu2-sw's own code (`recomp_manual.c`, its seeds' notes) is left | `engine/xboxrecomp` (through NFSU1, from `d597e08f`), the kit | no license file upstream; what remains is used here under this project's GPL-3.0-or-later, with credit (see `NOTICE`) |
| [nfsu2-ios](https://github.com/myUdav4iik/nfsu2-ios) by myUdav4iik | generic engine changes applied to NFSU1's `engine/xboxrecomp` in 2026-11, as far as they remain. Its Apple host and Metal renderer were replaced in 2026-12 and are not in this repository | `engine/xboxrecomp`, the kit's objects | no license file upstream; as above |
| [xboxrecomp](https://github.com/sp00nznet/xboxrecomp) by sp00nz | the Xbox lifter (Python) and runtime: kernel (the case-insensitive path lookup in `kernel_path.c` is from `8f6c290c`), audio, input, USB (the OHCI model and pad; their two-pad, hotplug, bus-address, done-queue, macOS register-route and pad-script parts and `usb_pad_core`/`ohci_core` were written by NFSU1's authors in 2026-12, MIT), the pushbuffer executor (`nv2a_pb_exec.c`, `nv2a_pb_scan.c`, `nv2a_backend.h`; what other ports had added there was written again in 2026-12, MIT, with the vertex-program interpreter `nv2a_vsh.c` and `nv2a_vtx.c`) | the kit's `lift/` and libraries | MIT |
| [xemu](https://github.com/xemu-project/xemu) | the APU (MCPX audio) and its type shim inside xboxrecomp | the kit's libraries (relinked on the player's Mac) | LGPL-2.1-or-later |
| [reUndr-ps5](https://github.com/bystritskiy/reUndr-ps5) by bystritskiy | the idea of the disc check by section digests (this game's reference values are this port's own, read from the USA disc) | `mac/xbe_check.py` (written for this port) | MIT |
| [Dear ImGui](https://github.com/ocornut/imgui) 1.92.9 by Omar Cornut | the settings overlay's drawing, Metal backend | `overlay/third_party/imgui` | MIT |
| [nfsu1-android](https://github.com/cherepavel/nfsu1-android) by cherepavel | ideas behind the flip-retire read under the interrupt locks, the KeSetTimer race fix, the interrupt-hold guard and PulseEvent (written from behaviour descriptions) | `engine/xboxrecomp/src/kernel` | GPL-3.0-or-later (as stated in their README) |
| [Roboto](https://fonts.google.com/specimen/Roboto) Medium | the settings overlay's font, compiled in | `overlay/fonts` | Apache-2.0 |
| [Capstone](https://github.com/capstone-engine/capstone) | the x86 disassembler the lifter uses | the kit's `py/capstone` | BSD-3-Clause |
| [SDL3](https://github.com/libsdl-org/SDL) 3.4.16 | window, input, gamepads, sound | `libSDL3.dylib` | Zlib |
| [sdl2-compat](https://github.com/libsdl-org/sdl2-compat) 2.32.74 | SDL2's API on SDL3 (the runtime is written against SDL2) | `libSDL2-2.0.0.dylib` | Zlib |

No longer used (0.1.x only, removed in 0.2.0): NFSU2Deadware by LeoDeadware (MIT; engine patches, kit builder, import
and icon scripts), nfsu2-ios's Apple host and Metal renderer, nfsu2-sw's hand-written overrides, SpeedBreaker's menu design
(the settings menu is now the porting kit's).
