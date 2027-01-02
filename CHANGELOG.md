# Changelog

## 2027R1-rc5

What has changed since [2027R1-rc4](https://github.com/FLHDE/FLHook/releases/tag/v2027R1-rc4).

### New
- Whoever mistypes a command gets the one that is similar: `/engine chance 7` is answered with `Do you mean /engine change <number>?`. Before, the answer was only `That is too much. Usage: /engine`. If none is similar, FLHook lists those of the same group. This also works for the commands of admins.
- The warnings and errors of the console are also in `logs/FLHook.log`, so they are still there after a restart, and servers in Docker without a window have them in `docker compose logs`. A warning that repeats is only written once an hour.
- FLHook says for each list server whether it has accepted the server, also for the one that FLServer knows itself. The guide explains [the ID of the server](docs/installation.md#the-id-of-the-server), which a copy of a server must not share with the first one.

### Fixed
- FLHook said that the server is in a list as soon as it had sent its name there, even if the list server refused it.
- Status File: after a crash, the file still had the players from before until somebody joined. Now it is also written when the server has started.
- The reason for an automatic restart was on the console twice.
- For your own plugins: when all plugins are unloaded, `ImportPluginCommunicator` no longer returns what they have offered.

## 2027R1-rc4

What has changed since [2027R1-rc3](https://github.com/FLHDE/FLHook/releases/tag/v2027R1-rc3).

### New
- Ship Customization: engines in `notOffered` can't be chosen, but players who have one can still change to another one of its group.
- `/help` no longer shows `/universe` to players whose normal chat goes to everyone. It still works.
- For your own plugins: they can rename characters by the rules of [Rename](docs/plugins/rename.md#for-other-plugins), and ask [Ship Customization](docs/plugins/ship_customization.md#for-other-plugins) what players can change and what it costs. New plugins no longer have to be added to `CMakeLists.txt`, their folder is enough.

### Fixed
- `/rename` took the credits before the character was renamed. If that did not work, for example because somebody else got the name in the meantime, they were lost. Now it only costs something if it works.
- `/movechar` did the same if there was no room for the character any more, and also deleted its code. Now it costs nothing then, and the code stays.
- The wait time after a `/rename` did not work for characters whose name begins with a tag in square brackets, such as `[LN]-Bob`.

## 2027R1-rc3

What has changed since [2027R1-rc2](https://github.com/FLHDE/FLHook/releases/tag/v2027R1-rc2).

### New
- `helpMessage` switches off the line about `/help` that players see when they log in. This is for servers whose greeting already says it.
- `/help` shows 20 commands on each page instead of 10, which is about as much as the game can show at once.

### Fixed
Thanks to Nekura, who found the first four of these and explained each of them in detail.
- With `dieMsg` switched off, or without a text for this kind of death, plugins did not notice that a player had died. Bounty Hunt and Betting paid nothing then, Cargo Drop dropped nothing, and Kill Tracker told nobody.
- Daily Tasks and Community Goals counted purchases that Purchase Restrictions had refused, so players got a reward for nothing.
- Bounty Hunt paid the wrong player if the target was killed or left in the last minute after the time was over, or if the killer could not have more credits. Now this is decided once, and credits that can't be paid yet are paid to the same player later.
- Daily Tasks: a new day could start up to an hour later than `resetHour`.
- When players log in, the greeting comes first now, and then the other messages, for example about daily tasks, mail and `/help`.

## 2027R1-rc2

What has changed since [2027R1-rc1](https://github.com/FLHDE/FLHook/releases/tag/v2027R1-rc1). That page also tells what is new compared to FLHook 4.0.

### New
- The window has a tab with [all characters](docs/window.md#characters), also those whose players are offline. You can search them, and change their place, credits, ship, equipment, cargo and reputation. The last change can be undone. The idea comes from DS Account Manager.
- `movechar` moves a character to another account, or all characters of an account at once. This is for players who [no longer get into their old account](docs/moderation.md#players-who-have-lost-their-account).
- `beam`, `setrep`, `getrep`, `resetrep`, `enumcargo`, `addcargo` and `removecargo` also work for characters who are offline.
- `restorechar` undoes the last change to a character who was offline.
- The window has a list of the rights for `setadmin`. Several rights can still be typed, with commas between them.
- The search in the tab Commands finds several words, in any order.

### Fixed
- Players saw the greeting again after each death. Now they only see it when they log in with a character.
- Daily Tasks listed all tasks at each login, and after each death. Now there is only one line, on the first login of the day with each character, and `/tasks` shows the list.
- Daily Tasks could give a player the same kind of task several times a day, for example to destroy one, two and three player ships. Now each task is of a different kind, as long as there are enough kinds.
- Bounty Hunt: if an NPC killed the target, the hunt ended as soon as the target respawned. Now it goes on.
- Chat: `/reply` and `/target` no longer reached players who had died after their last message.
- `setadmin` accepted rights that don't exist, so a typing mistake made somebody an admin without any rights. Now it tells which rights there are.
- `writecharfile` did not work for characters who are offline, and the server overwrote the file of those who were online. Now it works for both, and kicks the player.
- `rename` lost the mail of the character. Only `/rename` of the plugin Rename kept it.
- A character could get lost if a plugin moved it to an account that already had five.
- Rename: the time between two renames was forgotten when a character moved to another account, but not when it was deleted. So a new character with the same name could not be renamed at once.
- Amounts of credits looked different if Windows was not in English, for example 5.000. Now they always have commas.
- NPC Control: the example of an NPC that appears when the server starts looked at Planet Manhattan instead of away from it. This is only different on new servers.

## 2027R1-rc1

The first version of FLHook: HD Edition. It is based on FLHook 4.0.33, but most of it has been rewritten. Versions now have the year and a number, so this is the first one of 2027.

### Coming from FLHook 4.0
- Set it up as if for the first time. Most settings have new names or places, and those of 4.0 are not converted. The [guide](docs/README.md) tells how.
- Remove the old DLLs from `EXE\plugins`. Many plugins have a new file name, and FLHook refuses the old ones.
- Characters, mail, clan tags and the credits in the bank are kept. What players have stored in the Warehouse is not.
- Plugins of others have to be adapted and compiled again. FLHook no longer loads plugins that were made for another version.

### New
- A window to control the server, instead of the console. It shows the players and the chat, switches plugins on and off, has a form for every admin command, and explains every setting. Bases, ships, items and factions can be chosen from lists. With `openWindow` set to `false`, the console is back.
- An installer. It checks the server, installs FLHook with all plugins and what they need, and keeps a backup of the FLHook that was there before.
- A [Docker image](docs/docker.md) with a complete server for Linux. A folder with a mod can be added to it.
- The server can be in several server lists at once. FLServer only knows one, and `moreListServers` adds others, by default `gun.freeport7.org`.
- A guide for admins in the folder `docs`, with a page for each plugin. It also lists what is said in all voice lines and cutscenes of the game.
- FLWatcher: a small program that starts the server, and starts it again if it crashes or hangs. It works on Windows and Linux, and has nothing to set up. It also adds FLHook to `dacomsrv.ini`.
- Daily restarts, at 3:00 or at the times that you choose. You also decide when players are warned, and with which text. `/nextrestart` shows them how long it is until then.
- The server also restarts if it uses too much memory or gets too slow.
- `.shutdown` can count down and warn the players. `.cancelshutdown` stops it.
- `.enableplugin` and `.disableplugin` also decide whether a plugin is loaded when the server starts again. By default, only the 24 plugins that every server can use are loaded, instead of all in the folder.
- `/list` shows who is online, with their ID, faction and ship. `/givecash`, `/invite` and all other commands for players accept a name, a part of it, an ID, `me` or `target`.
- `/universe` or `/u` sends a message to everyone on the server. The normal chat goes to everyone too, because most servers have few players. `defaultChat` changes that. `/set universechat off` is for players who only want to read their own system.
- `disabledCommands` switches off any command for players.
- The admin socket can be limited to one address with `bindAddress`.
- FLHook corrects small mistakes of the game with shields, engines, jump gates, missions and nanobots, like on [Freelancer: Sirius Revival](https://github.com/Freelancer-Sirius-Revival/FLSR). The [guide](docs/game-fixes.md) tells which, and the settings under `fixes` switch them off.

New plugins:
- Bank: a simple bank for all characters of an account, with `/bank balance`, `/bank deposit` and `/bank withdraw`. It replaces Cash Manager.
- Discord: a bot on Discord shows how many players are online, and lists them with `/online`. It can also connect the chat of the game to a channel. The idea comes from the bot of Freelancer: Sirius Revival.
- Hangar: leaves ships with their equipment and cargo at a base.
- Wave Defence: `/wave` starts a battle for a group against waves of enemies, with a reward for each wave. Its settings have an example with five waves, whose leaders are characters from the story of the game.

New plugins, ported from the [FLHook 2.0 plugins of ||KOS||Acid](https://sourceforge.net/projects/kosacid/files/):
- Crafting (was build): turns cargo into other items.
- Docking Rules (was DockRestrict and docktag): tags, items or a toll for bases, jump gates and jump holes.
- Hull Regeneration (was regarmour and NPCHeal): slowly repairs ships and stations.
- Jump Drive (was ftl): jumps to another place in the system, or through a distant gate.
- Repair Guns (was RepairGun): guns that repair what they hit.
- Reputation Rules (was repbytag, repbyitem and RepFixer): limits reputations by tag or by item.
- Three of their ideas are in other places: bound items in Purchase Restrictions (from Itemrestrictions), titles in Kill Tracker (from killcounter), and `/list` (from list).

New plugins, ported from the [server plugin of Freelancer: Sirius Revival](https://github.com/Freelancer-Sirius-Revival/FLSR):
- Carrier: players can dock at the large ships of others, and leave them where these are then.
- Cloak: players can make their ship invisible if they have an item that you choose. FLHook had an older plugin for this until 2023, but it needed a changed game. This one doesn't.
- Friend or Foe (their IFF): players can make others their friends or enemies, and whoever attacks somebody becomes an enemy of the group.
- Insurance: players pay a deposit when they undock, and get their ship repaired and refilled for it at the next base, also after they have died.
- Missions: players fly missions that you write in text files, with NPCs, stations, dialogs and rewards. They can also be on the mission boards of bases.

New in the other plugins:
- Character Restarts (was Restarts) comes with 47 characters, for nearly every faction of the game.
- Community Goals (was Event): `/goals` shows players how far the goals are.
- Depot (was Warehouse) is part of the build again.
- IP Ban: `connectionsPerIp` limits how many players can be online from the same IP address. The idea comes from Freelancer: Sirius Revival.
- Kill Tracker: titles for the number of kills.
- Mark: ships that are invisible lose their marks until they can be seen again, like on Freelancer: Sirius Revival.
- NPC Control: the voice and the look of each NPC can be chosen, and NPCs answer when players hail them. NPCs without a name get one that fits to their faction, and they talk on the radio while they fight.
- Purchase Restrictions: items can be bound to a player, who can't give them away.
- Rename: `allowedSigns` and `refuseUnreadableNames` limit the letters of names, like on Freelancer: Sirius Revival. `asciiNamesOnly` is now also checked with `/rename`.
- Reputation Rules: `shareWithGroup` gives everyone in a group the reputation for the ships and stations that one of them destroys, like on Freelancer: Sirius Revival.
- Ship Customization (was Light Control): `/engine` changes the engine of a ship to an equal one.
- Solar Control: `airlockDockRange` decides from how far away players can dock at an airlock.
- Story Missions (was Dynamic Missions) works as a plugin. `.storystart` starts a mission of the story for a player.

### Changed
- All settings have been sorted, have clearer names, and are explained in the window and in the guide. Values that aren't allowed go back to the default, with a message in the console.
- Choices, colors and formats are words in the settings files, for example `"AtLeast"`, `"#FFA500"` and `"Bold"`, instead of numbers.
- `.reloadplugin` lets a plugin read its settings without unloading it, so for example open bounties are kept.
- A mistake in a settings file no longer resets everything in it. The file is kept, and the console says what is wrong.
- Before FLHook removes something from a settings file, for example because a new version doesn't have this setting anymore, it makes a copy with `.old` at the end of the name.
- Answers are in plain sentences instead of `ERR` and `OK`. Only programs on the admin socket still get those.
- `/help` lists every command that is switched on, page by page. `/help <command>` explains it.
- The admin socket stays closed until the password `SuperSecret` has been replaced. Only programs on the same computer can connect, unless you change `bindAddress`.
- Every plugin has one name for its DLL, its settings file and in commands.
- Crash Catcher is a part of FLHook, so every server is protected against known crashes. The distances of NPCs are in the settings of FLHook, under `npcs`.
- The settings for death messages, encrypted characters and the size of groups are used as soon as they are saved.

These plugins have a new name:

| FLHook 4.0 | Now |
| --- | --- |
| Advanced Startup Solars | Startup Solars |
| Cash Manager | Bank |
| Condata | Connection Monitor |
| Dynamic Missions | Story Missions |
| Event | Community Goals |
| Light Control | Ship Customization |
| Message | Chat |
| NPC Spin Protection | Spin Protection |
| Restarts | Character Restarts |
| Sound Manager | Login Sound |
| Stats | Status File |
| Warehouse | Depot |

These commands have changed:

| FLHook 4.0 | Now |
| --- | --- |
| `/maillist`, `/mailread`, `/maildel` | `/mail`, `/mail read`, `/mail delete` |
| `/ids` | `/list` |
| `/ignorelist`, `/delignore` | `/ignore`, `/unignore` |
| `/invite$`, `/pm$` and others with `$` | The normal command, with the ID instead of the name |
| `/lastpm`, `/showmsgs`, `/showrestarts` | `/reply`, `/setmsg`, `/restart`, each without anything after it |
| `/acceptduel`, `/acceptffa`, `/cancel` | `/duel accept`, `/ffa accept`, `/duel cancel` or `/ffa cancel` |
| `/bountyhunt` | `/bounty place`, and `/bounty` for the list |
| `/showtasks`, `/resettasks` | `/tasks`, `/tasks reset` |
| `/warehouse` | `/depot` |
| `/groupmark`, `/groupunmark`, `/unmarkall` | `/mark group`, `/unmark group`, `/unmark all` |
| `/ignoregroupmarks` | `/set groupmarks` |
| `/maketag`, `/tagpass`, `/droptag` | `/tag create`, `/tag password`, `/tag delete` |
| `/togglelights` | `/lights toggle` |
| `/wardrobe list`, `/wardrobe change` | `/wardrobe head` or `/wardrobe body`, with a name to change it |
| `.getplayers`, `.getplayerinfo` | `.players`. The old ones still work. |
| `.startmission`, `.endmission` | `.storystart`, `.storystop` |

### Fixed

Rights:
- Admins without the right for it could use the commands of superadmins.
- `.reloadbans`, `.getstats` and the `.kick` of Connection Monitor didn't check any rights.
- `/movechar` moved characters that had no code to anybody's account.

Crashes and stability:
- After a crash that FLHook had prevented, calculations of the game could go wrong. A ship could get a place that is no number then, which brought the server down some minutes later.
- When a plugin or an admin destroyed a ship, Community Goals, Daily Tasks, Death Penalty and Kill Tracker read something else instead of the damage. They could fail, or count it for the wrong player.
- The server didn't start if its folder was not writable, or if a port of the admin socket was in use.
- One plugin with a mistake in a timer could stop the whole server.
- The clock started again at 0 every 49.7 days. Bans, bounties and delayed kicks at that moment never ended.
- Crash Catcher, which is now a part of FLHook, didn't catch crashes, and one of its patches had switched off a part of the NPC behaviour.
- A mistake of the game: accounts with several characters and a lot of different cargo could crash the server at every login. It depended on what was at byte 10,240 of their character list. FLHook prevents that now.
- A mistake of the game: characters could be lost, or go back to an earlier state, if another program (for example a virus scanner) used their file while the server saved them. FLHook replaces the file in one step now, and tries again.
- Commands for the player who is targeted, for example `/duel`, caused an exception if that player had just left the server.
- If somebody gave credits to a player whose game was still loading, the server thought that the player was on their last base, although they were in space.
- If a player was moved to two bases at once, for example by a program on the admin socket, they were on the first base, but in the system of the second. They could not undock then. FLHook refuses the second move now.
- The server crashed after Solar Control had been unloaded.
- Crashes in `/showscan` without a scan, and in Startup Solars if another plugin was missing.
- FLHook wrote behind the end of its list of players when a character was created.
- After an error while something was sent to a player, plugins were no longer called for this until the server restarted.
- The server crashed if a player left or died right after being moved to a base in the same system, for example with `.beam`.
- Radio messages of NPCs stopped the server for some milliseconds each time.
- Without a console, FLHook used a whole processor core.
- NPCs didn't come back after the load of the server had dropped below `disableNPCSpawns`.
- The log had a warning about an unknown player when somebody left at the wrong moment, although nothing was wrong.

Settings, characters and credits:
- Letters such as ü in a settings file or a clan tag were lost.
- A failed save could delete a character.
- Credits for characters that were offline could get lost, for example if their file was encrypted or the player was online with another character.
- `/givecash` could double credits or lose them.
- What plugins store for a character was forgotten at each login if characters are encrypted, for example `/autobuy` and `/setmsg`.
- `/dp off` and what players had chosen about group marks were forgotten at each login.

Admin commands:
- `.help` printed nothing.
- `.rename`, `.deletechar`, `.readcharfile`, `.authchar` and `.setaccmovecode` didn't work, or only for players who were online.
- `.setcash` without an amount took all credits.
- FLHook looked for a ban at the player who had the same client ID before. So a banned player could get in, and the next player was refused instead.
- `.beam` could choose a base with the same name that isn't in space, and allowed 14 of the bases that damage an account.
- `.pull` didn't work. `.move` accepted places far outside of the system, from which the server crashes, and `.move` and `.chase` also ran for admins on a base.
- `.printminezones` was missing.
- Messages to a system and to everyone had lost their colors.
- Commands for the targeted player didn't work.
- Plugins that should not be loaded at the start were loaded anyway.

Admin socket:
- Events had placeholders instead of names and IDs in them.
- Commands got lost on the encrypted ports, and the log had the wrong port.
- `isonserver` answers in the way that other programs expect, and `kickban` works.

For players:
- Deaths that nobody has caused, such as flying into a sun, had no message, and no event on the admin socket.
- Amounts such as `5000m` and `5o00` were read as something else.
- Ignoring the private messages of one player blocked those of everybody.
- `/ignorelist` and `/maillist` showed wrong names and page numbers, and mail that had been read still counted as unread.
- `/stuck` only noticed movement in some directions.
- The rules for the names of new characters had no effect.
- Players no longer stayed in their group when they changed the character, although `persistGroup` was on.
- Dice, coins and other things that depend on chance came in the same order after every start.
- Many commands failed without saying why.

Plugins:
- AFK: `/back` could end the status of another player, and every command ended it. Whoever writes with `/pm` is told as well.
- Anti Jump Disconnect: players whose ship was already gone were not banned.
- Arena: characters were loaded twice, and the way back was lost if the jump back failed.
- Autobuy: credits could go below zero, the cargo hold could be filled with ammo, and some ammo was bought twice. Bases that belong to nobody sell too. Each character has its own choice.
- Betting: both players pay when a duel is accepted, so nobody can avoid it. A free-for-all without opponents is paid back. A docking that is refused or cancelled no longer ends a duel. A player who leaves the server gives up the free-for-alls in all systems, not only in one.
- Bounty Hunt: taking back a bounty removed all newer ones as well, only the first of several was paid, the time left was wrong, and a bounty never ended if the character that got the credits had been deleted.
- Cargo Drop: the container from the settings was ignored, and cargo was dropped twice after a reload.
- Chat: messages with swear words were sent anyway. `/reply` could reach somebody else after a player had changed the character.
- Community Goals: goals for cargo could never be reached, and ships that NPCs destroyed counted too.
- Connection Monitor: new players got the values of the player who had left, and could be kicked for them. The reason of a kick was ignored, and nobody was kicked while the load of the server was 0.
- Daily Tasks: kills were forgotten after logging in again, destroying the own ship counted as a kill, and the duration in the settings was ignored.
- Depot: gave unlimited nanobots, shield batteries and ammo, and could be used while trading.
- IP Ban: only the first player with each ID was checked after a start.
- Kill Tracker: `/kills <name>` showed the own kills. Kill streaks and damage were wrong.
- Loot Tables: the items from the settings were never dropped.
- Mark: marks and settings were not restored, and a group mark could be on the wrong ship.
- Mining Control: bonuses were given for the wrong guns, everything that isn't a rock gave ore as well, zones without settings never recharged, and the last ore in a field was lost.
- Misc Commands: `.smiteall`, `/me` and `/do` left out players if somebody was in the character selection.
- Misc Commands and Wave Defence: whether their music was faded in or played only once depended on what was in the memory of the server.
- NPC Control: about half of the values for pilots were read wrongly, so NPCs flew and fought in another way than they should. `.aicome` and `.aifollow` also called NPCs in other systems. The headsets of the pilots were never shown.
- Rename: the same tag could be created twice, and characters with a new name or account were only known after a restart. `/movechar` took credits for a character that was on the account already.
- Rename, Character Restarts and Wardrobe: one player who didn't leave held up the changes of everyone else.
- Status File: a letter such as ü in the name of a ship or system left the list of players empty.
- Ship Customization: some lights could be changed without paying.
- Solar Control: stations of missions had no loadout, solars in systems without a base could crash the server, and solars could appear again at each login.
- Story Missions: if the player had been moved to another system during a mission, it stayed after they had left, and crashed the server later.
- System Sensor: was switched off when the player entered a trade lane or a jump gate.
- Tax: worked only in peaceful systems instead of everywhere else. Leaving the server to avoid a tax had no consequences, and `/pay` could lose the credits.

### Removed
- `/automark`.
- Cash Manager with its passwords and transfers. See Bank.
- Settings that had no effect.

### For programmers
- FLHook is built with CMake and Visual Studio 2026. Libraries come from vcpkg, and the headers of the game are in this repository instead of the submodule FLHookSDK.
- `ctest` starts the server of the game with FLHook and all plugins, and tries what players and admins do.
- Commands and settings are defined once, with their types and explanations. Help, window, guide and checks use these.
- `DescribePlugin` has the names and the description of a plugin, so the window also knows what the plugins do that are switched off.
- The code is sorted by topic, `docs/CONTRIBUTING.md` tells where things are. Crash dumps and the log say more about errors.
- Every function has a comment with its arguments and its result, which Visual Studio shows.
- Variables, members, types and functions have names of whole words, such as `characterName` instead of `wscCharname`, `CargoInfo` instead of `CARGO_INFO` and `ToWide` instead of `stows`. The headers of the game keep theirs.
- The priority of a hook has an effect again: plugins with a higher one are called first. FLHook had ignored it since February 2023.
- `Hk::Admin::LightFuse` lets fuses burn for as long as they should. Everything in them had happened at once.
- New helpers in `Hk::Npcs`: NPCs of plugins can dock, use jump gates and trade lanes, and talk on the radio like those of the game, and dock together with others. They can also get the names, the voices and the looks that the pilots of their faction have.
- New helpers for what several plugins had on their own: `Hk::Message::CreateText` and `JoinTexts`, `Hk::Solar::Exists` and `CreateReputation`, `Hk::Personalities::SetPersonality`, `FindFaction`, `IsLoadout`, and `DataManager::GetPath`.
- New helpers for solars, for the way through jump gates and for the best path through trade lanes (`Hk::Player::FindBestPath`), and hooks for finished radio messages and for the lists of mission boards.
- Removed the template for Visual Studio, Doxygen and `sonar-project.properties`.

## 4.0.33
- Changes to ensure that npc.dll can't cause a crash when attempting to spawn an invalid NPC entry.

## 4.0.32
- Properly expose data for CreateUserDefinedSolarFormation() so objects spawned this way can be tracked by other plugins.

## 4.0.31
- Fixed a case in Advanced Startup Solars where randomly placed solars could occupy the same position

## 4.0.30
- Adjusted the project file to ensure that Advanced Startup Solars is properly included in the build

## 4.0.29
- Advanced Startup Solars: Finer control over solars that spawn on startup, requires solar.dll and npc.dll to function
- Fix the IPC interface for `CreateUserDefinedSolarFormation()` in solar control

## 4.0.28
- Improve checks for spawning NPCs
- Implement 'Solar Control': Spawn solars and formations of solars via admin command.

## 4.0.27
- Improved functionality of loot tables plugin: weights & drop counts are now more customisable, reverted to weight based system instead of percentages.

## 4.0.26
- Add checks for NPC defined in npcInfo. If you define a shipArch, reputation or pilot that's invalid, the FLHook console will log an error.
- Add a check to ensure that invalid NPCs cannot be spawned via startupNpcs, which would cause the server to crash.

## 4.0.25
- Fixed some major issues with daily_tasks.

## 4.0.24
- Add checks for NPC defined in npcInfo. If you define a shipArch, reputation or pilot that's invalid, the FLHook console will log an error.
- Add a check to ensure that invalid NPCs cannot be spawned via startupNpcs, which would cause the server to crash.

## 4.0.23
- Fixed some major issues with daily_tasks.

## 4.0.22
- Add call to Release() after a CObject::Find that was causing poor performance.

## 4.0.21
- Create 'daily_tasks' a plugin that assigns basic daily tasks to player accounts for them to complete.

## 4.0.20
- Fixed issue where repair cost was not fetched from base inis.
- Fixed CargoDrop and Condata that wouldn't compile as a result of a breaking SDK change.

## 4.0.19
- Updated the SonarScan to use version 17 of Java, as 11 is no longer working and causes the pipeline to fail.
- Updated SonarScan to 5.0.1.3006

## 4.0.18
- Changed IServerImpl::RequestBestPath hook to use new BestPathInfo struct
- Added Hk::Player::SendBestPath function which sets the waypoints of a player

## 4.0.17
- Provided configs for 0x86AEC, 0x84018, 0xD3D6E and 0x58F46 in server.dll in crash catcher. These offsets were hardcoding several values that are often changed by mods manually relating to NPC spawn and scanner range. 0 values disables each respective hook.

## 4.0.16
- Removed a PrintUserCmd from Autobuy that was printing on every repair.

## 4.0.15
- Fixed a typo in the Autobuy plugin header that caused incorrect configs to be generated.

## 4.0.14
- Fix the description of a release created by the build pipeline.

## 4.0.13
- Addressed to-do in Autobuy: adhere to Ammo Limits specified in .ini files.

## 4.0.12
- Fix the bugs reported in SonarCloud. This is mainly throwing a proper exception rather than just a string.

## 4.0.11
- Added Loot Tables plugin that allows you greater control over the loot dropped by NPCs.

## 4.0.10
- Fixed bug in CI that prevented Sonar running if there hasn't been a commit for a while.

## 4.0.9
- Fixed bug in Stats plugin where data was not being converted to UTF-8 causing issues with non-standard characters.

## 4.0.8
- Fix bugs with NPC Control Plugin.
- Fix bug with the chase admin command.

## 4.0.7
- Fix code smells shown in SonarLint.

## 4.0.6

- Moved multikill tracking to KillTracker plugin & removed corresponding functionality
from other places in the code.

## 4.0.5

- Changed CargoDrop plugin to accept more than two commodities, amount of Hull drops now calculcated by mass rather than ship hold size.

## 4.0.4

- Update autobuy to cover miscellaneous ammo types if they are present (HP_GUN).

## 4.0.3

- Fixed exceptions on JumpInComplete hook due to improper parameter count.

## 4.0.2

- Added functionality to warehouse to list all bases a player has stored items and the quantity. 
- Fixed comparison operator with withdrawing items from storage to allow user to fill cargo to full.

## 4.0.1

- Fix commands being ignored if they begin with s, g, or l.

## 4.0.0

--- TODO: Write comprehensive list of changes for 4.0.0
