# FLHook - A Server Improvement for Freelancer

## About This Fork

This is the Freelancer: HD Edition fork of FLHook. The original project is no longer maintained.

## Installation
**N.B. FLHOOK ONLY WORKS WITH THE 1.1 PATCH INSTALLED. USING IT WITH 1.0 WILL CRASH FLSERVER!**

For the purpose of this readme, your Freelancer root installation folder (e.g. by default `C:\Program Files (x86)\Microsoft Games\Freelancer`) will be referred to as `.`.

1. Install the latest [Visual C++ Redistributable](https://aka.ms/vc14/vc_redist.x86.exe) for x86 on the server. It needs at least Windows 10 or Windows Server 2016.
2. Copy all files from `dist\$Configuration` to your `.\EXE` directory. You may selectively remove some of the default plugins as desired.
3. Edit `.\EXE\dacomsrv.ini` and append `FLHook.dll` to the `[Libraries]` section.
4. Launch `FLServer.exe`, this should generate a fresh `FLHook.json` file.
5. Change the settings as needed, in the window that FLHook opens or in this file.

## Plugin Installation

Typically, plugins are distributed as DLL files (or archives with a DLL and configuration files).
The plugin DLL needs to be in `.\EXE\plugins`. Verify with the plugin's documentation for additional setup steps.

## The Window

FLHook opens its own window next to the one of FLServer. It has the console at the bottom, where admin commands can be typed, and these tabs:

- `Players`: who is online, and what admins can do with them, such as beaming or kicking.
- `Chat`: what players write, and a way to write to them.
- `Plugins`: switches plugins on and off, also for the next start of the server.
- `Settings`: the settings of FLHook and of all plugins that are switched on, each with an explanation and most with an example. Lists, for example of NPCs, are tables with a form for the chosen row. Bases, ships and other things of the game can be chosen from lists.
- `Commands`: a form for each admin command.
- `Server`: shuts the server down after a countdown, and opens the windows of FLServer.

The window can only be minimised, so that nobody stops the server by accident. To use a plain console instead, set `openWindow` in `FLHook.json` to `false`.

## Configuration

The settings of FLHook are in `.\EXE\FLHook.json`, and those of the plugins in `.\EXE\config`. The `Settings` tab of the window explains them. If you edit a file yourself, type `.reloadplugin <name>` in the console to make the plugin read it again.

## Daily Restarts

FLHook can restart the server every day, at the times in the setting `Daily restarts`. It warns the players, saves them and closes the server, but it can't start it again. A script or a service has to do that, for example a loop that runs `FLServer.exe` again whenever it ends.

## User Commands

User commands may be entered in game by every player in chat and can be enabled or disabled in the JSON config. Use `/help` to list all of them, and `/help <command>` to see what a command does.

## Compiling

FLHook is built with CMake and Visual Studio 2026. The finished build ends up in `dist`, everything else that the build creates is in `build`.

### Compiling Instructions

1. Install Visual Studio with the `Desktop development with C++` workload and these components: `MSVC Build Tools for x64/x86 (Latest)`, `C++ CMake tools for Windows`, `vcpkg package manager` and a Windows SDK.
2. Clone this repository (`git clone https://github.com/FLHDE/FLHook.git`)
3. Open `Developer PowerShell for VS` from the start menu, go to the folder of the repository, and run:

```
cmake --preset default
cmake --build --preset release
```

The first command downloads and builds the libraries that FLHook needs, which takes a while the first time only. Use `release-with-debug` instead of `release` to build without optimisation, which makes debugging easier.

Other terminals don't know where the CMake and vcpkg of Visual Studio are. To use one, put `cmake` on the `PATH` and either set the `VCPKG_ROOT` environment variable to the folder of a vcpkg you installed yourself, or run `vcpkg integrate install` once.

To work in Visual Studio, run the first command and then open the solution that it creates in `build`, or open the folder of the repository directly. Don't change settings or add files in the solution itself, because it is created again whenever `CMakeLists.txt` changes.

### Where Things Are

- `include\FLHook`: what FLHook offers to plugins, in the same folders as in `source`. A plugin only needs to include `FLHook.hpp`, which includes everything.
- `include\FLCore` and `lib`: what the game offers.
- `external`: code from other projects that is not in vcpkg.
- `plugins`: one folder for each plugin.
- `source`: FLHook itself. Headers in here are only for FLHook. If one has the same name as a header for plugins, it has what plugins do not need.
- `source\Hooks`: the functions that the game calls instead of its own ones. `Install.cpp` lists everything that FLHook changes in the game.
- `source\Features`: what FLHook does by itself, such as commands, bans, mail and loading plugins.
- `source\Admin`: the console, the admin socket and admins in the game.
- `source\Window`: the window of FLHook. It runs on its own thread, so it only sees copies of what is in the game (`Snapshot`), and everything it does runs later on the thread of the game (`AdminConsole::RunLater`).
- `source\Helpers`: the functions of the namespace `Hk`, which plugins use as well.
- `source\Data`: what FLHook reads from the files of the game.
- `source\Diagnostics`: logs, crash dumps and measuring.
- `tests`: see [Running the Tests](#running-the-tests).

### Checking the Code

`.clang-tidy` lists checks that find likely bugs and needless code. To run them on everything, which takes a few minutes, use this command after `cmake --preset default`:

```
msbuild build\FLHook.slnx -t:ClangTidy -p:Configuration=Release -p:ClangTidyChecks=-clang-analyzer-* -m
```

To check a single plugin, use its project instead, such as `build\arena.vcxproj`, and add `-p:Platform=Win32`.

To check that each header for plugins works on its own, which it has to, use this command:

```
cmake --build build --config Release --target FLHook_verify_interface_header_sets
```

### Running the Tests

The tests start the real server of the game inside a program, together with FLHook and all plugins. Then they do what players and admins do, and check the answers. You don't need the game for this, and nobody else can connect to that server. These commands build and run them:

```
cmake --build --preset tests
ctest --preset tests
```

To run only some of them, start the program yourself, for example `build\tests\ReleaseWithDebug\EXE\tests.exe -tc=Rename*`.

- `tests\*.cpp`: the tests. `Rename.cpp` is a good example, and `Test.hpp` lists what a test can do. New files are found by themselves.
- `tests\world`: a tiny world with three systems. If a test needs something that is not in there, add it.
- `tests\game`: the DLLs of the game that the server consists of.

`AllCommands.cpp` runs every command of FLHook and of all plugins, including new ones, and finds those that fail or don't answer.

### Adding a Plugin

Copy `plugins\_plugin_template`, give the copy the name of your plugin, and add that name to the list of plugins in `CMakeLists.txt`. All `.cpp` files in the folder are compiled, and the name of the folder is the name of the DLL. Use the same name for `shortName` and for the configuration file.

The template shows how to add settings and commands for players and admins. The window offers both without more work: `AttrHelp` explains a setting, and `AttrPick` tells which list of the game it is chosen from. `include\FLHook\Serialization\Attributes.hpp` has more of these, and `SettingTypes.hpp` next to it has types that many settings need, for example for a colored line of text. `include\FLHook\Features\Commands.hpp` explains what they can take as arguments.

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
