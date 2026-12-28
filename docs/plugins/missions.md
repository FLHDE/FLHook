# Missions

<!-- description of missions -->
Players fly missions that you write in text files, similar to the missions of the story: with NPCs, stations, dialogs and rewards. They find them in space or on the mission boards of bases.
<!-- end -->

The format of the files is nearly the one of the story missions in `DATA\MISSIONS`. If you have written a mission for Freelancer before, you know most of it already. The missions for the server plugin of Freelancer: Sirius Revival work as well.

There are no missions at first, so the plugin does nothing until you write one. To start one of the missions of the story instead, use [Story Missions](story_missions.md).

- [A First Mission](#a-first-mission)
- [How a File Is Built](#how-a-file-is-built)
- [The Sections](#the-sections)
- [Conditions](#conditions)
- [Actions](#actions)
- [Orders for NPCs](#orders-for-npcs)
- [What Is Different from the Story](#what-is-different-from-the-story)

## A First Mission

This is the file [rescue.ini](../examples/missions/rescue.ini). Copy it into the folder `EXE\config\missions`, and type `.reloadplugin missions`:

<!-- file examples/missions/rescue.ini -->
```ini
; A trap in New York: two Liberty Rogues attack whoever comes near a wreck. It starts together with the server.

[Mission]
nickname = rescue
initstate = active

[MsnSolar]
nickname = wreck
string_id = 261710 ; "Patrol 27"
system = Li01
position = -30000, 0, 20000
archetype = suprise_li_elite

[MsnNpc]
nickname = rogue_1
npc_ship = fc_lr_pi_fighter_d3
faction = fc_lr_grp
system = Li01
label = rogues

[MsnNpc]
nickname = rogue_2
npc_ship = fc_lr_pi_fighter_d3
faction = fc_lr_grp
system = Li01
label = rogues

[MsnFormation]
nickname = attackers
formation = fighter_basic
position = -30000, 0, 22000
ship = rogue_1
ship = rogue_2

[Trigger]
nickname = start
initstate = active
Act_SpawnSolar = wreck
Act_ActTrig = somebody_comes

; Whoever comes near is in the mission from then on
[Trigger]
nickname = somebody_comes
Cnd_DistObj = stranger, wreck, 2000
Act_AddLabel = activator, helpers
Act_ChatMsg = helpers, It is a trap! Defend yourself.
Act_SpawnFormation = attackers
Act_ActTrig = won
Act_ActTrig = lost

[Trigger]
nickname = won
Cnd_Destroyed = rogues, -1, explode
Act_AdjAcct = helpers, 10000
Act_ChatMsg = helpers, They are gone. Here are 10,000 credits for you.
Act_TerminateMsn

; The player has died, docked, or left the server
[Trigger]
nickname = lost
Cnd_SystemSpaceExit = helpers
Act_TerminateMsn
```
<!-- end -->

There are two more examples. All of them work with the normal game:

- [bounty.ini](../examples/missions/bounty.ini): a job on the mission board for a whole group, with a waypoint, an own kind of NPC and a change of the reputation.
- [escort.ini](../examples/missions/escort.ini): two freighters that fly to a station, with a question at the start, a conversation on the radio, orders for NPCs and an ambush.

If something is wrong in a file, the console says in which line. With the setting **Show triggers**, it also says what the triggers do while the mission is running.

## How a File Is Built

All files with the ending `.ini` in the folder are read. A file can have several missions. Each one begins with `[Mission]`, and everything up to the next `[Mission]` belongs to it. Everything after a `;` is a comment.

**Triggers** are what makes a mission work. Each one waits for one condition, and then does its actions, one after the other. One of these actions is usually to activate the next trigger.

**Names and labels** say who is meant. Solars and NPCs have a name, their `nickname`. Players have none, so you give them a **label** with `Act_AddLabel`. Several players can have the same label, solars and NPCs can have labels too, and everybody can have several of them. Players are in the mission as long as they have at least one label.

These words have a special meaning:

| Word | Who it is |
| --- | --- |
| `activator` | Who has met the condition of this trigger. Only in actions. |
| `stranger` | Any player who is not in the mission. |
| `any` | Any player who is in the mission. |
| `all` | All labels. Only in `Act_ActMsn`. |

A solar of the game also has a name, the `nickname` from the file of its system. So `Li01_01` is Planet Manhattan.

**Texts** are numbers of texts that the players' games have (`ids_name` and similar). A server can't add new ones, so a server without a mod can only use those of the game. `Act_ChatMsg` is the exception: it writes any text into the chat.

In the tables below, values in `[ ]` can be left out. `=` says what they are then. To leave out one in the middle, write nothing between the commas. A **position** and a **rotation** are three numbers: `x, y, z`.

## The Sections

### Mission

| Line | What it does |
| --- | --- |
| `nickname` | The name. There can't be two missions with the same one. |
| `initstate` | `active`: starts together with the server. `inactive`: an admin, another mission or the mission board has to start it. |

Each mission can only run once at the same time, but different ones can. To offer it on mission boards, it needs `offer_type` and `offer_bases`. It starts when a player accepts it then:

| Line | What it does |
| --- | --- |
| `offer_type` | The picture on the board: `DestroyShips`, `DestroyInstallation`, `DestroyContraband`, `Assassinate`, `CapturePrisoner` or `RetrieveContraband`. |
| `offer_bases` | The bases where it is on the board. |
| `offer_target_system` | The system that is on the board. |
| `offer_faction` | The faction that offers it. Players with a reputation of -0.2 or less do not see it. |
| `offer_title_id` | The text for the title. |
| `offer_description_id` | The text for the description. |
| `offer_reward` | The credits that are on the board. To really pay them, use `Act_AdjAcct`. |
| `offer_ship_restriction` | Only players with one of these ships see it. |
| `reoffer` | When it is offered again after it is over: `never`, `always`, `onsuccess` or `onfail`. `Act_SetMsnResult` says which it was. |
| `reoffer_delay` | After how many seconds. |

The player and their whole group get the label `players` when the mission starts, and the one who has accepted it also gets the label `initial_player`. When a player gives up the mission, they lose all labels.

### MsnSolar

A station or something else that does not move. `Act_SpawnSolar` creates it.

| Line | What it does |
| --- | --- |
| `nickname` | The name. |
| `system`, `position`, `rotate` | Where it is. |
| `archetype` | The kind of solar, from `solararch.ini`. |
| `loadout` | Its equipment. |
| `string_id` | The text for its name. |
| `hitpoints` | How many hit points it has at first. With -1 or nothing, all. |
| `faction` | The faction that it belongs to. |
| `pilot` | Who controls its guns, from `pilots_population.ini`. |
| `base` | The base where players get to when they dock. |
| `voice`, `space_costume` | How it sounds and looks on the radio. The costume is a head, a body and up to 8 accessories. |
| `label` | A label. There can be several lines. |

A solar that can't be destroyed according to `solararch.ini` is invulnerable. If a player undocks from a base whose solar is gone, they appear at 0, 20000, 0 in its system.

### NpcShipArch

A kind of NPC. You only need it if none in `DATA\MISSIONS\npcships.ini` is right.

| Line | What it does |
| --- | --- |
| `nickname` | The name. |
| `archetype`, `loadout` | The ship and its equipment. |
| `pilot` | How it flies and fights, from `pilots_population.ini`. |
| `state_graph` | How it behaves, for example `FIGHTER`, `FREIGHTER`, `GUNBOAT` or `CRUISER`. |
| `level` | The level that players see, from 0 to 255. The way of the game, for example `d5`, is fine as well. |

### MsnNpc

An NPC. `Act_SpawnShip` creates it, or `Act_SpawnFormation` together with others.

| Line | What it does |
| --- | --- |
| `nickname` | The name. |
| `npc_ship` | The kind of NPC: an `[NpcShipArch]` of this mission or of `npcships.ini`. |
| `system`, `position`, `rotate` | Where it appears. |
| `arrival_obj` | Lets it launch from this station, jump gate or large ship instead. |
| `faction` | The faction that it belongs to. |
| `string_id` | The text for its name. Without one, it gets a random name of its faction. |
| `use_ship_ids` | `true`: it is called like its ship. |
| `voice`, `space_costume` | Like for `[MsnSolar]`. Without them, it gets random ones of its faction. |
| `hitpoints`, `label` | Like for `[MsnSolar]`. |
| `pilot_job` | Another `[JobBlock]` for the pilot, which says for example whom it attacks first. |

NPCs only move while a player is in space in their system.

### MsnFormation

Several NPCs that fly together.

| Line | What it does |
| --- | --- |
| `nickname` | The name. |
| `formation` | How they fly, from `DATA\MISSIONS\formations.ini`. |
| `ship` | An `[MsnNpc]`. The first one is the leader. There has to be a line for each. |
| `position`, `rotate` | Where the leader appears. Without it, each one appears where its own section says. |

### Trigger

| Line | What it does |
| --- | --- |
| `nickname` | The name. |
| `initstate` | `active`: it waits for its condition from the start. `inactive`: another trigger has to activate it. |
| `repeatable` | `off`: it only happens once. `auto`: it happens again and again, until it is deactivated. `manual`: it can be activated again after it has happened. |
| `Cnd_…` | What it waits for. Only one. Without a condition, it does not wait. |
| `Act_…` | What it does. As many as you want. |

### Dialog

A conversation on the radio. `Act_StartDialog` starts it. Each line comes after the one before.

| Line | What it does |
| --- | --- |
| `nickname` | The name. |
| `line` | Somebody says something. The same values as for `Act_SendComm`. |
| `ethersender` | Somebody who is not in space, but can be the sender of a line: `name, voice, [text for the name], [head, body, accessories…]` |

## Conditions

*Who* is a name or a label. If several have the same label, one of them is enough, and this one is the `activator` then.

| Condition | Values | When it is met |
| --- | --- | --- |
| `Cnd_True` | | At once. |
| `Cnd_Timer` | `seconds, [longest]` | After this time. With a second number, after a random time between the two. |
| `Cnd_Count` | `label, number, [equal, less or greater = equal]` | When this many have the label. |
| `Cnd_DistVec` | `who, position, distance, system, [inside or outside = inside], [hardpoint]` | When a ship is closer to a place than this, or not. With a hardpoint, this part of the ship counts instead of its middle. |
| `Cnd_DistObj` | `who, other, distance, [inside or outside = inside]` | When a ship is closer to something than this, or not. Both have to be in the same system. |
| `Cnd_InZone` | `who, zones…` | When a ship is in one of these zones. |
| `Cnd_InSpace` | `who, [systems…]` | When a player is in space. |
| `Cnd_InSystem` | `who, [systems…]` | When a player is in a system, in space or on a base. |
| `Cnd_OnBase` | `who, [bases…]` | When a player is on a base. |
| `Cnd_BaseEnter`, `Cnd_BaseExit` | `who, [bases…]` | When a player gets to a base, or leaves it. |
| `Cnd_SystemSpaceEnter` | `who, [any, launch, jump or spawn = any], [systems…]` | When a player gets into space. |
| `Cnd_SystemSpaceExit` | `who, [any, dock, jump, explode or vanish = any], [systems…]` | When a player is not in this space any more. |
| `Cnd_LaunchComplete` | `who, [bases…]` | When a player has undocked and can fly. |
| `Cnd_JumpInComplete` | `who, [systems…]` | When a player has come out of a jump gate or a jump hole. |
| `Cnd_JoinGroup`, `Cnd_LeaveGroup` | `[label = any]` | When somebody joins the group of a player with this label, or leaves it. |
| `Cnd_LeaveMsn` | `[label = any]` | When a player with this label is not in the mission any more, for example because they have left the server. |
| `Cnd_Destroyed` | `who, [number = 0], [any, explode or vanish = any], [killer], [killer or destroyed = killer]` | When this many are gone. A negative number means all of them. `explode` means that they were destroyed, and `vanish` that they are gone for another reason, for example because they have docked. The last value says who is the `activator`. |
| `Cnd_HealthDec` | `who, part, [inflictor or damaged = inflictor]` | When a hit has left no more than this part of the hull, from 0 to 1. |
| `Cnd_HealthInc` | `who, part, [inflictor or repaired = inflictor]` | When a repair has brought the hull to at least this part. |
| `Cnd_ProjHitCount` | `who, [number = 1], [any, hull or shield = any], [any, projectile or explosion = any], [attacker], [inflictor or damaged = inflictor]` | When something was hit this often. |
| `Cnd_HasCargo` | `who, good, [number = 1], [good, number…]` | When a player has all of this in the cargo hold. |
| `Cnd_Cloaked` | `who, [true or false = false]` | When a ship is invisible, or not. |
| `Cnd_CommComplete` | `name of the message` | When a message on the radio is over. If nobody hears it, after 10 seconds. |
| `Cnd_PopUpDialog` | `who, name of the dialog, [close, yes, no or later = close]` | When a player has clicked this button. |

## Actions

### Triggers and Missions

| Action | Values | What it does |
| --- | --- | --- |
| `Act_ActTrig`, `Act_DeactTrig` | `trigger, [probability = 1]` or `trigger, weight, trigger, weight…` | Activates or deactivates a trigger. With several, only a random one of them. |
| `Act_ActTrigBranch`, `Act_DeactTrigBranch` | the same | The same, but the trigger only counts for the `activator`. So it can wait for each player on its own. |
| `Act_ActMsnTrig`, `Act_DeactMsnTrig` | `mission, trigger, …` | The same for a trigger of another mission. |
| `Act_ActMsn` | `mission, [labels…]` | Starts another mission. The players with these labels get them there too. With `all`, all players with all their labels. |
| `Act_SetMsnResult` | `[success or failure = failure]` | Says how the mission ends. This matters for `reoffer`. |
| `Act_TerminateMsn` | | Ends the mission. All of its solars and NPCs disappear, except those with a life time. |
| `Act_LeaveMsn` | `label, [silent, success or failure = silent], [text]` | Takes players out of the mission. With the other two, they hear and see how it has ended. |
| `Act_AddLabel`, `Act_RemoveLabel` | `who, label` | Gives somebody a label, or takes it away. |

### Players

| Action | Values | What it does |
| --- | --- | --- |
| `Act_AdjAcct` | `label, credits, [split = false]` | Gives players credits, or takes them away with a negative number. If it is split, they share them. |
| `Act_AdjRep` | `label, faction, number` or `label, faction, [ObjectDestruction, MissionSuccess, MissionFailure or MissionAbortion = ObjectDestruction]` | Changes the reputation. With a word, like `empathy.ini` says. Other factions change their opinion too. It never gets better than 0.9 or worse than -0.9 from this. |
| `Act_AddCargo` | `label, good, number, [mission = false]` | Puts something into the cargo hold, if there is enough room. With `true`, it belongs to the mission: players can't sell it, and lose it when they leave the mission. |
| `Act_RemoveCargo` | `label, good, number` | Takes something out of the cargo hold. |
| `Act_SetShipAndLoadout` | `label, ship, loadout` | Gives players another ship. |
| `Act_LeaveGroup` | `label` | Takes players out of their group. |

### What Players See and Hear

| Action | Values | What it does |
| --- | --- | --- |
| `Act_ChatMsg` | `label, any text` | Writes something into the chat. |
| `Act_DisplayMsg` | `label, text` | Shows a text in the middle of the screen. |
| `Act_PopUpDialog` | `name, label, title, text, [close, yes, no and later = close]` | Shows a window with these buttons. See `Cnd_PopUpDialog`. |
| `Act_SetNNObj` | `label, text, [system, position], [route = false], [target]` | Shows players what they have to do, and the way. Without a system, there is only the text. If it is in another system, the way goes to the next jump gate first. With `route = true`, it goes through trade lanes in the system of the target too, otherwise straight to it. |
| `Act_NNPath` | `label, text, [system, position], [route = false], [target]` | Sets waypoints, like players can do it themselves on the map. With `route = true`, over the best way. Without a system, it removes them. It does nothing for players who have something from `Act_SetNNObj`. |
| `Act_Mark` | `label, target, [true or false = false]` | Marks something for players, or takes the mark away. |
| `Act_PlaySoundEffect` | `label, sound` | Plays a sound. |
| `Act_PlayNN` | `label, sounds…` | Lets the computer of the ship say something. |
| `Act_PlayMusic` | `label, [space], [danger], [battle], [music], [seconds = 0], [once = false]` | Changes the music: the one for each situation, or one for all of them. `default` is the one of the system. The number says how long the change takes. |
| `Act_SendComm` | `name, receiver, sender, lines…, [delay = 0], [global = false]` | Somebody in space says something. The lines come from the voices of the game. A global message is also heard far away. |
| `Act_EtherComm` | `name, receiver, voice, lines…, [delay = 0.5], [global = false], [text for the name], [head, body, accessories…]` | Somebody who is not in space says something. |
| `Act_StartDialog` | `dialog` | Starts a `[Dialog]`. |
| `Act_DebugMsg` | `any text` | Writes something into the console and to all players in the mission, to find mistakes. |

### Things in Space

| Action | Values | What it does |
| --- | --- | --- |
| `Act_SpawnSolar` | `solar, [position], [rotation]` | Creates an `[MsnSolar]`. |
| `Act_SpawnShip` | `NPC, [orders], [position], [rotation]` | Creates an `[MsnNpc]`, and gives it the orders of an `[ObjList]`. |
| `Act_SpawnFormation` | `formation, [orders], [position], [rotation]` | Creates an `[MsnFormation]`. The leader gets the orders. |
| `Act_GiveObjList` | `who, [orders]` | Gives NPCs new orders. Without any, or with `no_ol`, they do what they want. |
| `Act_SetVibe` | `who, other, reputation` | Changes what somebody thinks of somebody else, from -1 to 1. |
| `Act_Destroy` | `who, [explode or silent = silent]` | Destroys something, or lets it disappear. Ships of players always explode. |
| `Act_Invulnerable` | `who, [NPCs = false], [players = false], [part = 0]` | Says who can't damage something. The number says how much of the hull they can damage anyway, for example 0.3. |
| `Act_SetLifeTime` | `who, [seconds = 1]` | Lets something disappear after this time, if no player is closer than 10,000 metres. It also remains when the mission is over. A negative number takes the life time away. |
| `Act_LightFuse` | `who, fuse, [start = 0], [seconds = -1]` | Lights a fuse, for example for fire on a ship. The start is a number from 0 to 1, and skips a part of it. |
| `Act_UnlightFuse` | `who, fuse` | Puts it out again. |
| `Act_Cloak` | `who, [true or false = false]` | Makes an NPC with a cloaking device invisible, or visible again. |
| `Act_Relocate` | `who, system, position, [rotation]` | Moves ships somewhere else. Players can only be moved inside of their system. |
| `Act_LockDock` | `label, station, [lock or unlock = unlock]` | Doesn't let players of the mission dock. |
| `Act_DockInstant` | `label, station, hardpoint` | Docks the ships of players at once, without flying there. |
| `Act_SetDockState` | `who, hardpoint, [opened or closed = closed]` | Opens or closes the doors of a dock. |

## Orders for NPCs

An `[ObjList]` has a `nickname`, and orders that an NPC follows one after the other. `Delay` and the orders that begin with `Goto` take their time. After all others, the next one follows at once, so the last one of the list is what the NPC keeps doing.

| Order | Values | What it does |
| --- | --- | --- |
| `GotoVec` | `goto_cruise or goto_no_cruise, position, …` | Flies to a place. |
| `GotoObj` | `goto_cruise or goto_no_cruise, target, …` | Flies to something. |
| `GotoSpline` | `goto_cruise or goto_no_cruise, 4 positions, …` | Flies along a curve. |
| `Follow` | `target, position, [distance = 100]` | Stays next to a ship. The position is seen from the target. |
| `Dock` | `target` | Docks at a station, a jump gate or a large ship. The others of its formation dock after it. |
| `Delay` | `seconds` | Waits. |
| `Idle` | | Does what it wants. |
| `StayInRange` | `target or position, [distance = 100], [true or false = true]` | Doesn't fly further away than this, or may do it again. |
| `MakeNewFormation` | `formation, NPCs…` | Becomes the leader of a formation of these NPCs. |
| `BreakFormation` | | Leaves the formation. If it was the leader, there is no formation any more. |
| `SetPriority` | `normal or always_execute` | With `always_execute`, it doesn't stop to fight while it follows its orders. |
| `SetLifeTime` | `seconds` | Like `Act_SetLifeTime`. |

After the target, the three orders that begin with `Goto` have these values: `[distance = 100], [speed = -1], [other], [slow down = 200], [stop = 500]`. The first one is how close it has to get. A speed of -1 is as fast as possible. If there is another ship to wait for, it gets slower when this one is further away than the next number, and stops at the last one.

## What Is Different from the Story

- The missions run on the server, for any number of players. That is why players have labels.
- Stations of missions don't talk to players who dock or undock.
- `Cnd_HealthDec` and `Cnd_HealthInc` only know the hull, and no other parts of a ship.
- The random missions of the game with their own rewards are not part of this. They work like always.

This comes from [Freelancer: Sirius Revival](https://github.com/Freelancer-Sirius-Revival/FLSR).

## Commands

<!-- commands of missions -->
### For admins

| Command | What it does | Right |
| --- | --- | --- |
| `.missionlist` | Lists the missions from the mission files, and what the running ones wait for. | eventmode |
| `.missionstart <mission>` | Starts a mission from the mission files. | eventmode |
| `.missionstop <mission>` | Ends a mission. Its ships and stations disappear. | eventmode |
| `.triggerstart <mission> <trigger>` | Switches a trigger of a running mission on. | eventmode |
| `.triggerstop <mission> <trigger>` | Switches a trigger of a running mission off. | eventmode |
<!-- end -->

## Settings

<!-- settings of missions -->
These are in the file `config/missions.json`, and in the window under *Settings* > *Missions*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Folder**<br>`folder` | The folder with the files of the missions. The page about this plugin in the guide tells what is in them. .reloadplugin missions reads them again, and ends all missions. | `config/missions` |
| **Show triggers**<br>`showTriggers` | Writes in the console what triggers do. This helps to write a mission. | `false` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "folder": "config/missions",
    "showTriggers": false
}
```

</details>
<!-- end -->
