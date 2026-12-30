# The Window

FLHook opens its own window next to the one of FLServer. Its title tells which version of FLHook the server has. At the top it shows how many players are online, the load of the server, whether NPCs appear, and how long the server has been running. A load of more than 100 ms is too much, because players notice that.

The console is always at the bottom. It shows what happens, and you can type all [commands for admins](reference/admin-commands.md) there, with or without the dot at the start. `help` lists them.

The window can only be minimised, so that nobody stops the server by accident. To stop it, use the tab *Server*.

## Players

![The tab Players](images/window.png)

This lists who is online. Choose a player, and then what you want to do with them. Some things need more, such as the base to beam them to or the reason for a kick.

## Chat

![The tab Chat](images/window-chat.png)

This shows what players write. You can write back to everyone or to a single system or player.

What players write in groups and to each other is only shown if you ask for it.

## Plugins

![The tab Plugins](images/window-plugins.png)

This lists all plugins in the folder `plugins`. Choose one that is switched on to see what it does. The [overview of the plugins](plugins/README.md) describes all of them.

- **Switch on** and **Switch off** take effect at once, and also decide whether the plugin is loaded when the server starts again.
- **Reload** makes a plugin read its settings again, for example after you have changed them with a text editor.

Some plugins can only be loaded when the server starts. The window says so if this is the case.

## Settings

![The tab Settings](images/window-settings.png)

On the left are FLHook and all plugins that are switched on. On the right are the settings of what you have chosen there, with an explanation for each. Nothing changes until you press **Save**.

Lists are shown as a table, with a form below it for the chosen row:

![A list in the settings](images/window-settings-list.png)

Things of the game, such as bases, ships and factions, can be chosen from a list. The button `...` next to it opens a window in which you can search for the name or the nickname:

![The search for a base](images/window-search.png)

If a setting is a file, `...` opens the window of Windows to choose one. A file in the folder `EXE` is saved with a short path, so it is still found if you move the server.

See [Configuration](configuration.md) for more about the settings.

## Commands

![The tab Commands](images/window-commands.png)

This has a form for each command for admins, so you don't have to know what to type. Commands that only work in the game are not in the list.

## Server

![The tab Server](images/window-server.png)

- **Shut down** saves all characters, disconnects the players and stops the server. With a number of minutes, players are warned first.
- Below that is how long it is until the next [daily restart](operating.md#restarts).
- **Accounts** and **Server news** open the windows that FLServer has for this. **Show main window** brings the window of FLServer to the front.

## Without the Window

If you prefer a plain console, set `openWindow` in `EXE\FLHook.json` to `false`. It shows the same as the console in the window, and takes the same commands.
