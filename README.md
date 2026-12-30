# KlotOR

A clean-room, native 64-bit modern reimplementation of the Odyssey Engine for *Star Wars: Knights of the Old Republic II — The Sith Lords* (KotOR 2), written in **Blood (`0.0.23`)** with a thin C11 FFI host (`c_host/`) wrapping **SDL3 (`SDL_GPU`)**.

## Design Principles

- **Zero copyrighted assets:** KlotOR ships no game data. Point it at your own legally owned KotOR 2 installation (Steam Linux/macOS Aspyr `steamassets/`, Steam Windows, GOG, or CD).
- **Non-destructive VFS & TSLRCM support:** Mounts your base install and mod directories (including Steam Workshop **TSLRCM `485537937`**) read-only in priority order without modifying your Steam folder.
- **Strict clean-room (MIT/Apache-2.0 compatible):** All code is authored from scratch from official Aurora Engine specifications, public format documentation, empirical asset inspection, and REA verification.
- **Modern display & engine hygiene:** Native widescreen/ultrawide rendering via `SDL_GPU` (Vulkan/Metal/D3D12), decoupled render vs. simulation timing, and faithful KotOR 2 look and `.gui` support.

## Quick Start

```sh
blood check
blood test
blood build -o klotor

./klotor verify --game "/path/to/Knights of the Old Republic II"
./klotor view --module 101per
```
