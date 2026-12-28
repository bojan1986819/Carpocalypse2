# Carpocalypse 2 – PS Vita port

<p align="center">
  <img src="packaging/icon_source.png" width="256" />
</p>

A native **PS Vita** port of *Carmageddon II: Carpocalypse Now* (1998), built on
the Carpocalypse 2 decompilation by
[Link4Electronics/Carpocalypse2](https://github.com/Link4Electronics/Carpocalypse2).
This fork's main focus is the Vita build (v1.3.2). Along the way it also continued
the decompilation, fixed a number of bugs in the game code, and extended the
PC (Windows) port; see [Changes in this fork](#changes-in-this-fork).

The repository and the release contain **no game data**. You need your own,
legally obtained copy of the PC game (for example the GOG release).

<img src="packaging/vita/screenshot.png" width="640" />

*The port at the PS Vita resolution (960x544, desktop build).*

## PS Vita

3D rendering runs on the Vita GPU through
[vitaGL](https://github.com/Rinnegatamante/vitaGL); input, audio and files go
through [SDL3](https://github.com/libsdl-org/SDL).

### Requirements

- A PS Vita or PS TV with HENkaku/Ensō and [VitaShell](https://github.com/TheOfficialFloW/VitaShell).
- `libshacccg.suprx` in `ur0:data/` (or `ur0:data/external/`). vitaGL needs it
  to compile the shaders on the console. Extract it with
  [ShaRKF00D](https://github.com/Rinnegatamante/ShaRKF00D) if you do not have it yet.
- The PC game's `DATA` and `MUSIC` folders (about 700 MB together).

### Installation

1. Download `carpocalypse2-vita-v1.3.2.vpk` from the [Releases](../../releases)
   page and install it with VitaShell.
2. Copy the game files from your PC install to the memory card so that you get:

   ```
   ux0:data/c2port/DATA/DATA.TWT      (and the rest of the DATA folder)
   ux0:data/c2port/MUSIC/Track02.ogg  ... Track08.ogg   (optional, in-game music)
   ```

   Upper/lower case of file and folder names does not matter.
3. Start **Carmageddon 2** from the LiveArea.

Settings, saved games and logs are kept in `ux0:data/c2port/`, so updating the
VPK keeps them.

### Controls

| Vita control | Driving | Menus |
|---|---|---|
| Left stick / D-pad left, right | Steering | Navigate |
| R | Accelerate | |
| L | Brake / reverse | |
| Cross | Handbrake | Confirm |
| Square | Hold to repair | |
| Circle | Recover | Back |
| Triangle | Change camera | |
| D-pad up | Use the selected power-up | Navigate |
| D-pad down | Next power-up | Navigate |
| Right stick left, right | Swing the camera round the car | |
| Right stick up, down | Zoom the camera in / out | |
| Select (tap) | Full-screen map | |
| Select + Square / Triangle / Circle | Buy armour / power / offence | |
| Start | Pause / options | Back |

The gearbox is automatic. Keep the game's default keyboard bindings: the Vita
buttons are mapped onto them.

### Vita options

Options > Graphics has four extra settings on the Vita:

- **FRAME RATE**: 60 FPS (default) or 30 FPS with steady pacing. In the 60 FPS
  mode distant cars and shadows get simpler while a scene is too heavy.
- **SCENERY CUTOFF**: draw distance 35 (default), 80, 100 or 120. Longer
  distances look better but lower the frame rate on the bigger tracks.
- **FPS COUNTER**: shows the frame rate under the speedometer while racing.
- **WIDE HUD**: on (default) spreads the HUD over the whole widescreen display and
  draws it in the display's own resolution, with a larger mini map. Off brings
  back the original 4:3 layout, which the full-screen map and network games
  always use.

The chase camera starts further back for long vehicles, and the zoom you leave
it at when a race ends is remembered for that vehicle (`CAMZOOM.CFG`).

### Known issues

- Loading a race still takes several seconds.
- Big crashes and scenes with many transparent objects can dip below 60 fps for
  a moment.
- Network play has not been tested between two machines with v1.3.2.

### Several CPU cores

Since v1.2 the game spreads its work over three CPU cores. If a problem looks
related to that, an empty file `MULTICORE.OFF` in `ux0:data/c2port/` switches
it off at the next start. Please mention in a bug report whether it helps.

### Reporting bugs

If the game freezes, it closes itself after about 20 seconds and the Vita
writes a crash dump to `ux0:data/`. Please attach that `.psp2dmp` file together
with `VITA_BOOT.LOG` and `DIAGNOST.TXT` from `ux0:data/c2port/` to the issue.

### Building the VPK

Requirements: [VitaSDK](https://vitasdk.org/) with SDL3, vitaShaRK,
libmathneon, SceShaccCgExt and libzip installed through `vdpm`, and a local
clone of [vitaGL](https://github.com/Rinnegatamante/vitaGL) at commit
`7635e3ceb3c52e34ca2e51d2281628d6c756a35b`.

From Linux or WSL:

```sh
export VITASDK=/path/to/vitasdk
export C2_VITAGL_SOURCE=/path/to/vitaGL
bash scripts/packaging/build-vitagl.sh   # applies scripts/packaging/vitagl-patches, builds vitaGL
bash scripts/packaging/build-vita.sh     # builds the VPK (C2_VITA_BUILD_DIR selects the build directory)
```

`scripts/packaging/make-vita-bundle.py <small.vpk> <game-folder> <with-data.vpk>`
builds a VPK that carries your own DATA and MUSIC and installs them on first
start. That package contains game files, so keep it to yourself and do not
share it.

Host-side checks for the Vita code live in `scripts/packaging/test-vita-*.py`
and `test-vitagl*.py`. Notes on the HUD text batching are in
[packaging/vita/glyph-batching.md](packaging/vita/glyph-batching.md).

### Changes since v1.3.1

- **Fixed a crash on the Carrier and Desert tracks**: the game could crash a few
  seconds after the start of a race.

### Changes since v1.3 (in v1.3.1)

- **Fixed a fatal error in long sessions**: after about 11 races without leaving
  the game, loading the next race stopped with "Unable to open file".

### Changes since v1.2 (in v1.3)

- **Widescreen HUD** over the whole width of the display, in its own resolution,
  with larger letters and a larger mini map (**WIDE HUD** in Options > Graphics).

### Changes since v1.1 (in v1.2)

- **60 fps**: the game now spreads its work over three CPU cores. In a
  scripted 40 second drive on each of the 30 tracks, 28 of them ran at 59.8
  fps or better, the other two at about 59. Short dips can still happen
  in big crashes.
- **Detail follows the load**: when the pictures are not ready in time,
  distant cars change to their simpler models earlier and distant shadows are
  left out until there is time again. An empty file
  `ux0:data/c2port/MULTICORE.OFF` switches this and the work on several cores
  off.
- **FRAME RATE**: 60 FPS is the default for new installations. The unlimited
  setting is gone, because the console could freeze above 60 fps; if you had
  chosen it, the game now runs at 60 FPS.
- **FPS counter**: shows the pictures that really reached the screen. The old
  one could read far above 60.
- **Closer to the original**: every decompiled function was compared with the
  original code once more. Corrected among others: opponents' pursuit, car
  crushing and parts coming off, pedestrian falls, moving platforms, flame
  sizes, car shadows in replays, and the camera after leaving the cockpit
  view.
- **Fixed**: 20 ms stalls when sounds started in a crash, and errors in the
  graphics library's memory handling.
- **Safer**: network messages, pictures and model files are checked before
  they are used.

### Changes since v1.0 (in v1.1)

- **Faster**: startup about 10.5 -> 3 s and race loading about 16.5 -> 6.5 s
  (sound bank and pedestrian animations from cache files, packed archives read
  without a card access per text line); the static track and the smashable
  scenery are drawn in a few big batches; fewer state changes and texture
  uploads per frame.
- **Fixed crashes and freezes**: a power-up state overflow, an endless
  shrapnel loop on ARM, an opponent teleport search that could loop forever, and memory leaks between
  races (action replay buffer, GL sub-pixelmaps).
- **Fixed gameplay bugs**: cars and pedestrians that could be driven through
  after an opponent's physics went invalid (NaN), wrong direction lines on the
  mini map, flickering skid marks, the loading screen not fitting the display.
- **Camera**: the right stick now swings the camera round the car and zooms;
  the chase camera adapts to the vehicle's size and remembers your zoom.
- Bigger power-up texts, keep-awake while playing, and many decompiled
  functions updated from the original project.

## Changes in this fork

Besides the Vita platform layer (`src/carma2/platform/sdl3/vita_*.c`), this
fork changes the shared game code and the PC port.

### Decompilation

Progress against the original `CARMA2_HW.EXE`, measured with
[reccmp](https://github.com/isledecomp/reccmp):

| | Original project (fork point) | This fork |
|---|---|---|
| Implemented functions | 3915 / 5162 (75.84%) | 4791 / 5162 (92.81%) |
| Accuracy | 60.72% | 87.93% |

<img width="50%" src="reccmp-report/progress.svg">

Decompiled functions were checked against the original executable with
reccmp, and many of them also with differential tests that run the original
and the decompiled function in an x86 emulator on the same random inputs and
compare the results. That test tooling is not part of this repository.

### Bug fixes in the game code

Bugs found while playtesting, fixed in the shared code (so they apply to the PC
build too). Most were mistakes in the decompiled code; the ones marked
*original* are bugs of the 1998 game, fixed only in the port builds
(`CARPOCALYPSE2_FIX_BUGS`), never in the matching build. Some examples:

- Minimap: pedestrian and power-up blips were written at twice their row,
  which hid them and corrupted memory in pedestrian missions (crashes).
- Ped flamethrower power-up: the flames stayed in the air, and stopping a
  flame used the wrong index and could crash (*original*).
- Checkpoints never registered; smash-mission targets (antennas) could not be
  destroyed; the race-end time bonus was wrong.
- Pedestrian limb poses between physics steps, steering self-centring, split
  car mass/inertia, collision and impact handling, opponent paths, oil spills,
  cameras, replays and many more functions restored to the original behaviour.
- A freed menu backdrop was used again when leaving a menu (*original*).

### PC (Windows) port

- **OpenGL renderer.** The original project builds only the BRender software
  renderer for the SDL3 port; it already carried the sources of a BRender
  OpenGL driver (`src/brender/drivers/glrend`), but did not use them. This fork
  completes that driver and wires it into the SDL3 port (`sdl3_gl.c`) as a
  replacement for the 3dfx Glide / Direct3D renderers of the original game. It
  uses OpenGL 3.2 with the subset shared with OpenGL ES 3.0, so the same driver
  also runs on the Vita through vitaGL. On PC it is enabled with the environment
  variable `C2_RENDERER=gl`; without it the software renderer is used.
- **Widescreen and resolution.** With OpenGL the 3D view fills a widescreen
  window, while menus and the HUD stay 4:3 in the centre (menu backdrops are
  drawn across the whole width). Options > **Display** selects the resolution
  and window/fullscreen mode; the choice is saved in `C2DISPLAY.CFG`.
- **FPS counter**: Options > Graphics > FPS COUNTER (saved in `SHOWFPS.CFG`).
- **Crash reports**: an unhandled exception writes `CRASH.TXT` and `CRASH.DMP`
  next to the executable.
- **Loading**: packed `.TWT` archives are read on demand instead of being loaded
  whole, and loading phases are timed in `DIAGNOST.TXT`
  ([docs/lazy-twt.md](docs/lazy-twt.md), [docs/loadtime.md](docs/loadtime.md)).
- **Test harness** for development, controlled by environment variables
  (`C2_TEST_RACE`, `C2_TEST_KEYS`, `C2_TEST_MENU`, `C2_TEST_MAPVIEW` and others):
  starts a race directly and feeds keyboard input inside the process.

#### Running on PC

Build the executable (below) and copy `carpocalypse2.exe` and `SDL3.dll` into
your Carmageddon II install folder (the one that contains `DATA`, `MUSIC` and
`SMACKW32.DLL`). For OpenGL, start it with `C2_RENDERER=gl` set.

## Build requirements

- SDL3
- 32-bit x86 compiler:
  - MSVC 11.0 (Visual Studio 97 SP3) compiler for matching build, or
  - a modern MinGW or MSVC toolchain
- DirectX SDK: we need `dinput` and `dxguid`.
  - MinGW provides these libraries out-of-the box
  - MSVC does not ship with a *DirectX SDK*: this [time-period correct version on archive.org](https://archive.org/details/MicrosoftDirectX7SDK) works perfect.
- [libtiff](http://www.libtiff.org/): this library is used to convert tiff images to BRender pixelmaps

### Windows (PC port)

This is the configuration the fork was built and tested with: Visual Studio
2022 Build Tools in an x86 developer prompt, CMake with Ninja, and the SDL3 x86
development package.

```sh
cmake -S . -B build-sdl3 -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    -DCARPOCALYPSE2_PLATFORM=SDL3 -DCARPOCALYPSE2_VENDORED=ON \
    -DSDL3_DIR=/path/to/SDL3-x86/cmake
cmake --build build-sdl3 --target carpocalypse2
```

The matching build (VC 5.0 / Visual Studio 97 SP3, `-DCARPOCALYPSE2_MATCHING=TRUE`)
and the reccmp report work as in `.github/workflows/reccmp-report.yaml`.

## Other platforms of the original project

The original project also provides Linux (AppImage) and Android (APK) builds.
They are kept here unchanged, but this fork has **not** built or tested them
with its changes. The instructions below are from the original project.

### Building on Linux

`sudo pacman -S cmake glslang sdl3`
```sh
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make
```

### Linux (AppImage)

Copy the data from a legally obtained Carmageddon II install in:

   ```
   ~/.local/share/carpocalypse2/DATA/     game data (required)
   ~/.local/share/carpocalypse2/MUSIC/    CD audio as Track02.ogg ... Track08.ogg (optional)
   ```

### Android (APK)

Push the original game data onto the device:

   ```
   adb push /path/to/C2/DATA \
     /sdcard/Android/data/com.carpocalypse2.game/files/DATA
   ```

   The app requests no storage permission and can only read its own
   app-specific directory, which is the path above. The data must be pushed
   after the app has been launched at least once (that creates the
   directory). Note that some Android 11+ devices refuse `adb` access to
   `Android/data` entirely; an in-app importer for those devices is planned,
   and is the only blocker for a permissionless data setup.
Start the app. Touch input is passed to the game as the pointer, so menus
   and the original controls are usable without a mouse; the app runs in
   sensor-landscape.

Debug-signed builds can only be replaced with `adb install -r` while the
signature still matches — reinstalling over a future release-signed build
requires uninstalling first.

## Goals

- Exact same behavior as the original
- Matching binary

## Thanks

Thanks to Link4Electronics and the contributors of the original Carpocalypse2
decompilation, and to the authors of vitaGL, VitaSDK and SDL.

## Legal

Carpocalypse2 is a fan-made reverse-engineering research project,
licensed under the [GNU GPL v3](LICENSE). It contains no original game
code or assets — a legally obtained copy of *Carmageddon II:
Carpocalypse Now* is required to use it.

This project is not associated with, or endorsed by, SCi, Stainless
Software or THQ Nordic. All trademarks and copyrights related to
Carmageddon are the property of their respective owners.
