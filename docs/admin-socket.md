# Admin Socket

With the admin socket, other programs can control the server. For example, [DS Process Manager](operating.md#ds-process-manager) uses it to find out whether the server is still running, and a website could use it to show who is online.

If you only want to control the server yourself, you don't need this. Use [the window](window.md) or [the chat of the game](admins.md#where-commands-can-be-typed).

## Switching It On

It is off by default. The settings are under *Settings* > *FLHook* > *Socket*, and [explained here](reference/settings.md#socket).

1. Replace the password `SuperSecret` under **Passwords** with one of your own. No port opens until you have done that, because everybody can read the old one here.
2. Choose the [rights](admins.md#rights) for the password. You can have several passwords with different rights, so that each program can only do what it needs.
3. If all programs run on the same computer as the server, set the **Address** to `127.0.0.1`. Then nobody else can connect.
4. Switch on **Activated**, and restart the server.

The console then says which ports are open:

```
socket(ascii): listening on 127.0.0.1:1919
```

> [!WARNING]
> Anyone who has a password with `superadmin` controls the whole server. The normal ports send everything as readable text, also the password. If a program has to connect from another computer, let only its address through the firewall, or use a VPN or an SSH tunnel.

## Ports

| Port | Setting | Text |
| --- | --- | --- |
| 1919 | **Port for text** | The code page of Windows, with one byte for each letter |
| 1920 | **Port for Unicode text** | UTF-16 (little endian) |
| 1921 | **Port for encrypted text** | Like 1919, encrypted with Blowfish |
| 1922 | **Port for encrypted Unicode text** | Like 1920, encrypted with Blowfish |

Set the ports that you don't use to 0, which switches them off. If you use one of the encrypted ones, change the **Encryption key** first.

Names can have letters that are only in Unicode, so use port 1920 if your program supports it.

## For Programmers

The connection is plain TCP. Each command is a line that ends with `\n` or `\r\n`. All lines of an answer end with `\r\n`.

```
< Welcome to FLHack, please authenticate
> pass MyPassword
< OK
> getcash Bob
< cash=50000
< OK
> getcash Nobody
< ERR: There is no character with this name.
> quit
< Goodbye.
```

- After a wrong password, the server answers `ERR Wrong password` and closes the connection.
- Most answers end with `OK`. If something goes wrong, there is a line that starts with `ERR`.
- [All commands for admins](reference/admin-commands.md) work here, except those that only work in the game. They don't need the dot at the start.
- The answers are different from those in the window and in the game, so that programs can read them more easily. Try the commands with a program such as PuTTY (connection type *Raw*) to see them.

### Naming a Player

Programs have to give the complete name of the character, so that they never get the wrong player by mistake. A `$` or `&` at the end of the command changes this:

| Command | What it means |
| --- | --- |
| `kick Bob` | The character with exactly this name |
| `kick$ 5` | The player with the ID 5 |
| `kick& Bo` | The player with `Bo` in the name, if there is only one |

### Events

After the command `eventmode`, the server also sends what happens. The password needs the right `eventmode` or `superadmin`. Use a connection of its own for this, so that events and answers don't get mixed.

| Event | When |
| --- | --- |
| `connect id=… ip=…` | Somebody connects. |
| `login char=… accountdirname=… id=… ip=…` | A player has chosen a character. |
| `disconnect char=… id=…` | A player has left. |
| `baseenter char=… id=… base=… system=…` | A player has docked. |
| `baseexit char=… id=… base=… system=…` | A player leaves a base. |
| `launch char=… id=… base=… system=…` | A player is in space after leaving a base. |
| `spawn char=… id=… system=…` | A player starts in space after logging in. |
| `switchout char=… id=… system=…` | A player leaves a system. |
| `jumpin char=… id=… system=…` | A player arrives in a system. |
| `chat from=… id=… type=… text=…` | Somebody writes in the chat. |
| `kill victim=… type=…` | A player has died. With `type=player`, `by=…` is the killer. The other types are `npc`, `admin`, `suicide`, `selfkill` for damage by the player's own ship, and `unknown` if nobody did it. |
| `basedestroy basename=… basehash=… solarhash=… by=…` | A base was destroyed. `by=…` is empty if no player did it. |

Plugins can send more events.
