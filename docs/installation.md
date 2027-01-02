# Installation

## What You Need

- Freelancer with the **1.1 patch**. Freelancer: HD Edition already has it. With version 1.0, the server crashes.
- Windows 10, Windows Server 2016 or newer. Linux works too, with Wine.
- `FLHook-setup.exe` from the [releases](https://github.com/FLHDE/FLHook/releases), or the zip file for Linux.

In this guide, `EXE` is the folder of the game that contains `FLServer.exe`, for example `C:\Program Files (x86)\Microsoft Games\Freelancer\EXE`.

## Installing It on Windows

1. Shut down the server if it is running. If FLWatcher is running too, close it first.
2. Start `FLHook-setup.exe`. If Windows warns about an unknown program, click on *More info* and *Run anyway*.
3. Choose the folder of the game. The installer checks that there is a server with the 1.1 patch in it.
4. When it is done, start the server with `FLWatcher.exe`, which is in `EXE` now. It also [starts the server again](operating.md#flwatcher) after a crash.
5. If this server has never run before, FLServer first asks for its name and some other settings. Fill them in, and click on *OK*.

If the server already has an older FLHook, the installer [replaces it and keeps a backup](operating.md#updating).

The installer also adds FLHook to the libraries that the server loads, and installs the Visual C++ Redistributable from Microsoft if it is missing or too old.

If everything is right, the [window of FLHook](window.md) opens next to the one of FLServer. The first start creates these:

| What | What it is for |
| --- | --- |
| `EXE\FLHook.json` | The settings of FLHook |
| `EXE\config` | The settings of the plugins, with one file for each |
| `EXE\logs` | The [logs](moderation.md#logs) |

So that others can join over the internet, the firewall and the router have to let UDP port 2302 through to the server.

The user who starts the server has to be able to write to `EXE`. In `C:\Program Files (x86)` this isn't the case for everybody, so it is easier to have the game of the server in another folder, for example `C:\Server`.

If the window doesn't open, see [Troubleshooting](troubleshooting.md#flhook-does-not-start).

### Installing It without the Installer

1. Install the [Visual C++ Redistributable](https://aka.ms/vc14/vc_redist.x86.exe) for x86, also on a 64-bit Windows.
2. Extract `FLHook.zip` into `EXE`. `FLHook.dll` and `FLWatcher.exe` have to be next to `FLServer.exe`, and the plugins in `EXE\plugins`.
3. Start `FLWatcher.exe`.

The first time, FLWatcher also adds `FLHook.dll` to the section `[Libraries]` of `EXE\dacomsrv.ini`, because FLServer only loads what is in there. If you never use FLWatcher, add this line yourself, at the end of the section.

### Removing It

Shut down the server. Delete the line `FLHook.dll` in `EXE\dacomsrv.ini`, and then `FLHook.dll`, `FLHook.json`, `FLWatcher.exe` and the folders `plugins` and `config` in `EXE`.

## Installing It on Linux

The easiest way is the [Docker image](docker.md), which has the server, FLHook and Wine. It can also run [mods](docker.md#mods). The rest of this section is for servers without Docker.

FLServer and FLHook run in Wine. The steps are the same as on Windows [without the installer](#installing-it-without-the-installer), and you also need this:

- **The 32-bit part of Wine.** On a 64-bit Debian, for example, that is the package `wine32`, after `dpkg --add-architecture i386`.
- **The game.** Copy the complete folder from a computer where it is installed and patched.
- **The Visual C++ Redistributable** for x86, in the same Wine prefix as the server: `wine vc_redist.x86.exe`. If it doesn't accept the version of Windows, choose Windows 10 in `winecfg`.
- **Some parts of Windows**, which [winetricks](https://github.com/Winetricks/winetricks) installs: `winetricks directplay mfc42 riched30`. In the [forum of The Starport](https://the-starport.com/forums/post/61258), others who run FLServer in Wine recommend these. The first one is for the connections of the players, and without the last one, FLServer can crash when it is closed.
- **A display.** FLServer and FLHook have windows, so they don't start without one. This can be a desktop that you open with remote desktop or VNC. If you never want to see the windows, a virtual display such as Xvfb is enough. Then set `openWindow` to `false`, and use the [admin socket](admin-socket.md) or the commands in the game.

## The Server List

Players find servers in the game under *Multiplayer* > *Internet*. The list server of Microsoft that Freelancer uses for this is gone, but there are two others:

| Address | Website |
| --- | --- |
| `gun.fllistserver.com` | [FLListServer](https://fllistserver.com) |
| `gun.freeport7.org` | [Freeport 7](https://servers.freeport7.org) |

Players only see the list that their own game uses, so it is best to be in both. FLHook takes care of the second one:

1. Open `EXE\freelancer.ini`. In the section `[ListServer]`, change the line that starts with `hostname` to `hostname = gun.fllistserver.com`. Freelancer: HD Edition already has this.
2. FLServer asks for the settings of the server when it starts for the first time. Switch on *Make Your Server Internet Accessible* there. To change it later, close FLWatcher and the server, and start `FLServer.exe` once yourself, which asks again.
3. Start the server again. The console and `EXE\logs\FLHook.log` say for each list when the server is in it, or why it isn't.

If you don't want to be in the list of Freeport 7, remove it from *More server lists* in the [settings of FLHook](reference/settings.md#general).

### The ID of the Server

A list server knows your server by an ID, which is in the file `accounts.cfg` in the folder `Accts\MultiPlayer` with the characters. FLServer creates this file when it starts for the first time.

- **If you move the server to another computer,** take `accounts.cfg` with you. The game of each player has a separate account for each ID, so with another one, nobody sees their characters. Stop the old server before you start the new one.
- **If you copy a server to run both,** for example to try something, delete `accounts.cfg` in the copy before you start it. Otherwise, a list server can refuse the second one, and the console says `has refused the server`. Players have other accounts on the copy then, and don't see the characters that they have on the first server.

## Which Plugins to Start With

Without any plugin, FLHook already [corrects mistakes of the game](game-fixes.md) such as known crashes. All plugins are in the folder `plugins`, but at first only these are switched on, because they are a good start for any server:

| What for | Plugins |
| --- | --- |
| Playing together | [Chat](plugins/chat.md), [AFK](plugins/afk.md), [Mark](plugins/mark.md), [Friend or Foe](plugins/friend_or_foe.md), [Login Sound](plugins/login_sound.md) |
| Credits and goods | [Autobuy](plugins/autobuy.md), [Bank](plugins/bank.md), [Depot](plugins/depot.md), [Hangar](plugins/hangar.md) |
| Characters and ships | [Rename](plugins/rename.md), [Character Restarts](plugins/character_restarts.md), [Wardrobe](plugins/wardrobe.md), [Ship Customization](plugins/ship_customization.md) |
| Players against players | [Betting](plugins/betting.md), [Bounty Hunt](plugins/bounty_hunt.md), [Kill Tracker](plugins/kill_tracker.md), [Tax](plugins/tax.md) |
| Something to do | [Daily Tasks](plugins/daily_tasks.md), and [Wave Defence](plugins/wave_defence.md) with [NPC Control](plugins/npc_control.md) and [Solar Control](plugins/solar_control.md), which it needs |
| Keeping it fair | [Anti Jump Disconnect](plugins/anti_jump_disconnect.md), [Connection Monitor](plugins/connection_monitor.md) |
| Small helpers | [Misc Commands](plugins/misc_commands.md) |

Their settings are for the universe of the original game. With a mod that has other systems, bases or ships, go through them first.

The greeting and the tips of Chat are only examples, so change them before others join.

You can switch each of them off, and others on, in the tab [Plugins](window.md#plugins) of the window. Each page of the [plugins](plugins/README.md) says what they do. Some change the game right after they are switched on, so read their pages first, for example that of [Mining Control](plugins/mining_control.md), with which players get a lot less ore than usual until you have adapted it.

## The Next Step

Get to know [the window](window.md), and then [make yourself an admin](admins.md).
