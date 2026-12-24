# Admins

## Where Commands Can Be Typed

| Where | How |
| --- | --- |
| In the console of [the window](window.md) | `kick Bob` or `.kick Bob`. Everything is allowed there. |
| In the chat of the game | `.kick Bob`, with the dot. The others don't see it. You need the right for the command. |
| On the [admin socket](admin-socket.md) | `kick Bob`. This is for programs. |

The tab *Commands* of the window has a form for each command, so you don't have to remember them.

`.help` lists the commands that you can use. [This page](reference/admin-commands.md) has all of them.

## Making Someone an Admin

Type this in the console, with the name of one of their characters:

```
.setadmin Bob superadmin
```

The rights belong to the account, so Bob has them with all characters of the same account. They take effect at once.

`.getadmin Bob` shows the rights, and `.deladmin Bob` takes them away. If you change the rights of somebody, type all that they should have, because the old ones are replaced.

## Rights

Someone who should only help with some things doesn't need `superadmin`. You can give several rights with commas:

```
.setadmin Bob kickban,msg,other
```

| Right | What it allows |
| --- | --- |
| `superadmin` | Everything, also making others admins and most commands of plugins |
| `kickban` | Kicking and banning players |
| `msg` | Sending messages to everyone, to a system or to a player |
| `beamkill` | Moving players to a base, and destroying their ships |
| `cash` | Seeing and changing the credits of characters |
| `cargo` | Seeing and changing the cargo of characters |
| `reputation` | Seeing and changing the reputation of characters |
| `characters` | Renaming, deleting, reading and replacing characters |
| `settings` | Reserving a place on the server for a character |
| `plugins` | Loading and unloading plugins |
| `eventmode` | For programs on the [admin socket](admin-socket.md#events): getting the events |
| `other` | Looking things up, such as who is online, where they are, and the load of the server |
| `special1`, `special2`, `special3` | Nothing in FLHook itself. Plugins of your own can use them. |

Give `superadmin` only to people whom you trust with the whole server. A good start for a moderator is `kickban,msg,other`.

What admins do with commands is in the [log](moderation.md#logs) `flhook_admincmds.log`.

## Naming a Player in a Command

You can type the name, or the ID that `/list` shows in the game and the tab *Players* in the window. A part of the name is enough if only one player who is online has it in their name. In the game, `me` and `target` work too. For commands that can't be undone, type the complete name.

Most commands for characters also work if the player is offline, for example `.addcash Bob 5000`. Then you need the complete name.
