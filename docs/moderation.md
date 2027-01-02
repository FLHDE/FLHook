# Moderation

## Kicking Players

`.kick Bob Please stop shooting new players` shows Bob the reason, and disconnects them after some seconds. They can join again right away. The text and the time are in the [settings](reference/settings.md#messages).

## Bans

| Command | What it does |
| --- | --- |
| `.tempban Bob 60` | Bans the account of Bob for 60 minutes. These bans also end when the server restarts. |
| `.ban Bob` | Bans the account of Bob until you lift the ban. |
| `.unban Bob` | Lifts the ban. Type the complete name of one of the characters. |

A ban is for the account, with all of its characters. Players can create a new account, though. To keep them out as well, there are these ways:

- **Banned IPs** in the [settings of FLHook](reference/settings.md#bans) are addresses that can't join. `203.0.113.*` stands for all addresses that start like this. Such a range often has other players too, so use it with care.
- The plugin [IP Ban](plugins/ip_ban.md) has the same, and also knows the login ID that Freelancer keeps on the computer of a player. It can make exceptions for single accounts.

FLHook also bans accounts by itself if they are certain to have cheated, for example if somebody sells more of a good than they have. This is announced to everyone, and written to `flhook_cheaters.log`.

## Players Who Have Lost Their Account

Freelancer keeps the account of a player on their computer, without a name or a password. So with a new computer, their characters are out of reach. To give them back:

1. The player joins and creates a new character, for example Bobby.
2. In the tab [Characters](window.md#characters) of the window, choose one of the old characters, for example Bob. Press **Move to account**, enter Bobby, and choose *all* to move every character of the old account.

The command for this is `.movechar Bob Bobby all`. An account can have up to five characters. If there is not enough room for all of them, none is moved. The player is kicked, and finds the characters when they join again.

Make sure first that the characters really belong to this player. What is in the [bank](plugins/bank.md) and in the [depots](plugins/depot.md) stays with the old account.

## Swear Words

The plugin [Chat](plugins/chat.md#swear-words) has a list of words that can't be written. Players get two warnings, and the third time they are kicked and banned for some minutes.

To hide messages that start with certain words, without a punishment, use **Hidden chat messages** in the [settings of FLHook](reference/settings.md#general).

## Who Reads the Chat

What players type is read by everyone in their system. These commands choose somebody else:

| Command | Who reads it |
| --- | --- |
| `/s` or `/system` | Everyone in the system |
| `/l` or `/local` | Ships nearby |
| `/g` or `/group` | The group |
| `/u` or `/universe` | Everyone on the server |

Everyone on the server reads what players write without one of these, because with few players, they often don't notice otherwise that somebody else is online. In the game itself, only their own system reads it. If you prefer that, set **Normal chat goes to** to *System* in the [settings of FLHook](reference/settings.md#messages). Players who don't want to read everything type `/set universechat off`. They only read and write to their own system then, as if this was not switched on.

`/help` only shows `/universe` to players who need it, because the normal chat of the others goes to everyone anyway.

If you don't want players to write to the whole server, add `/universe` to the **Switched-off commands** in the [settings of FLHook](reference/settings.md#general).

## Following the Chat

The tab [Chat](window.md#chat) of the window shows what players write. Players can use `/ignore` themselves if they don't want to read what somebody writes.

## Logs

They are in `EXE\logs`:

| File | What it has |
| --- | --- |
| `FLHook.log` | Everything that isn't in one of the others, such as the warnings and errors of the console and what plugins have to say. A warning that repeats is only written once an hour |
| `flhook_admincmds.log` | Commands of admins |
| `flhook_usercmds.log` | Commands of players |
| `flhook_socketcmds.log` | Commands of programs on the [admin socket](admin-socket.md) |
| `flhook_connects.log` | Who has joined, and from where |
| `flhook_kicks.log` | Who was kicked, and why |
| `flhook_cheaters.log` | Who has probably cheated, and how |
| `flhook_perftimers.log` | What was slow, if **Log what is slow** is switched on |
| `crashes.log` | Crashes that FLHook has [prevented](game-fixes.md#crashes) |
| `npc.log` | What was created with [NPC Control](plugins/npc_control.md) |
| `FLWatcher.log` | When [FLWatcher](operating.md#flwatcher) has started the server, and why |
| `flhook_hashmap.log` | Numbers that the game uses instead of nicknames, if **Debug mode** is switched on. This file gets large. |
| `debug` | A folder for debug logs and crash dumps |

FLHook adds to these files and never deletes them, so clean up from time to time. They have IP addresses of players, so don't give them to others.
