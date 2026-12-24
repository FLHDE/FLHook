# Configuration

## Where the Settings Are

- The settings of FLHook are in `EXE\FLHook.json`. They are all [explained here](reference/settings.md).
- Each plugin has its own file in `EXE\config`. The [page of the plugin](plugins/README.md) explains them.

If a file is missing, it is created with the default settings when the server starts. So if you want to start over with a plugin, delete its file and load the plugin again.

## Changing Them in the Window

The easiest way is the tab *Settings* of [the window](window.md#settings). It explains each setting, checks what you type, and saves the file.

- The settings of a plugin are used as soon as you save them, because the plugin is loaded again. It forgets what it hasn't saved, such as bets that are still open.
- Most settings of FLHook are used at once too. Some, such as the ports of the [admin socket](admin-socket.md), are only used when the server starts again.

## Changing Them with a Text Editor

You can also change the files yourself, for example if you prepare them on another computer. Then type this command, so that the plugin reads its file again:

```
.reloadplugin bank
```

`.listplugins` shows the names to use for this. The settings of FLHook itself are only read when the server starts.

If there is a mistake in a file, the console says what is wrong:

- If the file can't be read at all, for example because a comma is missing, all settings are at their defaults until you have corrected it. FLHook leaves the file as it is, and makes a copy with `.invalid` at the end of the name.
- If a value isn't allowed, such as a chance of 200 percent, this setting goes back to its default.
- Settings that don't exist are removed from the file, for example if you have misspelled the name.

In the files, some settings look different from how the window shows them:

| Setting | In the file |
| --- | --- |
| A color | A number. The easiest way to find it is to choose the color in the window. To work it out yourself, change the hexadecimal number to a decimal one: `#FFA500` is `16753920`. |
| A choice | The number of its place in the list, starting with 0. For example, *Account* is `0` and *Character* is `1` for the owner in the [Hangar](plugins/hangar.md). |
| A format | See [below](#colors-and-formats). |

## Nicknames

The files of Freelancer have a nickname for everything, for example `li01_01_base` for Planet Manhattan and `ge_fighter` for the Starflier. The settings use these too. In the window you can search for the name that players see.

Lists that belong to the game, such as those of bases and ships, are read from the files of the server. If you add a base with a mod, it is in the list after the next start.

## Texts for Players

In some texts, words that start with `%` are replaced. For example, `%player rolled %number of %max` becomes `Trent rolled 4 of 6`. The explanation of each text says which words there are. You can leave them out or use them several times.

## Colors and Formats

Some messages have a color and one of these formats. The number is the one for the file.

| Format | Number | Format | Number |
| --- | --- | --- | --- |
| Normal | `0` | Big | `8` |
| Bold | `1` | Big and bold | `9` |
| Italic | `2` | Big and wide | `16` |
| Bold and italic | `3` | Very big | `32` |
| Underline | `4` | Smoothest | `64` |
| Bold and underline | `5` | Smoother | `128` |
| Italic and underline | `6` | Small | `144` |
| Bold and italic and underline | `7` | | |

Very bright colors are hard to read in front of a bright nebula, and dark ones in front of space, so try them in the game.
