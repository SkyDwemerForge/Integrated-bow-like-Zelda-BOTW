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
The SKSE Menu Framework and the Dynamic Inventory Icon Injector are optional.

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
| `extern/` | Third-party code only: `CommonLibVR-ng/` (CommonLibSSE NG submodule), `Detours/` (Microsoft Detours + `HookUtil.hpp`), `DIII/` (Dynamic Inventory Icon Injector API), `SKSEMenuFramework/` |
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
