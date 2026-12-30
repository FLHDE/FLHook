# Changing FLHook

This is for everyone who wants to compile FLHook, change it, or write a plugin. If you only want to run a server, see the [guide](README.md).

## Compiling

FLHook is built with CMake and Visual Studio 2026. The finished build ends up in `dist`, everything else that the build creates is in `build`.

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

## Where Things Are

- `include\FLHook`: what FLHook offers to plugins, in the same folders as in `source`. A plugin only needs to include `FLHook.hpp`, which includes everything.
- `external`: code of others that is not in vcpkg.
- `external\FLCore`: what the game offers. The headers describe the functions in the files of the game, such as `server.dll`, and the `.lib` files tell the linker in which of them each one is. They are only for compiling, so a server doesn't need them.
- `cmake`: what `CMakeLists.txt` needs, for example the settings for compiling the libraries of vcpkg.
- `plugins`: one folder for each plugin, with its tests.
- `source`: FLHook itself. Headers in here are only for FLHook. If one has the same name as a header for plugins, it has what plugins do not need.
- `source\Hooks`: the functions that the game calls instead of its own ones. `Install.cpp` lists everything that FLHook changes in the game.
- `source\Fixes`: how FLHook corrects mistakes of the game. `Fixes.hpp` has what the hooks call, and `ReplacedFunctions.hpp` has what stands in for functions of the game.
- `source\Features`: what FLHook does by itself, such as bans, mail, restarts and loading plugins.
- `source\Commands`: the commands of FLHook itself, and how the text that somebody types becomes the arguments of a command.
- `source\Admin`: the console, the admin socket and admins in the game.
- `source\Window`: the window of FLHook. It runs on its own thread, so it only sees copies of what is in the game (`Snapshot`), and everything it does runs later on the thread of the game (`AdminConsole::RunLater`).
- `source\Helpers`: the functions of the namespace `Hk`, which plugins use as well.
- `source\Data`: what FLHook reads from the files of the game, and the files of characters.
- `source\Diagnostics`: logs, crash dumps and measuring.
- `tests`: the tests of FLHook itself, and what all tests need. See [Running the Tests](#running-the-tests).
- `watcher`: FLWatcher, the small program that starts the server again. It doesn't use anything of FLHook except the name of the event in `source\Features\Heartbeat.hpp`, which FLHook sets every 10 seconds to show that the server doesn't hang.
- `docs`: the guide for admins, see [Updating the Guide](#updating-the-guide).
- `docs\examples`: files that admins can copy to their server. The tests run them as they are, so the small world of the tests has to have everything that they need.

## Checking the Code

GitHub checks every pull request to `master`, and `master` itself after each change: it builds FLHook, runs the tests, and looks at the code with clang-tidy and clang-format. A warning counts as an error. You can do the same on your computer before you push.

`.clang-format` says how the code is laid out. Visual Studio uses it when you press *Ctrl+K, Ctrl+D*.

`.clang-tidy` lists checks that find likely bugs and needless code. To run them on everything, which takes a few minutes, use this command after `cmake --preset default`:

```
msbuild build\FLHook.slnx -t:ClangTidy -p:Configuration=Release -p:ClangTidyChecks=-clang-analyzer-* -p:ClangTidyToolExeAdditionalOptions=--warnings-as-errors=* -m
```

GitHub uses `.github\workflows\checks.yml` for this, which finds the same but is faster, because it checks several files of a project at once.

To check a single plugin, use its project instead, such as `build\arena.vcxproj`, and add `-p:Platform=Win32`.

To check that each header for plugins works on its own, which it has to, use this command:

```
cmake --build build --config Release --target FLHook_verify_interface_header_sets
```

## Names

- Variables, arguments and members are whole words and start with a small letter, for example `characterName`. They have no letters in front for their type, as in `iCount` or `wscName`. Short forms that everyone knows, such as `id`, `ip` and `max`, are fine.
- If something is true or false, the name says so: `isDestroyed`, `hasLights`.
- Types and functions start with a large letter and have no underscores, for example `CargoInfo` and `GetShip`. In plugins, the function of a command is called `UserCmd` or `AdminCmd` and what it does, for example `UserCmdMakeTag`. Constants are written like `NUMBER_OF_SLOTS`.
- The name of a setting is also its name in the file. If you change it, servers lose what they have set.
- The headers of the game in `external\FLCore` have names of their own, such as `iArchId`. They stay as they are.

## Comments

Every function has a comment that says what it does. Visual Studio shows it when you point at the name of the function. It explains all arguments and what the function returns:

```cpp
/**
 * @brief Gives a character credits, all of them or none if the character would have more than the server allows.
 * @param player The player, as client ID or name of the character.
 * @param amount The number of credits.
 * @return An error if it did not work.
 */
DLL cpp::result<void, Error> AddCash(const PlayerRef& player, uint amount);
```

- If a function is declared in a header, this comment belongs there. The function itself in the `.cpp` file gets a short one with only the `@brief`, for example `/** @brief Gives a character credits. */`, so that you can read the file from top to bottom without opening the header.
- Types have a `@brief` as well. Constructors only need one if they do something unexpected.
- For a command, write what a player types, for example `The command /bank deposit: moves credits from the character to the bank.`
- Everything else gets a plain `//`, and only if the code does not already tell it, for example why something is done.
- Leave out authors and dates. Git knows them, and the readme names everyone who has worked on the plugins.

## Errors

Many functions of FLHook can fail, for example because a player has left. They return either a value or the reason, so look at it before you use the value:

```cpp
const auto cash = Hk::Player::GetCash(client);
if (HasFailed(client, cash)) // tells the player the reason
	return;
```

In commands for admins this is `admin->HasFailed(cash)`. If there is a value that fits as well, `Hk::Player::GetCash(client).value_or(0)` is shorter. `.value()` alone throws an exception if there is none, and FLHook then skips the rest of the function.

## Running the Tests

The tests start the real server of the game inside a program, together with FLHook and all plugins. Then they do what players and admins do, and check the answers. You don't need the game for this, and nobody else can connect to that server. These commands build and run them:

```
cmake --build --preset tests
ctest --preset tests
```

To run only some of them, start the program yourself, for example `build\tests\ReleaseWithDebug\EXE\tests.exe -tc=Rename*`.

- `plugins\*\*Tests.cpp`: the tests of the plugins, each in the folder of its plugin. `RenameTests.cpp` is a good example. They are not part of the DLL of the plugin.
- `tests\*.cpp`: the tests of FLHook itself. If they need a plugin, they use the template, so that every other plugin can be removed. `Test.hpp` lists what a test can do.
- `tests\world`: a tiny world with three systems. If a test needs something that is not in there, add it.
- `tests\game`: the DLLs of the game that the server consists of.

New files are found by themselves. No test may need another one to run before it. `AllCommands.cpp` runs every command of FLHook and of all plugins, including new ones, and finds those that fail or don't answer.

### Playing for Hours

`Stress.cpp` loads all plugins and lets eight players do random things: they fly, fight, trade, jump, chat, type commands and leave again. It finds crashes, mistakes on the console, ships at impossible places and memory that is never freed. It does not run with the others, because it takes as long as you want:

```
cd build\tests\ReleaseWithDebug\EXE
set STRESS_MINUTES=30
set STRESS_SEED=7
tests.exe -tc=Stress* --no-skip
```

Ten minutes are about 15 hours on the server. Another `STRESS_SEED` lets the players do other things. Every 2,000 steps, all of them leave, and the test prints how much memory is in use then. If something went wrong, everything that the players did until the break is in a file such as `stress to step 4000.log` next to `tests.exe`, or in `stress.log` if the server has crashed. If a new setting is needed before your plugin does something, add it to `SETTINGS` at the top of the file.

## Adding a Plugin

Copy `plugins\_plugin_template`, give the copy the name of your plugin, and add that name to the list of plugins in `CMakeLists.txt`. All `.cpp` files in the folder are compiled, those called `*Tests.cpp` only for the tests, and the name of the folder is the name of the DLL. Use the same name as the short name in `DescribePlugin` and for the configuration file.

The template shows how to add settings and commands for players and admins, and how to test them. The window offers both without more work. Each setting has a `SETTING` below it, which says that it is in the file, explains it to the admins, and can say more about it: `Min(1)` is the lowest value, and `Pick(GameList::Ships)` tells which list of the game it is chosen from. `include\FLHook\Serialization\Attributes.hpp` has all of these, and `SettingTypes.hpp` next to it has types that many settings need, for example for a colored line of text. `include\FLHook\Features\Commands.hpp` explains what they can take as arguments.

When an admin changes the settings, `LoadSettings` is called again while the plugin is running, so it has to replace everything that it has read before. The plugin keeps all else that it knows. A plugin without `LoadSettings` is unloaded and loaded again instead.

## Updating the Guide

The guide in `docs` is written by hand, except the tables of settings, commands and plugins. Those are made from the code, so change the texts there. This command updates the tables:

```
cmake --build build --config ReleaseWithDebug --target update_docs
```

A test fails if you forget it, or if a page mentions a command or has a link to a file that doesn't exist. The rest of the text can't be tested, so read the page of a plugin again after you have changed what the plugin does.

The tables are between two comments, for example `<!-- settings of bank -->` and `<!-- end -->`. `<!-- file examples/missions/rescue.ini -->` shows a file of the folder `docs` in the same way. A new plugin needs a page `docs\plugins\<short name>.md` with a description, settings and commands like this, and a place in one of the lists in `docs\plugins\README.md`.

## Building the Installer

The installer is made with [Inno Setup](https://jrsoftware.org/isinfo.php), version 6.7 or newer. Install it, for example with `winget install JRSoftware.InnoSetup`, and then:

```
cmake --preset default
cmake --build --preset installer
```

This compiles FLHook and all plugins, and creates `dist\FLHook-setup.exe`. Its version is the one of the first section in `CHANGELOG.md`. What the installer does is in `installer\FLHook.iss`.

To try it without any questions and windows, start it with `/VERYSILENT /SUPPRESSMSGBOXES /CURRENTUSER /DIR=<folder> /LOG=<file>`. The log then has everything that it would have said.

## Docker Image

The [image](docker.md) has two parts, both in the folder `docker`:

| File | Image | What is in it |
| --- | --- | --- |
| `server.Dockerfile` | `ghcr.io/flhde/freelancer-server:1.1` | The server of Freelancer with the 1.1 patch, and old DLLs of Windows. This never changes. |
| `Dockerfile` | `ghcr.io/flhde/flhook` | The first image, Debian with Wine, and FLHook |

The workflow *Docker* on GitHub creates the second one after each release, with the current versions of Debian, Wine and the Visual C++ Redistributable. It starts a server with `docker/test.sh`, and only publishes the image if everything works. If one of the others has an important correction between two releases, start the workflow by hand under *Actions* > *Docker*. It replaces the image of the newest release.

To create the image yourself, you need Docker with Linux containers. For the first part, you also need the server of Freelancer in a folder: install only the server from the CD, and then the 1.1 patch. This is only necessary if the image isn't published yet:

```
docker build -f docker/server.Dockerfile --build-context game=<folder of the server> -t ghcr.io/flhde/freelancer-server:1.1 docker
```

Then compile FLHook, and create and test the second part:

```
docker build --build-context flhook=dist/Release -t flhook docker
docker/test.sh flhook
```

## Making a Release

1. Describe the changes in a new section at the top of `CHANGELOG.md`. Its title is the version: the year, `R`, and the number of the release in this year, for example `## 2027R2`. If admins have to change something, start with that, because the version doesn't show it. For a release candidate, which others can try before, add `-rc1` to the title. The next one, `-rc2`, gets a section of its own with what has changed since then, so that everybody sees what to try again. For the release itself, make one section of them all, without what was only wrong in a candidate.
2. On GitHub, open *Actions* > *Release*, and click on *Run workflow*. This compiles FLHook, runs the tests, and creates a draft of the release. Its text is the new section of the changelog, and it has the installer and a zip file with everything that belongs into `EXE`.
3. Install it on a server, and try it. Also run the workflow *Docker* the same way. While the release is a draft, it only creates the image and tries it.
4. Click on *Publish* in the draft. Until then, only those who can change the repository see it. If something is wrong, run the workflow again instead, which replaces the draft. After that, GitHub also creates the [Docker image](#docker-image) of this version. The links in the readme and the image `latest` lead to the newest release, and never to a candidate.

The `.pdb` files that belong to the release are in *Artifacts* on the page of the run. The crash dumps of servers can't be read without them, and GitHub deletes them after 90 days, so keep a copy.

## Copying to a Server

The build can also copy new DLLs to a server. Set one of these environment variables for that:

- `FLHOOK_COPY_PATH`: the `.\EXE` directory of the server. Copies the DLLs and their `.pdb` files. `Release` and `ReleaseWithDebug` builds will overwrite one another.
- `FL_PATH`: the directory that contains `EXE`. Copies the DLLs of `Release` builds only.
