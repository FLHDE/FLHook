# FLHook: HD Edition

[![Checks](https://github.com/FLHDE/FLHook/actions/workflows/checks.yml/badge.svg?branch=master&event=push)](https://github.com/FLHDE/FLHook/actions/workflows/checks.yml?query=branch%3Amaster)
[![Discord](https://img.shields.io/discord/873144025350295612?label=Discord&logo=discord&logoColor=white&color=5865F2)](https://discord.gg/HkAeTaFVQk)
[![Maintained](https://img.shields.io/badge/Maintained%3F-yes-green.svg)](https://github.com/FLHDE/FLHook/graphs/commit-activity)
[![License](https://img.shields.io/github/license/FLHDE/FLHook)](LICENSE)

[![Quality gate status](https://sonarcloud.io/api/project_badges/measure?project=FLHDE_FLHook&metric=alert_status)](https://sonarcloud.io/summary/new_code?id=FLHDE_FLHook)
[![Reliability Rating](https://sonarcloud.io/api/project_badges/measure?project=FLHDE_FLHook&metric=reliability_rating)](https://sonarcloud.io/summary/new_code?id=FLHDE_FLHook)
[![Security Rating](https://sonarcloud.io/api/project_badges/measure?project=FLHDE_FLHook&metric=security_rating)](https://sonarcloud.io/summary/new_code?id=FLHDE_FLHook)
[![Maintainability Rating](https://sonarcloud.io/api/project_badges/measure?project=FLHDE_FLHook&metric=sqale_rating)](https://sonarcloud.io/summary/new_code?id=FLHDE_FLHook)
[![Reliability issues](https://sonarcloud.io/api/project_badges/measure?project=FLHDE_FLHook&metric=software_quality_reliability_issues)](https://sonarcloud.io/summary/new_code?id=FLHDE_FLHook)
[![Security issues](https://sonarcloud.io/api/project_badges/measure?project=FLHDE_FLHook&metric=software_quality_security_issues)](https://sonarcloud.io/summary/new_code?id=FLHDE_FLHook)
[![Maintainability issues](https://sonarcloud.io/api/project_badges/measure?project=FLHDE_FLHook&metric=software_quality_maintainability_issues)](https://sonarcloud.io/summary/new_code?id=FLHDE_FLHook)
[![Technical Debt](https://sonarcloud.io/api/project_badges/measure?project=FLHDE_FLHook&metric=sqale_index)](https://sonarcloud.io/summary/new_code?id=FLHDE_FLHook)
[![Duplicated Lines (%)](https://sonarcloud.io/api/project_badges/measure?project=FLHDE_FLHook&metric=duplicated_lines_density)](https://sonarcloud.io/summary/new_code?id=FLHDE_FLHook)
[![Lines of code](https://sonarcloud.io/api/project_badges/measure?project=FLHDE_FLHook&metric=ncloc)](https://sonarcloud.io/summary/new_code?id=FLHDE_FLHook)

FLHook adds to the server of Freelancer what it lacks: commands for players and admins, bans, daily restarts, protection against known crashes, a program that starts the server again if it crashes or hangs, and a window to control all of this. More than 40 plugins add banks, bounties, crafting, new rules and much more.

[![Download the installer for Windows](docs/images/download-installer.svg)](https://github.com/FLHDE/FLHook/releases/latest/download/FLHook-setup.exe)
[![Download the zip file](docs/images/download-zip.svg)](https://github.com/FLHDE/FLHook/releases/latest/download/FLHook.zip)
[![Get the Docker image](docs/images/download-docker.svg)](docs/docker.md)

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

## Use of AI

Most of the rework for version 2027R1 was written by an AI, Claude by Anthropic: code, tests, the guide and this page. Raikkonen decided what to build and what to change. The parts that are older than that were written by the people in the credits.

Automatic tests check FLHook, but they don't find every mistake. If something doesn't work, please tell us.

## Credits

### FLHook

* Initial FLHook development by mc_horst.
* Versions 1.5.5 to 1.6.0 by w0dk4.
* Versions 1.6.0 to 2.0.0 based on open-source SVN, supervised by w0dk4.
* Versions 2.1.0 and later on Github, supervised by FriendlyFire.
* Versions 4.0.0 and later on Github, supervised by Laz and Raikkonen. FriendlyFire started the rewrite.

FLHook uses a heavily modified version of `flcodec.c`.

The tab [Characters](docs/window.md#characters) of the window is based on the idea of **DS Account Manager** by **cannon**, **josh**, **ktstgt** and **M1C**.

### Plugins

We have changed the plugins so much that it would be unfair to the original authors to leave their names on them. What is good about them is often still their idea, and the mistakes are ours. So here is everyone who has written, ported or improved the plugins that these are based on:

* **Cannon** wrote more of them than anyone else: Anti Jump Disconnect, Cargo Drop, Character Restarts, Chat, Community Goals, IP Ban, Mining Control, Misc Commands, Purchase Restrictions, Rename, Ship Customization, Spin Protection, System Sensor and a part of Reputation Rules. The protection against crashes in FLHook itself was the plugin Crash Catcher by Cannon.
* **||KOS||Acid** wrote Bounty Hunt and Kill Tracker, and the plugins for FLHook 2.0 that became Crafting, Docking Rules, Hull Regeneration, Jump Drive, Repair Guns and Reputation Rules.
* **Raikkonen** wrote AFK, Betting, Login Sound, Solar Control, Status File, Wardrobe and Wave Defence, and ported most of the older plugins to FLHook 4.0.
* **Aingar** ported Autobuy, whose first author we don't know, and developed and cleaned up many others.
* **Laz** (Lazrius) wrote Depot, and Bank together with Nen, and ported Crash Catcher to FLHook 4.0.
* **Nen** (MrNen) wrote Bank together with Laz, ported Character Restarts, Ship Customization and Wardrobe, and tested a lot.
* **IrateRedKite** wrote Daily Tasks and Startup Solars.
* **w0dk4** wrote Connection Monitor and Story Missions.
* **88Flak** wrote Death Penalty, **M0tah** Mark, **MadHunter** Arena, **Nekura Mew** Tax, **Shiniri** Loot Tables, and the developers of **Discovery** NPC Control, together with Raikkonen.
* **Skotty** and **Nekura** of **Freelancer: Sirius Revival** allowed us to take over features of [their server plugin](https://github.com/Freelancer-Sirius-Revival/FLSR): the corrections of what players notice in [Mistakes of the Game](docs/game-fixes.md), the plugins Friend or Foe (their IFF by Skotty), Insurance, Missions with the format of its files, Carrier (by Skotty) and Cloak (by Skotty, together with an older one by Cannon), the limit of players per IP address in IP Ban, the rules for names in Rename, the shared reputation of groups in Reputation Rules, the hidden marks of invisible ships in Mark, and the idea of a bot on Discord that lists the players come from there.
* **adoxa** had the idea for Hangar, and wrote one of the fixes for crashes.
* **Crazy**, **CzaroMain**, **FriendlyFire**, **Schmackbolzen**, **wire0** and **zibbizor** fixed and improved many things.

If somebody is missing, please tell us.
