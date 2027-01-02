# Troubleshooting

First look at the console in [the window](window.md) for red and yellow lines, or for `[error]` and `[warning]` in `EXE\logs\FLHook.log`, which also has those from before the last start. Most messages say what is wrong and where.

## Starting

### FLHook does not start

If FLServer starts, but there is no window of FLHook:

- Is `FLHook.dll` in the `EXE` folder, and in the section `[Libraries]` of `EXE\dacomsrv.ini`? The entry must not have a `;` in front of it.
- Is the [Visual C++ Redistributable](https://aka.ms/vc14/vc_redist.x86.exe) for **x86** installed? The one for x64 is not enough.
- Is `openWindow` in `EXE\FLHook.json` set to `false`? Then there is only a console.

### The server crashes right at the start

- Does the game have the 1.1 patch? FLHook doesn't work with version 1.0.
- Move all plugins out of `EXE\plugins`, and try again. If the server starts then, put them back a few at a time to find the one that is the problem.

### The settings are not saved

The console says `Unable to open FLHook.json for writing`. The user who starts the server can't write to the folder. Move the game to another folder, for example `C:\Server`, or change the permissions of the folder.

### The settings are back to the defaults

The console says `Unable to load`, and which line of the file is the problem. This is often a comma that is missing or too much. Your settings are not lost: correct the file, and load the plugin again or restart the server.

## Plugins

### A plugin is not loaded

`.loadplugin <file>` tries it again and says why it doesn't work.

| Message | What to do |
| --- | --- |
| `There is no plugin …` | The file isn't in `EXE\plugins`, or the name is wrong. |
| `… was made for another version of FLHook.` | Use the plugin from the same version as `FLHook.dll`. |
| `… can only be loaded when the server starts.` | Switch it on in the tab [Plugins](window.md#plugins), and restart the server. |
| `… is not a plugin.` | This is another DLL, or a plugin for a very old version of FLHook. |

### A plugin does nothing

Many plugins have to be set up first. Read the [page of the plugin](plugins/README.md), and look at its [settings](configuration.md).

### A command does not work

- `/help <command>` in the game and `help` in the console say what to type.
- Is the plugin of the command loaded? `.listplugins` shows this.
- Is it in **Switched-off commands** in the [settings of FLHook](reference/settings.md#general)?
- For commands of admins: do you have the right for it? `.help` only lists those that you can use.

## Players

### A player can't join

- `.unban` lifts a ban of the account. Temporary bans end when the server restarts.
- `flhook_kicks.log` says whether the player was kicked, and why. Also look at **Banned IPs** in the [settings of FLHook](reference/settings.md#bans) and at the plugin [IP Ban](plugins/ip_ban.md).
- The last places may be reserved, see **Reserved slots** in the [settings of FLHook](reference/settings.md#general).

### Nobody from outside can join

The firewall and the router have to let UDP port 2302 through to the server. This belongs to FLServer, and FLHook changes nothing about it.

### A player was kicked or banned for no reason

`flhook_kicks.log` and `flhook_cheaters.log` have the reason. Mods sometimes do what looks like cheating. Most of these checks can be switched off or changed in the [settings of FLHook](reference/settings.md).

## The Admin Socket

### A program can't connect

- The console says at the start whether the ports are open, and if not, why.
- Does the program use the right port? A program that sends normal text doesn't get far on the port for Unicode or on the encrypted ones.
- With the address `127.0.0.1`, which is the default, only programs on the same computer can connect.

## The Server Is Slow or Crashes

- The load is at the top of the window, and in `.serverinfo`. More than 100 ms is too much. Fewer NPCs help the most. With **Maximum load for NPCs** in the [settings of FLHook](reference/settings.md#general), no new ones appear while the load is too high.
- **Log what is slow** in the [settings of FLHook](reference/settings.md#general) writes what takes long to `flhook_perftimers.log`.
- Use [FLWatcher](operating.md#flwatcher), which starts the server again after a crash. The [daily restarts](operating.md#restarts) need it too.

FLHook [prevents known crashes](game-fixes.md#crashes). If the server crashes after all, it writes a file `EXE\logs\debug\flserver_<date>.dmp`. Whoever wants to find the mistake needs this file, `FLHook.log`, and the exact version of FLHook and of the plugins.

### The server restarts again and again

`EXE\logs\FLWatcher.log` says why:

- *was not ready*: FLHook doesn't start, see [above](#flhook-does-not-start), or `FLHook.dll` and `FLWatcher.exe` are not from the same version.
- *has ended with the error*: the server has crashed. Try it without the plugins that you have added last.
- *was closed*: if nobody has done that, the console and `FLHook.log` say which [limit](operating.md#restarts) the server has reached.
