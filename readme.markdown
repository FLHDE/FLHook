# FLHook - A Server Improvement for Freelancer

## About This Fork

This is the Freelancer: HD Edition fork of FLHook. The original project is no longer maintained.

This fork is maintained for small bug fixes and improvements only. Larger feature work and rewrites
are out of scope.

## Installation
**N.B. FLHOOK ONLY WORKS WITH THE 1.1 PATCH INSTALLED. USING IT WITH 1.0 WILL CRASH FLSERVER!**

For the purpose of this readme, your Freelancer root installation folder (e.g. by default `C:\Program Files (x86)\Microsoft Games\Freelancer`) will be referred to as `.`.

1. Copy all files from `dist\$Configuration` to your `.\EXE` directory. You may selectively remove some of the default plugins as desired.
2. Edit `.\EXE\dacomsrv.ini` and append `FLHook.dll` to the `[Libraries]` section.
3. Launch `FLServer.exe`, this should generate a fresh `FLHook.json` file.
4. Edit this file as needed and relaunch `FLServer.exe`.

## Updating

Copy all files from `dist\$Configuration` to your `.\EXE` directory again, and leave out the plugins you don't use.

These plugins have a different name than in version 4.0.33 and earlier:

| Old DLL | New DLL |
|---|---|
| `advanced_startup_solars` | `startup_solars` |
| `bountyhunt` | `bounty_hunt` |
| `cash_manager` | `bank` |
| `condata` | `connection_monitor` |
| `deathpenalty` | `death_penalty` |
| `event` | `event_missions` |
| `lightcontrol` | `ship_lights` |
| `loottables` | `loot_tables` |
| `message` | `chat` |
| `minecontrol` | `mining_control` |
| `npc` | `npc_control` |
| `npc_spin_protection` | `spin_protection` |
| `restarts` | `character_restarts` |
| `solar` | `solar_control` |
| `sound_manager` | `login_sound` |
| `stats` | `server_status` |

When FLHook loads a plugin under its new name for the first time, it renames the configuration file in `.\EXE\config` to match, so your settings are kept. Old names in the list of plugins in `FLHook.json` are replaced too. An old DLL is not loaded if the new one is there as well, and you can delete it.

## Plugin Installation

Typically, plugins are distributed as DLL files (or archives with a DLL and configuration files).
The plugin DLL needs to be in `.\EXE\plugins`. Verify with the plugin's documentation for additional setup steps.

## Configuration

All configuration options are found in `.\EXE\FLHook.json` and are documented therein. Note that plugins may create additional options, either in this file or elsewhere. Refer to the plugin's documentation for more information.

## User Commands

User commands may be entered in game by every player in chat and can be enabled or disabled in the JSON config. Enter them in game to get a description, and use `/help` to list all of them.

## Compiling

FLHook is built with CMake and Visual Studio 2022 or later. The finished build ends up in `dist`, everything else that the build creates is in `build`.

### Compiling Instructions

1. Install Visual Studio with the `Desktop development with C++` workload and these components: `MSVC v143 - VS 2022 C++ x64/x86 build tools`, `C++ CMake tools for Windows`, `vcpkg package manager` and a Windows SDK.
2. Clone this repository (`git clone https://github.com/FLHDE/FLHook.git`)
3. Open `Developer PowerShell for VS` from the start menu, go to the folder of the repository, and run:

```
cmake --preset default
cmake --build --preset release
```

The first command downloads and builds the libraries that FLHook needs, which takes a while the first time only. Use `release-with-debug` instead of `release` to build without optimisation, which makes debugging easier.

Other terminals don't know where the CMake and vcpkg of Visual Studio are. To use one, put `cmake` on the `PATH` and either set the `VCPKG_ROOT` environment variable to the folder of a vcpkg you installed yourself, or run `vcpkg integrate install` once.

To work in Visual Studio, run the first command and then open the solution that it creates in `build`, or open the folder of the repository directly. Don't change settings or add files in the solution itself, because it is created again whenever `CMakeLists.txt` changes.

### Adding a Plugin

Copy `plugins\_plugin_template`, give the copy the name of your plugin, and add that name to the list of plugins in `CMakeLists.txt`. All `.cpp` files in the folder are compiled, and the name of the folder is the name of the DLL. Use the same name for `shortName` and for the configuration file.

### Copying to a Server

The build can also copy new DLLs to a server. Set one of these environment variables for that:

- `FLHOOK_COPY_PATH`: the `.\EXE` directory of the server. Copies the DLLs and their `.pdb` files. `Release` and `ReleaseWithDebug` builds will overwrite one another.
- `FL_PATH`: the directory that contains `EXE`. Copies the DLLs of `Release` builds only.

## Credits

* Initial FLHook development by mc_horst.
* Versions 1.5.5 to 1.6.0 by w0dk4.
* Versions 1.6.0 to 2.0.0 based on open-source SVN, supervised by w0dk4.
* Versions 2.1.0 and later on Github, supervised by FriendlyFire.
* Versions 4.0.0 and later on Github, supervised by Laz and Raikkonen.

Special thanks to:
* FriendlyFire for kicking off the initial rewrite.
* Nen for testing and plugin development.
* Aingar for extensive plugin development and code quality improvements.
* All those who have worked on FLHook before.

FLHook uses a heavily modified version of `flcodec.c`.
