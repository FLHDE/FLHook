# Commands for Admins

[Admins](../admins.md) tells where to type these, and what the rights are. What is in `<>` has to be there, and what is in `[]` can be left out.

<!-- all admin commands -->
## FLHook

| Command | What it does | Right |
| --- | --- | --- |
| `.getcash <player>` | Shows how many credits a character has. | cash |
| `.setcash <player> <amount>` | Sets how many credits a character has. | cash |
| `.addcash <player> <amount>` | Gives credits to a character. | cash |
| `.resetrep <player>` | Sets the reputation of a character back to that of a new one. | reputation |
| `.setrep <player> <faction> <value>` | Sets how much a faction likes a character, from -1 (hostile) to 1 (friendly). | reputation |
| `.getrep <player> <faction>` | Shows how much a faction likes a character, from -1 (hostile) to 1 (friendly). | reputation |
| `.enumcargo <player>` | Lists the cargo of a character, with the IDs that removecargo needs. | cargo |
| `.addcargo <player> <good> <count> [mission]` | Puts goods or equipment into the cargo hold of a character. With 1 as the last value, it is cargo of a mission. | cargo |
| `.removecargo <player> <id> <count>` | Removes something from the cargo hold of a character. enumcargo shows the IDs. | cargo |
| `.rename <player> <new name>` | Gives a character a new name. The player is kicked if they are online. | characters |
| `.movechar <player> <to account of player> [one/all]` | Moves a character to the account of another one. With all, all characters of the old account are moved. Whoever is on these accounts is kicked. | characters |
| `.deletechar <player>` | Deletes a character. | characters |
| `.readcharfile <player>` | Shows the file of a character. | characters |
| `.writecharfile <player> <data>` | Replaces the file of a character. The player is kicked. | characters |
| `.restorechar <player>` | Undoes the last change that an admin has made to a character who was offline. What the player has done since then is lost too. | characters |
| `.getaccountdirname <player>` | Shows the folder of the account of a character. | other |
| `.getcharfilename <player>` | Shows the name of the file of a character. | other |
| `.savechar <player>` | Saves a character now. | other |
| `.getreservedslot <player>` | Shows whether a character can join even if the server is full. | settings |
| `.setreservedslot <player> <value>` | Decides whether a character can join even if the server is full: 1 for yes, 0 for no. | settings |
| `.kick <player> [reason]` | Disconnects a player from the server. | kickban |
| `.ban <player>` | Bans the account of a character, and kicks the player. Shortcut: `kickban`. | kickban |
| `.tempban <player> <minutes>` | Bans the account of a character for some minutes, and kicks the player. | kickban |
| `.unban <player>` | Lifts the ban of an account. | kickban |
| `.kill <player>` | Destroys the ship of a player. | beamkill |
| `.getadmin <player>` | Shows the rights of an admin. | superadmin |
| `.setadmin <player> <rights>` | Makes a player an admin with these rights, separated by commas, for example superadmin or cash,kickban. | superadmin |
| `.deladmin <player>` | Takes all rights from an admin. | superadmin |
| `.beam <player> <base>` | Moves a player to a base. | beamkill |
| `.chase <player>` | Moves you to a player in the same system. Only works in the game. | superadmin |
| `.pull <player>` | Moves a player in the same system to you. Only works in the game. | superadmin |
| `.move <x> <y> <z>` | Moves you to another place in the same system. Only works in the game. | superadmin |
| `.msg <player> <text>` | Sends a message to a player. | msg |
| `.msgs <system> <text>` | Sends a message to everyone in a system. | msg |
| `.msgu <text>` | Sends a message to everyone on the server. | msg |
| `.fmsg <player> <xmltext>` | Sends a message in the XML format of the game, for example with colors, to a player. | msg |
| `.fmsgs <system> <xmltext>` | Sends a message in the XML format of the game to everyone in a system. | msg |
| `.fmsgu <xmltext>` | Sends a message in the XML format of the game to everyone on the server. | msg |
| `.getclientid <player>` | Shows the client ID of a player. | other |
| `.players [player]` | Lists the players with their IDs, where they are, and their connections, or only one player. Shortcut: `getplayers`, `getplayerinfo`. | other |
| `.xgetplayers [player]` |  Shortcut: `xgetplayerinfo`. Only for programs on the admin socket. | other |
| `.getplayerids` |  Only for programs on the admin socket. | other |
| `.getgroupmembers <player>` | Lists the group that a player is in. | other |
| `.isonserver <player>` | Shows whether a player is online. | other |
| `.moneyfixlist` | Lists the players whose credits still have to be corrected. | other |
| `.listplugins` | Lists the plugins that are loaded. | plugins |
| `.loadplugins` | Loads all plugins in the folder that are not loaded yet. | plugins |
| `.loadplugin <plugin filename>` | Loads a plugin. | plugins |
| `.reloadplugin <plugin shortname>` | Lets a plugin read its settings again. | plugins |
| `.unloadplugin <plugin shortname>` | Unloads a plugin until the server starts again. | plugins |
| `.enableplugin <plugin filename>` | Loads a plugin, now and each time the server starts. | plugins |
| `.disableplugin <plugin filename>` | Unloads a plugin, and no longer loads it when the server starts. | plugins |
| `.serverinfo` | Shows the load of the server, whether there are NPCs, and how long it has been running. | other |
| `.shutdown [minutes]` | Saves and kicks all players, and shuts the server down. With a number of minutes, it warns the players and waits that long. | superadmin |
| `.cancelshutdown` | Stops a shutdown that is still waiting. | superadmin |
| `.help` | Lists the commands that you can use. | none |

## [Connection Monitor](../plugins/connection_monitor.md)

| Command | What it does | Right |
| --- | --- | --- |
| `.getstats` | Shows the ping, the loss and the lag of all players. | other |
| `.kick <player> [reason]` | Disconnects a player from the server. | kickban |

## [IP Ban](../plugins/ip_ban.md)

| Command | What it does | Right |
| --- | --- | --- |
| `.authchar <player>` | Lets the account of a character join even if its IP address or login ID is banned. | superadmin |
| `.reloadbans` | Reads the lists of banned IP addresses and login IDs again. | superadmin |

## [Mining Control](../plugins/mining_control.md)

| Command | What it does | Right |
| --- | --- | --- |
| `.printminezones` | Shows all zones in which something can be mined. | superadmin |

## [Misc Commands](../plugins/misc_commands.md)

| Command | What it does | Right |
| --- | --- | --- |
| `.smiteall [die]` | Takes the shields of all players near you, or destroys their ships as well. Only works in the game. | superadmin |

## [Missions](../plugins/missions.md)

| Command | What it does | Right |
| --- | --- | --- |
| `.missionlist` | Lists the missions from the mission files, and what the running ones wait for. | eventmode |
| `.missionstart <mission>` | Starts a mission from the mission files. | eventmode |
| `.missionstop <mission>` | Ends a mission. Its ships and stations disappear. | eventmode |
| `.triggerstart <mission> <trigger>` | Switches a trigger of a running mission on. | eventmode |
| `.triggerstop <mission> <trigger>` | Switches a trigger of a running mission off. | eventmode |

## [NPC Control](../plugins/npc_control.md)

| Command | What it does | Right |
| --- | --- | --- |
| `.aicreate <count> <npc name>` | Creates NPCs next to you. Only works in the game. | superadmin |
| `.aidestroy` | Destroys the NPC that you have targeted, or all that were created. | superadmin |
| `.aicancel` | Takes back the orders of the NPC that you have targeted, or of all that were created. | superadmin |
| `.aifollow [player]` | Lets the NPC that you have targeted, or all that were created, follow you or another player in the same system. | superadmin |
| `.aicome` | Calls the NPC that you have targeted, or all that were created, to you. They have to be in the same system. Only works in the game. | superadmin |
| `.aifleet <fleet name>` | Creates a fleet of NPCs next to you. Only works in the game. | superadmin |
| `.fleetlist` | Lists the fleets that can be created. | superadmin |
| `.npclist` | Lists the NPCs that can be created. | superadmin |

## [Rename](../plugins/rename.md)

| Command | What it does | Right |
| --- | --- | --- |
| `.setaccmovecode <player> <code>` | Sets the code with which a character can be moved to another account. | superadmin |
| `.showtags` | Lists the tags that are reserved for clans. | superadmin |
| `.addtag <tag> <master password> <description>` | Reserves a tag for a clan. | superadmin |
| `.droptag <tag>` | Gives a reserved tag free again. | superadmin |

## [Solar Control](../plugins/solar_control.md)

| Command | What it does | Right |
| --- | --- | --- |
| `.solarcreate <count> <solar name>` | Creates solars next to you. Only works in the game. | superadmin |
| `.solarformationcreate <formation name>` | Creates a formation of solars next to you. Only works in the game. | superadmin |
| `.solardestroy` | Destroys all solars that were created. | superadmin |

## [Story Missions](../plugins/story_missions.md)

| Command | What it does | Right |
| --- | --- | --- |
| `.storystart <player> <mission>` | Starts a mission of the story for a player and their group. | superadmin |
| `.storystop` | Ends the mission of the story that is running. | superadmin |
<!-- end -->
