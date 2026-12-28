# Plugins

FLHook itself has only what nearly every server needs. Everything else is in plugins, so that you can choose. Each one is a DLL in the folder `EXE\plugins`.

## Switching Them On and Off

- **In the window:** The tab [Plugins](../window.md#plugins) has a list of all of them.
- **With commands:** `.enableplugin bank` loads `bank.dll` now and at each start, and `.disableplugin bank` does the opposite. `.listplugins` shows what is loaded.

Bounty Hunt and Mark can only be loaded when the server starts.

If you add or replace a DLL while the server is running, type `.loadplugins` to load the new ones. A DLL can only be replaced while its plugin is switched off.

See [Installation](../installation.md#which-plugins-to-start-with) for which ones are a good start.

## Keeping the Server Fair and Stable

<!-- plugins: crash_catcher game_fixes anti_jump_disconnect connection_monitor ip_ban spin_protection -->
| Plugin | What it does |
| --- | --- |
| [Crash Catcher](crash_catcher.md) | Prevents known crashes of FLServer. Every server should have it. |
| [Game Fixes](game_fixes.md) | Fixes small mistakes of the game: how shields and engines of others look, cruise after a jump, missions that go on without the player, and too many nanobots in a new ship. |
| [Anti Jump Disconnect](anti_jump_disconnect.md) | Kills players who disconnect while they are in a jump gate or a jump hole. If bans for some minutes are switched on in FLHook, they are also banned for 5 minutes. |
| [Connection Monitor](connection_monitor.md) | Measures the ping, the lost packets and the lag of all players. Can kick those with a bad connection. |
| [IP Ban](ip_ban.md) | Bans players by their IP address, or by the login ID that Freelancer keeps in the registry of their computer. Can also limit how many can join from the same address. |
| [Spin Protection](spin_protection.md) | Stops large ships from spinning wildly after a much smaller ship has hit them. |
<!-- end -->

## Chat and Small Helpers

<!-- plugins: chat afk autobuy misc_commands mark login_sound server_status -->
| Plugin | What it does |
| --- | --- |
| [Chat](chat.md) | Messages for everyone: a greeting, the news that are shown regularly, and special banners. Also has private messages, texts on number keys, the time, invitations to a group, and a filter for swear words. |
| [AFK](afk.md) | Players can set themselves as away from the keyboard. Who writes to them is told that they are away. |
| [Autobuy](autobuy.md) | Buys ammo, nanobots, shield batteries and repairs when a player docks. Each player chooses what they want to have bought. |
| [Misc Commands](misc_commands.md) | Small commands that need no plugin of their own: ship lights, shields, the position, the value of the ship, coins and dice, and help for ships that are stuck. |
| [Mark](mark.md) | Players can mark objects in space for themselves or for their group, so that they stand out on the screen. |
| [Login Sound](login_sound.md) | Plays a sound when a player logs in. It is a random one from your list. |
| [Server Status](server_status.md) | Writes who is online and how the server is doing into a JSON file, for example for a website. Can also show it in Discord. |
<!-- end -->

## Credits, Goods and Trading

<!-- plugins: bank depot hangar crafting mining_control tax -->
| Plugin | What it does |
| --- | --- |
| [Bank](bank.md) | Gives every account a bank, in which all of its characters can store credits. |
| [Depot](depot.md) | Players can store goods and equipment on bases, and take them out again later. |
| [Hangar](hangar.md) | Players can leave a ship with its equipment and cargo at a base, and come back for it later. |
| [Crafting](crafting.md) | Players can turn cargo into equipment, ammo or other cargo. You write the recipes. |
| [Mining Control](mining_control.md) | Changes how much players get from mining. It can depend on their ship, equipment and reputation, and fields can run out. |
| [Tax](tax.md) | Players can demand credits from others, who can pay or refuse. |
<!-- end -->

## Fighting

<!-- plugins: arena betting bounty_hunt friend_or_foe kill_tracker death_penalty insurance cargo_drop loot_tables -->
| Plugin | What it does |
| --- | --- |
| [Arena](arena.md) | Players on a base can go to an arena system to fight each other, and come back to the base afterwards. |
| [Betting](betting.md) | Players can bet credits on a duel, or on a free-for-all with everyone in the system. The winner gets the pot. |
| [Bounty Hunt](bounty_hunt.md) | Players can offer credits for killing another player. Whoever does it in time gets them. |
| [Friend or Foe](friend_or_foe.md) | Players can make others their friends or enemies, so that the game shows them in green or red. Whoever attacks a player becomes an enemy of the whole group. |
| [Kill Tracker](kill_tracker.md) | Counts how many players each character has killed, gives them titles for it, and tells who did the most damage to a destroyed player. |
| [Death Penalty](death_penalty.md) | Players lose credits when they die, depending on what their ship is worth. Their killer can get a part of it. |
| [Insurance](insurance.md) | Players pay a deposit when they undock. At the next base, their ship is repaired and lost equipment and ammo are replaced for it, also after they have died. They get the rest back. |
| [Cargo Drop](cargo_drop.md) | Decides what happens to the cargo of players who disconnect in space or die. It can stay in space for others to collect. Destroyed ships can also leave parts behind. |
| [Loot Tables](loot_tables.md) | Decides what destroyed ships leave behind, and how likely each item is. |
<!-- end -->

## Characters

<!-- plugins: rename character_restarts wardrobe ship_customization -->
| Plugin | What it does |
| --- | --- |
| [Rename](rename.md) | Players can rename their characters, move them to another account, and protect the tag of their clan with a password. |
| [Character Restarts](character_restarts.md) | Players can start again with another ship, place and reputation. Each restart is a character file that you put into the folder config/restarts. |
| [Wardrobe](wardrobe.md) | Players can change the head and the body of their character. You choose which ones there are. |
| [Ship Customization](ship_customization.md) | Players can change the lights and the engine of their ship at a base. |
<!-- end -->

## Equipment with New Abilities

<!-- plugins: jump_drive cloak carrier repair_guns hull_regeneration system_sensor -->
| Plugin | What it does |
| --- | --- |
| [Jump Drive](jump_drive.md) | Ships with a jump drive can jump to another place in the system, or through a jump gate or a jump hole that is far away. The drive is an item that you choose. It needs time to charge, and fuel. |
| [Cloak](cloak.md) | Players can make their ship invisible, if they have an item that you choose. They become visible near jump gates, when they dock or use a trade lane, and when a cruise disruptor hits them. The cloaking device can need fuel or energy. |
| [Carrier](carrier.md) | Players can dock at the large ships of others. While they are on board, they are on a base that you choose. When they undock, they are where the ship is then, and they come back to it when they die. |
| [Repair Guns](repair_guns.md) | Lets some guns repair the ships and stations that they hit, instead of damaging them. |
| [Hull Regeneration](hull_regeneration.md) | Slowly repairs the hull of ships that have some equipment, and of the NPCs and stations that you choose. |
| [System Sensor](system_sensor.md) | Players with some equipment see who uses the trade lanes and jump gates of the system, and can look up what ship and cargo they had. |
<!-- end -->

## Rules for Factions and Clans

<!-- plugins: docking_rules purchase_restrictions reputation_rules -->
| Plugin | What it does |
| --- | --- |
| [Docking Rules](docking_rules.md) | Decides who can use a base, a jump gate or a jump hole. Players need a tag in their name, or an item, or they have to pay a toll. |
| [Purchase Restrictions](purchase_restrictions.md) | Players need an item in their ship to buy some equipment, goods or ships. Items can also be bound to a player, so that they can not be given away. |
| [Reputation Rules](reputation_rules.md) | Sets or limits what factions think of players who have a tag in their name, or an item mounted. Groups can also share the reputation for the ships that they destroy. |
<!-- end -->

## Tasks and Events

<!-- plugins: missions daily_tasks event_missions wave_defence dynamic_missions npc_control solar_control startup_solars -->
| Plugin | What it does |
| --- | --- |
| [Missions](missions.md) | Players fly missions that you write in text files, similar to the missions of the story: with NPCs, stations, dialogs and rewards. They find them in space or on the mission boards of bases. |
| [Daily Tasks](daily_tasks.md) | Gives every player some random tasks each day, for example to deliver goods or to destroy ships of a faction, and a reward for each. |
| [Event Missions](event_missions.md) | Missions for all players together, for example to sell an amount of goods to a base, or to destroy a number of ships of a faction. |
| [Wave Defence](wave_defence.md) | Players and their group can fight against waves of enemies, and get credits for each wave. Needs NPC Control and Solar Control. |
| [Dynamic Missions](dynamic_missions.md) | Admins can start a mission of the single player story for a player. |
| [NPC Control](npc_control.md) | Admins can create ships of NPCs and tell them what to do, for example for events. |
| [Solar Control](solar_control.md) | Admins can create stations and other objects in space. It also lets players dock at Nomad airlocks, and adds the loadouts that stations from missions lack. |
| [Startup Solars](startup_solars.md) | Creates stations and other objects in space when the server starts. It can choose one of several places at random. Needs Solar Control and NPC Control. |
<!-- end -->

## Plugins by Others

You can also use plugins that are not in this list. They have to be made for the same version of FLHook. Copy the DLL to `EXE\plugins`, and read what comes with it. To write one yourself, see [CONTRIBUTING](../CONTRIBUTING.md#adding-a-plugin).
