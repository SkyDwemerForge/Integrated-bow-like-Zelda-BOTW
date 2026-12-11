# Supported runtimes

A single `INTEGRATEDBOW.dll` works on every runtime below. The game edition is detected at runtime by
[CommonLibSSE NG](https://github.com/alandtse/CommonLibSSE-NG), so there is no separate SE or AE build.

| Runtime | Supported |
| --- | --- |
| Skyrim Special Edition 1.5.97 | Yes |
| Skyrim Anniversary Edition 1.6.x (before and after 1.6.629) | Yes |
| Skyrim VR | **No**: the plugin refuses to load and writes the reason to `IntegratedBoW.log` |

Players need [SKSE64](https://skse.silverlock.org/) and
[Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444) for their runtime.
[Wheeler](https://www.nexusmods.com/skyrimspecialedition/mods/97345) is required: the HUD and the choose popup use its
icons (`SKSE/Plugins/wheeler/resources/icons`, `icons_custom` and `key`). The SKSE Menu Framework and the Dynamic Inventory Icon Injector are
optional.

# Choosing the bow and the arrow

The bow mode uses a chosen bow (or crossbow) and, optionally, a preferred arrow (or bolt). Choose them in the
inventory. Choosing never equips anything.

- **Popup**: hover a bow or an arrow and press the popup hotkey (`H` on the keyboard, `RB + LB` on a controller). A
  popup shaped like the HUD opens. Left-click the large circle to choose the hovered bow, or the small one to choose
  the hovered arrow. Right-click a circle to clear it. On a controller, Cross/A chooses, Circle/B clears and
  Triangle/Y closes. `Esc`, a click outside, the popup hotkey or closing the inventory also close it.
- **Quick Choose**: hover a bow or an arrow and press the bow mode hotkey (`V`). It is chosen at once, with a short
  message and a sound.
- If the hovered item cannot be read (an inventory interface the plugin does not know), the last bow or arrow you
  equipped is used.
- While the bow mode is active, the choice cannot change: leave the bow mode first.

Each hotkey has a keyboard/mouse combo and a gamepad combo of up to 3 keys, set in the **Controls** tab of the mod menu
or in `IntegratedBow.ini` (`[ActivationInput]` and `[PopupInput]`).

**Updating from an older version**: holding the hotkey while equipping no longer chooses the bow, and the bow mode
hotkey goes back to its default (`V`). Set it again in the Controls tab. The bow and arrow chosen in your saves are
kept. The style file is now `SKSE/Plugins/IntegratedBow_Styles.ini`; the old `IntegratedBow/styles.ini` is still read
while the new one is missing. Icons in `IntegratedBow/resources/icons/unique` are no longer read: name them as Wheeler
custom icons instead (`wheeler/resources/icons_custom/FID_<plugin>_0X<local ID>.svg`).

# Bow and arrow sets

You can keep up to 8 sets of a bow and an arrow; the **General** tab of the mod menu (or `[Sets] Count` in
`IntegratedBow.ini`) sets how many are shown, 4 by default. Sets beyond that number are kept and come back if you raise
it. One set is the **active** one: the bow mode, the HUD and the inventory mark use its bow and arrow. Each save keeps its
own sets; an older save starts with its bow and arrow in set 1.

- **In the inventory**: the popup shows every set on a ring, set 1 on top, then clockwise. Choose or clear the bow or
  the arrow of the set under the cursor, as before. The active set has a ring around it. The Quick Choose changes the
  active set.
- **In game, the wheel**: hold the popup hotkey outside menus. A wheel with the sets opens; point a set with the mouse
  or the right stick and release the hotkey to make it the active one. Releasing in the center, or `Esc` / `Y`
  (Triangle), changes nothing. The game does not pause: you can still walk; the camera and the attacks are held while
  the wheel is open. A set whose bow is not in the inventory is dimmed and cannot be chosen.
- **With the bow mode active**: opening the wheel cancels the shot (no arrow leaves), leaves the bow mode and gives your
  weapons back, as a normal exit does. A set chosen while the weapons are still coming back is applied as soon as the
  exit ends.

The wheel's look is in the HUD tab (**Wheel (in game)**, with a preview) and in the `[Wheel]` section of
`IntegratedBow_Styles.ini`: scale, offset, and the colors of the active set, the highlight, the hover fill and the
backdrop. The popup's ring of the active set is `[Popup] ActiveColor`.

**Hotkey tip**: outside menus the first key of a combo reaches the game before the combo is complete (for example `LB`
of `RB + LB`). Use a combo that starts with a key the game does not use, or a modifier, if that is a problem.

# HUD

The plugin draws a small HUD with two overlapping elements: a large one with the chosen bow's icon and a smaller one
with the arrow's icon and the arrow count above it. It works without the SKSE Menu Framework. The menu only adds a
**HUD** tab to edit it in game, with a live preview while the tab is open.

**Style**: `Data/SKSE/Plugins/IntegratedBow_Styles.ini`, next to the DLL. It covers visibility, position, scale, the shape of each
element (circle, rounded square or custom polygon), colors, icon tint and the number font. A missing file or key falls
back to the default, and a bad value is logged to `IntegratedBoW.log` and replaced by its default. Colors are written
as `0xAABBGGRR`, the same format as Integrated Magics. "Apply changes" in the menu rewrites the file.

**Bow mode hotkey**: under the bow element the HUD shows the key or combo that activates the bow mode, with Wheeler's
key icons. **Button icons** in the HUD tab (`[General] ButtonIcons`) picks the icons for this hint and for the choose
popup: keyboard and mouse (the keyboard combo), Xbox or PlayStation (the controller combo). They stay the same whatever
device is in use or connected. A key Wheeler has no icon for is drawn as text. It is on by default; its size and
offsets are in the HUD tab and in the `[ActivationHint]` section of the style file.

**Icons** are Wheeler's SVG icons, so icon packs made for Wheeler (such as WIO) apply to the HUD too. For the chosen
bow and for the shown arrow (or crossbow and bolt), the first file that exists and loads is used, in this order. Paths
are relative to `Data/SKSE/Plugins/`:

| # | Path | Example |
| --- | --- | --- |
| 1 | `wheeler/resources/icons_custom/FID_<plugin>_0X<local ID hex>.svg` (the item) | `FID_Skyrim.esm_0X0139B5.svg` |
| 2 | `wheeler/resources/icons_custom/KWD_<keyword editor ID>.svg` (a keyword of the item) | `KWD_WeapMaterialDaedric.svg` |
| 3 | `wheeler/resources/icons/{bow,crossbow,arrow,bolt}.svg` (the item's type) | `bow.svg` |

The local ID is the FormID without the plugin index. When several keywords of the item have an icon, the item's first
keyword (in its record) wins. Wheeler has no bolt icon, so `bolt.svg` is the only icon this mod
ships, in Wheeler's folder. A custom icon that fails to load is logged and the next one is tried.
Icons are read when the game starts, so a changed SVG needs a restart. Full rules:
[`specs/005-bow-hud/contracts/hud-icons.md`](specs/005-bow-hud/contracts/hud-icons.md).

# Requirements

- [Visual Studio 18](https://visualstudio.microsoft.com/) (_the free Community edition_) with the C++ workload. Its
  bundled CMake and Ninja are used.
- [`vcpkg`](https://github.com/microsoft/vcpkg)
  - 1. Clone the repository using git OR [download it as a .zip](https://github.com/microsoft/vcpkg/archive/refs/heads/master.zip)
  - 2. Go into the `vcpkg` folder and double-click on `bootstrap-vcpkg.bat`
  - 3. Edit your system or user Environment Variables and add a new one:
    - Name: `VCPKG_ROOT`  
      Value: `C:\path\to\wherever\your\vcpkg\folder\is`

<img src="https://raw.githubusercontent.com/SkyrimDev/Images/main/images/screenshots/Setting%20Environment%20Variables/VCPKG_ROOT.png" height="150">

## Opening the project

Clone with submodules (CommonLibSSE NG lives in `extern/CommonLibVR-ng`):

```powershell
git clone --recurse-submodules <repo-url>
# or, in an existing clone:
git submodule update --init --recursive
```

Once you have Visual Studio 18 installed, you can open this folder in basically any C++ editor, e.g. [VS Code](https://code.visualstudio.com/) or [CLion](https://www.jetbrains.com/clion/) or [Visual Studio](https://visualstudio.microsoft.com/)
>
- > _for VS Code, if you are not automatically prompted to install the [C++](https://marketplace.visualstudio.com/items?itemName=ms-vscode.cpptools) and [CMake Tools](https://marketplace.visualstudio.com/items?itemName=ms-vscode.cmake-tools) extensions, please install those and then close VS Code and then open this project as a folder in VS Code_

You may need to click `OK` on a few windows, but the project should automatically run CMake!

The **first** configure needs internet access: vcpkg downloads the dependencies, and CommonLibSSE NG fetches
`commonlib-shared` and `hde64` through CMake `FetchContent`. The first build also compiles CommonLibSSE NG itself, which
takes several minutes.

## Building from the command line

Use the presets from a **Developer PowerShell for VS 18 (x64)**. Release first, then Debug:

```powershell
cmake --preset release; cmake --build build/release
cmake --preset debug;   cmake --build build/debug
```

> `Enter-VsDevShell` / the Developer PowerShell sets `VCPKG_ROOT` to the vcpkg bundled with Visual Studio. If you use
> your own vcpkg, set `VCPKG_ROOT` back to it after opening the shell.

## Repository layout

| Folder | Contents |
| --- | --- |
| `include/` | The plugin's own headers (`.h`), by module: `State/`, `input/`, `config/`, `UI/`, `patchs/`, `persistence/`, `DIII/`, plus `PCH.h` and `Hooks.h` |
| `src/` | The plugin's own sources (`.cpp`), mirroring `include/` |
| `extern/` | Third-party code only: `CommonLibVR-ng/` (CommonLibSSE NG submodule), `Detours/` (Microsoft Detours + `HookUtil.hpp`), `DIII/` (Dynamic Inventory Icon Injector API), `SKSEMenuFramework/`, `nanosvg/` (SVG decoder for the HUD icons, zlib licence) |
| `cmake/` | Build helpers. `include/**/*.h` and `src/**/*.cpp` are collected automatically, so re-run CMake after adding a file |

Include the plugin's own headers by their path from `include/`, e.g. `#include "State/ChosenBow.h"`.

# Project setup

By default, when this project compiles it will output a `.dll` for your SKSE plugin into the `build/` folder.

If you want to configure this project to output your plugin files
into your Skyrim Special Edition's "`Data`" folder:

- Set the `SKYRIM_FOLDER` environment variable to the path of your Skyrim installation  
  e.g. `C:\Program Files (x86)\Steam\steamapps\common\Skyrim Special Edition`

<img src="https://raw.githubusercontent.com/SkyrimDev/Images/main/images/screenshots/Setting%20Environment%20Variables/SKYRIM_FOLDER.png" height="150">

If you want to configure this project to output your plugin files
into your "`mods`" folder:  
(_for Mod Organizer 2 or Vortex_)

- Set the `SKYRIM_MODS_FOLDER` environment variable to the path of your mods folder:  
  e.g. `C:\Users\<user>\AppData\Local\ModOrganizer\Skyrim Special Edition\mods`  
  e.g. `C:\Users\<user>\AppData\Roaming\Vortex\skyrimse\mods`

<img src="https://raw.githubusercontent.com/SkyrimDev/Images/main/images/screenshots/Setting%20Environment%20Variables/SKYRIM_MODS_FOLDER.png" height="150">

## Finding Your "`mods`" Folder

In Mod Organizer 2:

> Click the `...` next to "Mods" to get the full folder path

<img src="https://raw.githubusercontent.com/SkyrimDev/Images/main/images/screenshots/MO2/MO2SettingsModsFolder.png" height="150">

In Vortex:

<img src="https://raw.githubusercontent.com/SkyrimDev/Images/main/images/screenshots/Vortex/VortexSettingsModsFolder.png" height="150">
