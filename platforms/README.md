# Building for handhelds

Builds the native version for Linux handhelds inside a container with the right cross-compiler, then packs it into an archive for the device. Podman and Docker both work, whichever the toolchain's Makefile calls.

    ./platforms/cross_build.sh          # every target in platforms.txt
    ./platforms/cross_build.sh a64      # only this one

| Target | Devices | Package |
|---|---|---|
| `RG35XX a64` | RG35XX family (Allwinner H700) and TrimUI Brick (A133P), with muOS | `build/platforms/nocturnia_rg35xx_muos.zip` |

## Setting up

1. Clone the AArch64 toolchain: [x55toolchain](https://github.com/psiroki/x55toolchain.git).
2. Create `platforms/platforms.txt` with one line per target, in the form `<TAG> <SUFFIX> <TOOLCHAIN_DIR>`:

       RG35XX a64 /path/to/cloned/x55toolchain

`platforms.txt` is git-ignored because it contains paths on your computer.

- **`TAG`** becomes a CMake option: `-DRG35XX=ON`.
- **`SUFFIX`** names the build directory: `build/platforms/a64`.
- **`TOOLCHAIN_DIR`** holds the toolchain's Makefile. It needs a `shell` target that runs `DOCKER_CMD` in the container, with `WORKSPACE_DIR` mounted at `/workspace`.

## What happens

1. `cross_build.sh` starts the container for each target.
2. In it, `internal_build_helper.sh` runs CMake and Ninja. The program lands in `build/platforms/<SUFFIX>/target/nocturnia`.
3. Back outside, the Makefile in `packers/<TAG>-<SUFFIX>` packs it.

The container is based on an old Debian so that the program runs on old systems. It has CMake 3.13.4, Ninja 1.8.2, gcc 8.3 and SDL 2.0.9, so `CMakeLists.txt` and the code in `native/` can't use anything newer.

## On the device

The archive holds `ROMS/PORTS/Nocturnia.sh`, which starts the game, and `ports/nocturnia/`, the game itself. Both folders go in the root of the SD card. Anything the program prints ends up in `ports/nocturnia/log.txt`: slow frames as they happen, the speed and graphics settings each time you pause, and when you quit, a summary of the frame times and what they were spent on. The player's choices are in `settings.txt` next to it; delete it to get the defaults back.

The device's own SDL2 and SDL2_ttf are used. SDL2 has to offer OpenGL ES 3.0.
