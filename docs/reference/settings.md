# Settings of FLHook

[Configuration](../configuration.md) tells how to change them. The settings of the plugins are on [their own pages](../plugins/README.md).

<!-- settings of FLHook -->
These are in the file `FLHook.json`, and in the window under *Settings* > *FLHook*.

| Setting | What it does | Default |
| --- | --- | --- |
| **General**<br>`general` | Settings of FLHook itself. | see below |
| **Plugins**<br>`plugins` | Which plugins are loaded when the server starts. | see below |
| **Socket**<br>`socket` | For programs that control the server from outside. | see below |
| **Messages**<br>`messages` | Chat and messages. | see below |
| **Bans**<br>`bans` | Who can't join the server. | see below |
| **NPCs**<br>`npcs` | Distances in metres. Larger ones look better, but the server has more to do. 0 leaves a distance as it is in the game. Visibility distance: From how far away NPCs can be seen. Spawn distance: How far away they appear. Persist distance: How far away they disappear. | Visibility distance: `6500`<br>Spawn distance: `6500`<br>Persist distance: `6500` |
| **Game fixes**<br>`fixes` | Mistakes of the game that FLHook corrects. It also prevents known crashes, which can't be switched off. | see below |
| **Callsign**<br>`callsign` | What NPCs call the players on the radio. | see below |
| **Restarts**<br>`restarts` | When the server restarts by itself. | see below |

## General

`general`: Settings of FLHook itself.

| Setting | What it does | Default |
| --- | --- | --- |
| **Use this window**<br>`openWindow` | Opens this window to control the server. Without it, FLHook opens a console, where commands can be typed. | `true` |
| **Protection after undocking**<br>`antiDockKill` | How long players can't be hurt after undocking, in milliseconds. They can't hurt others during this time either. | `4000` |
| **Delay after F1**<br>`antiF1` | How long ships stay in space when players press F1 to leave, in milliseconds. | `0` |
| **Cruise disruptors only stop cruise**<br>`changeCruiseDisruptorBehaviour` | Cruise disruptors only have an effect on ships that are in cruise. | `false` |
| **Debug mode**<br>`debugMode` | Writes more to the console and to the log, to find mistakes. | `false` |
| **Don't encrypt characters**<br>`disableCharfileEncryption` | Saves characters so that they can be read with a text editor. | `true` |
| **Delay after disconnecting**<br>`disconnectDelay` | How long ships stay in space when players disconnect, in milliseconds. | `0` |
| **Maximum load for NPCs**<br>`disableNPCSpawns` | No new NPCs appear while the load of the server is higher than this, in milliseconds. 0 switches it off. | `0` |
| **Local time**<br>`localTime` | Shows players the time of the server's clock instead of UTC. | `false` |
| **Maximum group size**<br>`maxGroupSize` | The most players in a group. | `8` |
| **Keep groups**<br>`persistGroup` | Players stay in their group when they switch to another character. | `true` |
| **Reserved slots**<br>`reservedSlots` | How many places on the server are only for players with a reserved slot. | `0` |
| **More server lists**<br>`moreListServers` | If players may join over the internet, the server also appears in the lists of these servers. FLServer itself only knows the one in freelancer.ini. Used when the server starts. | `gun.freeport7.org` |
| **Damage of missiles to bases**<br>`torpMissileBaseDamageMultiplier` | The damage that missiles and torpedoes do to bases is multiplied by this. | `1` |
| **Log what is slow**<br>`logPerformanceTimers` | Writes to the log if something in FLHook takes too long. | `false` |
| **Switched-off commands**<br>`disabledCommands` | Players can't use these commands, and /help doesn't show them. For example, /bank stands for all commands that start with it. | nothing |
| **Allow temporary bans**<br>`tempBansEnabled` | Allows bans that end after some time. | `true` |
| **Hidden chat messages**<br>`chatSuppressList` | Messages that start with one of these are not sent to the other players. | nothing |
| **Peaceful systems**<br>`noPVPSystems` | Players can't hurt each other in these systems. | nothing |
| **Maximum idle time on bases**<br>`antiBaseIdle` | Players who do nothing on a base for this long are kicked, in seconds, for example 600. 0 switches it off. | `0` |
| **Maximum time in character selection**<br>`antiCharMenuIdle` | Players who stay in the character selection for this long are kicked, in seconds. 0 switches it off. | `600` |
| **No beaming to bases**<br>`noBeamBases` | Players can't be beamed to these bases. | `br_m_beryllium_miner`, `br_m_hydrocarbon_miner`, `br_m_niobium_miner`, `co_khc_copper_miner`, `co_khc_cobalt_miner`, `co_kt_hydrocarbon_miner` and 20 more |

## Plugins

`plugins`: Which plugins are loaded when the server starts.

| Setting | What it does | Default |
| --- | --- | --- |
| **Load all plugins**<br>`loadAllPlugins` | Loads all plugins when the server starts, except those in the list. Without this, only those in the list are loaded. | `false` |
| **Plugins**<br>`plugins` | The files of the plugins, without .dll. The Plugins tab changes this list for you. | `afk`, `anti_jump_disconnect`, `autobuy`, `bank`, `betting`, `bounty_hunt` and 18 more |

## Socket

`socket`: For programs that control the server from outside.

| Setting | What it does | Default |
| --- | --- | --- |
| **Activated**<br>`activated` | Lets other programs control the server through the ports below. | `false` |
| **Address**<br>`bindAddress` | With 0.0.0.0, programs on other computers can connect too. With 127.0.0.1, only those on this computer can. The address of one of the networks of this computer allows only that network. | `127.0.0.1` |
| **Port for text**<br>`port` | The port for programs that send text in ASCII. 0 switches a port off. | `1919` |
| **Port for Unicode text**<br>`wPort` | The port for programs that send text in Unicode. | `1920` |
| **Port for encrypted text**<br>`ePort` | The port for programs that send encrypted text in ASCII. | `1921` |
| **Port for encrypted Unicode text**<br>`eWPort` | The port for programs that send encrypted text in Unicode. | `1922` |
| **Encryption key**<br>`encryptionKey` | The key for the encrypted ports. Change it if you use them, because everybody knows this one. | `SomeRandomKey000` |
| **Passwords**<br>`passRightsMap` | The passwords for this, and what each allows. These are the same rights as with .setadmin, for example superadmin. The ports stay closed until you have replaced the password SuperSecret. It has a list with these two columns: Password, Rights. | `SuperSecret`: `superadmin` |

## Messages

`messages`: Chat and messages.

| Setting | What it does | Default |
| --- | --- | --- |
| **Normal chat goes to**<br>`defaultChat` | Who reads what players write: everyone in their system, only ships nearby (Local), or everyone on the server (Universe). Universe is good for a server with few players, who otherwise don't notice each other. /s, /l and /u always choose one of them. It can be System, Local, Universe. | `Universe` |
| **Echo commands**<br>`echoCommands` | Players see the commands that they have typed. | `true` |
| **Hide unknown commands**<br>`suppressInvalidCommands` | Commands that don't exist are not shown to the other players. | `true` |
| **Message about /help**<br>`helpMessage` | Tells players who log in that /help lists the commands. You don't need this if your greeting already says it. | `true` |
| **Death messages**<br>`dieMsg` | Shows a message when a player dies. | `true` |
| **Docking messages**<br>`dockingMessages` | Tells players within 15K that someone is docking. | `true` |
| **Kick message**<br>`kickMessage` | What players see before they are kicked. %reason is replaced. | `You will be kicked. Reason: %reason` |
| **Kick delay**<br>`kickDelay` | How long they see it, in milliseconds. | `5000` |
| **Styles**<br>`styles` | What messages look like. | see below |
| **Death message texts**<br>`deaths` | What messages about deaths say. An empty text switches the message off. | see below |

## Messages > Styles

`styles`: What messages look like.

| Setting | What it does | Default |
| --- | --- | --- |
| **Echo**<br>`echo` | The commands that players have typed. | Color: `#00AA00`<br>Format: `Small` |
| **User commands**<br>`userCommands` | The answers to commands of players. | Color: `#00FF00`<br>Format: `Small` |
| **Admin commands**<br>`adminCommands` | The answers to commands of admins in the game. | Color: `#00FF00`<br>Format: `Small` |
| **Deaths**<br>`deaths` | Messages about deaths. | Color: `#8C1919`<br>Format: `Bold` |
| **Deaths in system**<br>`deathsInSystem` | Messages about deaths for the players in the same system. | Color: `#FF8000`<br>Format: `Bold` |
| **Kick**<br>`kick` | What players see before they are kicked. | Color: `#FF0000`<br>Format: `Bold` |

## Messages > Death message texts

`deaths`: What messages about deaths say. An empty text switches the message off.

| Setting | What it does | Default |
| --- | --- | --- |
| **Killed by admin**<br>`killedByAdmin` | %victim is replaced with the name of the player. | `Death: %victim was killed by an admin` |
| **Killed by player**<br>`killedByPlayer` | %victim, %killer and %type, which is for example Gun or Mine, are replaced. | `Death: %victim was killed by %killer (%type)` |
| **Killed by NPC**<br>`killedByNpc` | %victim and %type are replaced. | `Death: %victim was killed by an NPC` |
| **Killed by own weapon**<br>`killedByOwnWeapon` | %victim and %type are replaced. | `Death: %victim killed himself (%type)` |
| **Suicide**<br>`suicide` | For players who destroy their own ship on purpose. %victim is replaced. | `Death: %victim committed suicide` |
| **Other**<br>`other` | For everything else, such as flying into a sun. %victim is replaced. | `Death: %victim has died` |

## Bans

`bans`: Who can't join the server.

| Setting | What it does | Default |
| --- | --- | --- |
| **Also ban the account**<br>`banAccountOnMatch` | Bans the account too if the IP address is in the list below, and doesn't only kick the player. | `false` |
| **Banned IPs**<br>`banWildcardsAndIPs` | Players with one of these IP addresses are kicked. \* stands for anything, for example 10.0.\*. | nothing |

## Game fixes

`fixes`: Mistakes of the game that FLHook corrects. It also prevents known crashes, which can't be switched off.

| Setting | What it does | Default |
| --- | --- | --- |
| **Sync shields**<br>`syncShields` | Players see at once if the shield of a ship or station that comes into view is down or damaged. Otherwise it looks full. | `true` |
| **Sync engines**<br>`syncEngines` | The server knows how fast the engine of each player runs and whether it is off, which it needs for the power of the ship. Players also see that a ship which comes into view is in cruise. | `true` |
| **End cruise at gates**<br>`endCruiseAtGates` | Ships leave cruise when they fly into a jump gate or jump hole, and stand still when they arrive. | `true` |
| **Abort missions**<br>`abortMissions` | The mission of a player ends when they select another character or leave the server. | `true` |
| **Limit nanobots**<br>`limitNanobots` | If a new ship has room for fewer nanobots or shield batteries, the player gets back the price of those that are too many. Otherwise a ship that can't have any keeps all of them. | `true` |

## Callsign

`callsign`: What NPCs call the players on the radio.

| Setting | What it does | Default |
| --- | --- | --- |
| **Allowed formations**<br>`allowedFormations` | The names of formations that players can get. | `1`, `2`, `3`, `4`, `5`, `6` and 23 more |
| **Always Alpha 1-1**<br>`disableRandomisedFormations` | NPCs call every player Alpha 1-1. | `false` |
| **Always Freelancer**<br>`disableUsingAffiliationForCallsign` | NPCs call all players Freelancer instead of using the name of their faction. | `false` |

## Restarts

`restarts`: When the server restarts by itself.

| Setting | What it does | Default |
| --- | --- | --- |
| **Daily restarts**<br>`times` | When the server restarts each day, by the clock of the computer. FLHook only closes the server, and FLWatcher starts it again. Without FLWatcher, there are no daily restarts. | see below |
| **Warnings**<br>`warnings` | What players are told before a restart, and when. Add as many warnings as you like. | see below |
| **Maximum memory**<br>`maximumMemory` | The server restarts if it uses more memory than this for a minute, in MB. 0 means no limit. Players are warned a minute before. FLServer crashes at about 2000 MB. | `1200` |
| **Maximum load**<br>`maximumLoad` | The server restarts if its load is higher than this for a minute, in milliseconds. 0 means no limit. | `3000` |

## Restarts > Daily restarts

`times`: When the server restarts each day, by the clock of the computer. FLHook only closes the server, and FLWatcher starts it again. Without FLWatcher, there are no daily restarts. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Hour**<br>`hour` | From 0 to 23. | `3` |
| **Minute**<br>`minute` | From 0 to 59. | `0` |

## Restarts > Warnings

`warnings`: What players are told before a restart, and when. Add as many warnings as you like. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Minutes before**<br>`minutes` | How long before the restart. For example, 0.5 is half a minute. | `10` |
| **Message**<br>`message` | What the players read. %time is replaced with the time that is left, for example 5 minutes. | `The server restarts in %time.` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "bans": {
        "banAccountOnMatch": false,
        "banWildcardsAndIPs": []
    },
    "callsign": {
        "allowedFormations": [
            1,
            2,
            3,
            4,
            5,
            6,
            7,
            8,
            9,
            10,
            11,
            12,
            13,
            14,
            15,
            16,
            17,
            18,
            19,
            20,
            21,
            22,
            23,
            24,
            25,
            26,
            27,
            28,
            29
        ],
        "disableRandomisedFormations": false,
        "disableUsingAffiliationForCallsign": false
    },
    "fixes": {
        "abortMissions": true,
        "endCruiseAtGates": true,
        "limitNanobots": true,
        "syncEngines": true,
        "syncShields": true
    },
    "general": {
        "antiBaseIdle": 0,
        "antiCharMenuIdle": 600,
        "antiDockKill": 4000,
        "antiF1": 0,
        "changeCruiseDisruptorBehaviour": false,
        "chatSuppressList": [],
        "debugMode": false,
        "disableCharfileEncryption": true,
        "disableNPCSpawns": 0,
        "disabledCommands": [],
        "disconnectDelay": 0,
        "localTime": false,
        "logPerformanceTimers": false,
        "maxGroupSize": 8,
        "moreListServers": [
            "gun.freeport7.org"
        ],
        "noBeamBases": [
            "br_m_beryllium_miner",
            "br_m_hydrocarbon_miner",
            "br_m_niobium_miner",
            "co_khc_copper_miner",
            "co_khc_cobalt_miner",
            "co_kt_hydrocarbon_miner",
            "co_shi_h-fuel_miner",
            "co_shi_water_miner",
            "co_ti_water_miner",
            "gd_gm_h-fuel_miner",
            "gd_im_oxygen_miner",
            "gd_im_copper_miner",
            "gd_im_silver_miner",
            "gd_im_water_miner",
            "rh_m_diamond_miner",
            "intro4_base",
            "intro3_base",
            "intro2_base",
            "intro1_base",
            "st03b_01_base",
            "st02_01_base",
            "st01_02_base",
            "iw02_03_base",
            "rh02_07_base",
            "li04_06_base",
            "li01_15_base"
        ],
        "noPVPSystems": [],
        "openWindow": true,
        "persistGroup": true,
        "reservedSlots": 0,
        "tempBansEnabled": true,
        "torpMissileBaseDamageMultiplier": 1.0
    },
    "messages": {
        "deaths": {
            "killedByAdmin": "Death: %victim was killed by an admin",
            "killedByNpc": "Death: %victim was killed by an NPC",
            "killedByOwnWeapon": "Death: %victim killed himself (%type)",
            "killedByPlayer": "Death: %victim was killed by %killer (%type)",
            "other": "Death: %victim has died",
            "suicide": "Death: %victim committed suicide"
        },
        "defaultChat": "Universe",
        "dieMsg": true,
        "dockingMessages": true,
        "echoCommands": true,
        "helpMessage": true,
        "kickDelay": 5000,
        "kickMessage": "You will be kicked. Reason: %reason",
        "styles": {
            "adminCommands": {
                "color": "#00FF00",
                "format": "Small"
            },
            "deaths": {
                "color": "#8C1919",
                "format": "Bold"
            },
            "deathsInSystem": {
                "color": "#FF8000",
                "format": "Bold"
            },
            "echo": {
                "color": "#00AA00",
                "format": "Small"
            },
            "kick": {
                "color": "#FF0000",
                "format": "Bold"
            },
            "userCommands": {
                "color": "#00FF00",
                "format": "Small"
            }
        },
        "suppressInvalidCommands": true
    },
    "npcs": {
        "persistDistance": 6500.0,
        "spawnDistance": 6500.0,
        "visibilityDistance": 6500.0
    },
    "plugins": {
        "loadAllPlugins": false,
        "plugins": [
            "afk",
            "anti_jump_disconnect",
            "autobuy",
            "bank",
            "betting",
            "bounty_hunt",
            "character_restarts",
            "chat",
            "connection_monitor",
            "daily_tasks",
            "depot",
            "friend_or_foe",
            "hangar",
            "kill_tracker",
            "login_sound",
            "mark",
            "misc_commands",
            "npc_control",
            "rename",
            "ship_customization",
            "solar_control",
            "tax",
            "wardrobe",
            "wave_defence"
        ]
    },
    "restarts": {
        "maximumLoad": 3000,
        "maximumMemory": 1200,
        "times": [
            {
                "hour": 3,
                "minute": 0
            }
        ],
        "warnings": [
            {
                "message": "The server restarts in %time.",
                "minutes": 10.0
            },
            {
                "message": "The server restarts in %time.",
                "minutes": 5.0
            },
            {
                "message": "The server restarts in %time. Please log off NOW!",
                "minutes": 1.0
            }
        ]
    },
    "socket": {
        "activated": false,
        "bindAddress": "127.0.0.1",
        "ePort": 1921,
        "eWPort": 1922,
        "encryptionKey": "SomeRandomKey000",
        "passRightsMap": {
            "SuperSecret": "superadmin"
        },
        "port": 1919,
        "wPort": 1920
    }
}
```

</details>
<!-- end -->
