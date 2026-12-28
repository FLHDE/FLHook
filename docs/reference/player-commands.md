# Commands for Players

Players type these into the chat. `/help` lists them in the game, and `/help <command>` tells more about one of them. What is in `<>` has to be there, and what is in `[]` can be left out.

If you don't want one of them on your server, add it to **Switched-off commands** in the [settings](settings.md#general).

<!-- all player commands -->
## FLHook

| Command | What it does |
| --- | --- |
| `/set diemsg <all/system/self/none>` | Sets whose death messages you see. |
| `/set diemsgsize <small/default>` | Sets the text size of death messages. |
| `/set chatfont <small/default/big> <default/bold/italic/underline>` | Sets the font of chat. |
| `/set universechat <on/off>` | Decides whether you read what players in other systems write to everyone. |
| `/ignore [player] [private]` | Hides what a player writes, or only their private messages. Without a player, it shows whom you ignore. |
| `/ignore tag <tag> [private]` | Hides what everyone writes who has this in their name. |
| `/unignore <number>` | Shows again what a player writes. The number is the one that /ignore shows. |
| `/unignore all` | Shows again what all players write. |
| `/list [name]` | Lists the players who are online, with their ID, faction and ship. With a part of a name, only those with that name. |
| `/id` | Shows your ID. Others can type it instead of your name. |
| `/universe <message>` | Sends a message to everyone on the server. Shortcut: `/u`. |
| `/invite [player]` | Invites a player to your group. Without a name, it is the one that you have targeted. Shortcut: `/i`. |
| `/factioninvite <tag>` | Invites everyone who has this in their name to your group. Shortcut: `/fi`. |
| `/givecash <player> <amount>` | Gives credits to a player who is online. |
| `/mail [page]` | Lists your mail, with the newest first. |
| `/mail unread [page]` | Lists the mail that you have not read yet. |
| `/mail read <number>` | Shows a mail. The number is the one that /mail shows. |
| `/mail delete <number>` | Deletes a mail. |
| `/mail delete read` | Deletes all mail that you have read. |
| `/mail delete all` | Deletes all mail, also what you have not read. |
| `/flhookinfo` | Shows the version of FLHook and the running plugins. |
| `/nextrestart` | Shows how long it is until the server restarts. |
| `/help [page/command]` | Lists the available commands one page at a time, or shows what a command does. Shortcut: `/h`, `/?`. |

## [AFK](../plugins/afk.md)

| Command | What it does |
| --- | --- |
| `/afk` | Sets your status to "Away from Keyboard". Other players will be notified if they try to speak to you. |
| `/back` | Removes the AFK status. |

## [Arena](../plugins/arena.md)

| Command | What it does |
| --- | --- |
| `/arena` | Takes you to the arena when you undock. |
| `/return` | Takes you back to the base you came from when you undock. Only works in the arena. |

## [Autobuy](../plugins/autobuy.md)

| Command | What it does |
| --- | --- |
| `/autobuy [missiles/torps/mines/shells/cd/cm/bb/repairs/all] [on/off]` | Sets what is bought automatically when you dock: missiles, torpedos, mines, shells and other ammo, cruise disruptors (cd), countermeasures (cm), nanobots and shield batteries (bb), repairs, or all of these. /autobuy alone shows what is on. |

## [Bank](../plugins/bank.md)

| Command | What it does |
| --- | --- |
| `/bank balance` | Shows how many credits are in the bank that all characters on your account share. |
| `/bank deposit <amount>` | Moves credits from this character to your bank. |
| `/bank withdraw <amount>` | Moves credits from your bank to this character. |

## [Betting](../plugins/betting.md)

| Command | What it does |
| --- | --- |
| `/duel <amount>` | Challenges the player that you have targeted to a duel. Both of you pay this amount, and the winner gets it all. |
| `/duel accept` | Accepts a duel, and pays the amount. |
| `/duel cancel` | Ends a duel. Once it is accepted, you lose it like this. |
| `/ffa <amount>` | Starts a free-for-all, and invites everyone in the system. Each player pays this amount, and the last one who is alive gets it all. |
| `/ffa accept` | Joins the free-for-all in this system. |
| `/ffa cancel` | Leaves the free-for-all. You don't get your credits back. |

## [Bounty Hunt](../plugins/bounty_hunt.md)

| Command | What it does |
| --- | --- |
| `/bounty` | Lists the bounties that you can earn. |
| `/bounty place <player> <credits> [minutes]` | Places a bounty on a player. Whoever kills them in this time gets the credits. |

## [Carrier](../plugins/carrier.md)

| Command | What it does |
| --- | --- |
| `/dock` | Docks at the ship of another player that is large enough. Select it, and fly close to it first. |

## [Character Restarts](../plugins/character_restarts.md)

| Command | What it does |
| --- | --- |
| `/restart [name]` | Lets this character start over, for example with another ship. You lose everything that it has! Without a name, it lists what you can choose. |

## [Chat](../plugins/chat.md)

| Command | What it does |
| --- | --- |
| `/setmsg [0-9] [message]` | Saves a message under a number. Under 5, /5 sends it, /s5 sends it to the system, /l5 to players nearby, /u5 to everyone, /g5 to your group, /t5 to your target, and /r5 to the last person who sent you a private message. /setmsg alone shows your saved messages. |
| `/<0-9>` | Sends your saved message with this number, e.g. /5. |
| `/s<0-9>` | Sends your saved message with this number to the system, e.g. /s5. |
| `/l<0-9>` | Sends your saved message with this number to players nearby, e.g. /l5. |
| `/u<0-9>` | Sends your saved message with this number to everyone on the server, e.g. /u5. |
| `/r<0-9>` | Sends your saved message with this number to the last person who sent you a private message, e.g. /r5. |
| `/g<0-9>` | Sends your saved message with this number to your group, e.g. /g5. |
| `/t<0-9>` | Sends your saved message with this number to your target, e.g. /t5. |
| `/target <message>` | Sends a private message to the player that you have targeted. Shortcut: `/t`. |
| `/reply [message]` | Sends a message to the last person who sent you a private message. Without a message, it shows who that is. Shortcut: `/r`. |
| `/privatemsg <player> <message>` | Sends a message that only this player can read. If they are offline, they get it as mail. Shortcut: `/pm`. |
| `/factionmsg <tag> <message>` | Sends a message to everyone who has this in their name. Shortcut: `/fm`. |
| `/set chattime <on/off>` | Shows the time above each message. |
| `/me <message>` | Shows a text after your name to everyone in the system. For example, /me waves shows that Bob waves. |
| `/do <message>` | Shows a text in red to everyone in the system. |
| `/time` | Shows the time of the server. |

## [Cloak](../plugins/cloak.md)

| Command | What it does |
| --- | --- |
| `/cloak` | Makes your ship invisible, or visible again. It needs a cloaking device for that. |

## [Community Goals](../plugins/community_goals.md)

| Command | What it does |
| --- | --- |
| `/goals` | Shows how far the goals of the community are. |

## [Connection Monitor](../plugins/connection_monitor.md)

| Command | What it does |
| --- | --- |
| `/ping` | Shows the ping, the loss and the lag of the player that you have targeted, or your own. |

## [Crafting](../plugins/crafting.md)

| Command | What it does |
| --- | --- |
| `/craft [number] [count]` | Makes an item from your cargo. The number is the one in the list that /craft shows. The count is how often you make it, 1 if you leave it out. |

## [Daily Tasks](../plugins/daily_tasks.md)

| Command | What it does |
| --- | --- |
| `/tasks` | Lists your daily tasks. |
| `/tasks reset` | Gives you other tasks. This works once a day, and only if you have not completed one yet. |

## [Death Penalty](../plugins/death_penalty.md)

| Command | What it does |
| --- | --- |
| `/dp [on/off]` | Shows the credits you would be charged if you died, or turns the notices about them on or off. |

## [Depot](../plugins/depot.md)

| Command | What it does |
| --- | --- |
| `/depot [all]` | Lists what you have stored at this base, or all bases where you have something. |
| `/depot store [number] [count]` | Stores cargo or equipment at this base, one if you type no count. Without a number, it lists what you can store. |
| `/depot withdraw <number> [count]` | Moves something from the depot to your ship, one if you type no count. The number is the one that /depot shows. |

## [Friend or Foe](../plugins/friend_or_foe.md)

| Command | What it does |
| --- | --- |
| `/hostile [player]` | You and a player see each other as enemies. Without a name, it is the player you have targeted. |
| `/neutral [player]` | Ends that you are hostile or friendly to a player. |
| `/friend [player]` | Asks a player to be your friend, or accepts it if they have asked you. |
| `/attitude [player]` | Shows whether you and a player are hostile, neutral or friendly to each other. |

## [Hangar](../plugins/hangar.md)

| Command | What it does |
| --- | --- |
| `/hangar [all]` | Lists the ships that you have left at this base, or at all bases. |
| `/hangar store` | Leaves your ship at this base, with its equipment and cargo. You get a simple one until you have another. |
| `/hangar take <number>` | Gets a ship back, and leaves the one that you have here. The number is the one that /hangar shows. |

## [Insurance](../plugins/insurance.md)

| Command | What it does |
| --- | --- |
| `/insurance [none/equipment/consumables/all]` | Chooses what you get back at the next base if you lose it: equipment such as guns, consumables such as ammo and nanobots, or both. The ship is repaired with each of them. /insurance alone shows what is insured. |

## [Jump Drive](../plugins/jump_drive.md)

| Command | What it does |
| --- | --- |
| `/jump [x] [y] [z]` | Jumps to your target, or to a position in this system. If your target is a jump gate or a jump hole, you go through it. |

## [Kill Tracker](../plugins/kill_tracker.md)

| Command | What it does |
| --- | --- |
| `/kills [player]` | Shows how many pvp kills you (or the player you named) have, and the title for them. |

## [Mark](../plugins/mark.md)

| Command | What it does |
| --- | --- |
| `/mark` | Marks your target, so that you see where it is, and find it at the top of the contacts. Shortcut: `/m`. |
| `/mark group` | Marks your target for everyone in your group. Shortcut: `/gm`. |
| `/unmark` | Removes the mark from your target. Shortcut: `/um`. |
| `/unmark group` | Removes the mark from your target for everyone in your group. Shortcut: `/gum`. |
| `/unmark all` | Removes all your marks. Shortcut: `/uma`. |
| `/set groupmarks <on/off>` | Decides whether you get what others in your group mark for everyone. |

## [Misc Commands](../plugins/misc_commands.md)

| Command | What it does |
| --- | --- |
| `/lights toggle` | Switches the lights of your ship on or off, if it has some at its docking point. |
| `/shields` | Switches your shields on or off. |
| `/pos` | Shows the position of your ship. |
| `/stuck` | Moves your ship a few metres, if it is stuck and stands still. |
| `/droprep` | Lowers your reputation with the faction that you belong to, so that you can leave it. |
| `/dice [sides]` | Rolls a dice, and shows the result to everyone nearby. It has 6 sides if you type no number. |
| `/coin` | Tosses a coin, and shows the result to everyone nearby. |
| `/value` | Shows how much your ship is worth, with its equipment and cargo. |

## [Rename](../plugins/rename.md)

| Command | What it does |
| --- | --- |
| `/tag create <tag> <master password> <description>` | Makes a tag yours, for example [LN], so that others can't start their names with it. You need the master password to change it later. |
| `/tag password <tag> <master password> <new password>` | Sets the password for the members. They type it after the new name in /rename to use the tag. |
| `/tag delete <tag> <master password>` | Gives a tag free again. |
| `/rename <new name> [password]` | Renames your character. A name with a protected tag needs the password of the tag. |
| `/movechar <name> <code>` | Moves a character from another account to this one. |
| `/movecode <code>` | Sets the code that is needed to move this character to another account. The code "none" stops anyone from moving it. |

## [Ship Customization](../plugins/ship_customization.md)

| Command | What it does |
| --- | --- |
| `/lights` | Lists the lights of your ship. |
| `/lights options [page]` | Lists the lights that you can change to, and what a change costs. |
| `/lights change <number> <light>` | Changes lights of your ship. Type a number that /lights shows, several like 1-2-3, or all. Log out for this to take effect. |
| `/engine` | Shows the engine of your ship, and those that you can change it to. |
| `/engine change <number>` | Changes the engine. The number is the one that /engine shows. Log out for this to take effect. |

## [System Sensor](../plugins/system_sensor.md)

| Command | What it does |
| --- | --- |
| `/showscan <player>` | Shows the weapons and the cargo that a player had when the sensors saw them. |
| `/net <all/jumponly/off>` | Shows who uses trade lanes and jump gates, or only jump gates. Your ship needs a sensor for the system. |

## [Tax](../plugins/tax.md)

| Command | What it does |
| --- | --- |
| `/tax <amount>` | Demand listed amount from your current target. An amount of 0 declares hostilities. |
| `/pay` | Pays a tax request that has been issued to you. |

## [Wardrobe](../plugins/wardrobe.md)

| Command | What it does |
| --- | --- |
| `/wardrobe <head/body> [name]` | Changes your head or body. Without a name, it lists what you can choose. |

## [Wave Defence](../plugins/wave_defence.md)

| Command | What it does |
| --- | --- |
| `/wave` | Starts a battle against waves of enemies for you and your group, if there is a battlefield in this system. All of you have to be in space. |
<!-- end -->
