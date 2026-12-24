# FLHook: HD Edition

FLHook adds to the server of Freelancer what it lacks: commands for players and admins, bans, daily restarts, protection against known crashes, and a window to control all of this. More than 40 plugins add banks, bounties, crafting, new rules and much more.

![The window of FLHook with the list of players](docs/images/window.png)

**[Read the guide](docs/README.md)** to install it and to run a server with it.

## What Is Different

This started as a fork of FLHook 4.0 for Freelancer: HD Edition. Since then, most of it has been rewritten, with a focus on these things:

- **Simplicity.** What nobody needs is gone, in the code as well as in the commands and settings.
- **Fewer bugs.** Many old ones are fixed, in FLHook itself and in the plugins. Automatic tests start the server of the game with all plugins, and try every command.
- **Easier for players.** The commands follow the same pattern in all plugins, `/help` explains each of them, and answers are in plain words. A part of a name is enough to choose a player.
- **Easier for admins.** A window shows who is online, switches plugins on and off, and explains every setting. It isn't necessary anymore to edit files or to look up nicknames.
- **Easier to change.** FLHook compiles with a few commands, and a new plugin needs only a few lines of code.

Because so much is new, the settings of FLHook 4.0 don't work here, and its plugins have to be adapted first. Set it up as if for the first time. The [changelog](CHANGELOG.md) has everything that is new, changed or fixed.

## Guide

| For whom | Pages |
| --- | --- |
| Everyone who runs a server | [Installation](docs/installation.md), [the window](docs/window.md), [configuration](docs/configuration.md), [operating a server](docs/operating.md), [troubleshooting](docs/troubleshooting.md) |
| Admins and moderators | [Admins and their rights](docs/admins.md), [moderation](docs/moderation.md), [all commands for admins](docs/reference/admin-commands.md) |
| Players | [All commands for players](docs/reference/player-commands.md) |
| Everyone who looks for a plugin | [All plugins](docs/plugins/README.md) |
| Programmers | [Compiling and changing FLHook](docs/CONTRIBUTING.md), [the admin socket](docs/admin-socket.md) |

## Credits

### FLHook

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

### Plugins

We have changed the plugins so much that it would be unfair to the original authors to leave their names on them. What is good about them is often still their idea, and the mistakes are ours. So here is everyone who has written, ported or improved the plugins that these are based on:

* 88Flak
* adoxa
* Aingar
* Cannon
* Crazy
* CzaroMain
* The developers of Discovery
* FriendlyFire
* IrateRedKite
* ||KOS||Acid
* Laz (Lazrius)
* M0tah
* MadHunter
* Nekura Mew
* Nen (MrNen)
* Raikkonen
* Schmackbolzen
* Shiniri
* w0dk4
* wire0
* zibbizor
* The author of the original Autobuy, whose name we don't know

If somebody is missing, please tell us.
