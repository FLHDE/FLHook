# Installation

## What You Need

- Freelancer with the **1.1 patch**. Freelancer: HD Edition already has it. With version 1.0, the server crashes.
- Windows 10, Windows Server 2016 or newer. Linux works too, with Wine.
- The [Visual C++ Redistributable](https://aka.ms/vc14/vc_redist.x86.exe) for x86, also on a 64-bit Windows.
- `FLHook-<version>.zip` from the [releases](https://github.com/FLHDE/FLHook/releases).

In this guide, `EXE` is the folder of the game that contains `FLServer.exe`, for example `C:\Program Files (x86)\Microsoft Games\Freelancer\EXE`.

## Installing It on Windows

1. Install the Visual C++ Redistributable.
2. Extract the zip file into `EXE`. `FLHook.dll` and `FLWatcher.exe` have to be next to `FLServer.exe`, and the plugins in `EXE\plugins`.
3. Start `FLWatcher.exe`. It starts the server, and [starts it again](operating.md#flwatcher) after a crash. If Windows warns about an unknown program, click on *More info* and *Run anyway*.

The first time, FLWatcher also adds `FLHook.dll` to the section `[Libraries]` of `EXE\dacomsrv.ini`, because FLServer only loads what is in there. If you never use FLWatcher, add this line yourself, at the end of the section.

If everything is right, the [window of FLHook](window.md) opens next to the one of FLServer. The first start creates these:

| What | What it is for |
| --- | --- |
| `EXE\FLHook.json` | The settings of FLHook |
| `EXE\config` | The settings of the plugins, with one file for each |
| `EXE\logs` | The [logs](moderation.md#logs) |

So that others can join over the internet, the firewall and the router have to let UDP port 2302 through to the server.

The user who starts the server has to be able to write to `EXE`. In `C:\Program Files (x86)` this isn't the case for everybody, so it is easier to have the game of the server in another folder, for example `C:\Server`.

If the window doesn't open, see [Troubleshooting](troubleshooting.md#flhook-does-not-start).

## Installing It on Linux

FLServer and FLHook run in Wine. The steps are the same as on Windows, and you also need this:

- **The 32-bit part of Wine.** On a 64-bit Debian, for example, that is the package `wine32`, after `dpkg --add-architecture i386`.
- **The game.** Copy the complete folder from a computer where it is installed and patched.
- **The Visual C++ Redistributable** for x86, in the same Wine prefix as the server: `wine vc_redist.x86.exe`. If it doesn't accept the version of Windows, choose Windows 10 in `winecfg`.
- **Some parts of Windows**, which [winetricks](https://github.com/Winetricks/winetricks) installs: `winetricks directplay mfc42 riched30`. In the [forum of The Starport](https://the-starport.com/forums/post/61258), others who run FLServer in Wine recommend these. The first one is for the connections of the players, and without the last one, FLServer can crash when it is closed.
- **A display.** FLServer and FLHook have windows, so they don't start without one. This can be a desktop that you open with remote desktop or VNC. If you never want to see the windows, a virtual display such as Xvfb is enough. Then set `openWindow` to `false`, and use the [admin socket](admin-socket.md) or the commands in the game.

## Which Plugins to Start With

Without any plugin, FLHook already [corrects mistakes of the game](game-fixes.md) such as known crashes. All plugins are in the folder `plugins`, but at first only these are switched on, because they are a good start for any server:

| Plugin | Why |
| --- | --- |
| [Anti Jump Disconnect](plugins/anti_jump_disconnect.md) | Stops players from leaving a fight in the middle of a jump |
| [Connection Monitor](plugins/connection_monitor.md) | Shows you and the players how good their connection is |
| [Chat](plugins/chat.md) | Private messages, a greeting, news and a filter for swear words |
| [Autobuy](plugins/autobuy.md) | Saves players from buying the same ammo again and again |
| [Misc Commands](plugins/misc_commands.md) | Small helpers, for example for ships that are stuck |

The greeting, the tips and the swear words of Chat are only examples, so change them before others join.

Switch on more in the tab [Plugins](window.md#plugins) of the window. Each page of the [plugins](plugins/README.md) says what they do. Some change the game right after they are switched on, so read their pages first, for example that of [Mining Control](plugins/mining_control.md), with which players get a lot less ore than usual until you have adapted it.

## The Next Step

Get to know [the window](window.md), and then [make yourself an admin](admins.md).
