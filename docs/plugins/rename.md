# Rename

<!-- description of rename -->
Players can rename their characters, move them to another account, and protect the tag of their clan with a password.
<!-- end -->

## Renaming a Character

Players type `/rename NewName` at a base. They are kicked for a moment while FLHook changes their character. Names can't have spaces. If a player made a mistake, they can rename the character again within five minutes, also if there is a **Rename wait time**.

The **Rename cost** is only taken once the character has the new name. If somebody else gets the name in the meantime, it costs nothing.

## Moving a Character to Another Account

1. With the character that should be moved, type `/movecode secret`.
2. Log in with the other account, dock at a base, and type `/movechar Bob secret`.

The **Move cost** is only taken once the character is on the new account. The code only works once. If the move does not work, for example because the account has five characters by then, it costs nothing and the code stays.

This is also the way to give a character to somebody else. Characters of banned accounts can't be moved. If a player no longer gets into the old account, an admin can [move the characters](../moderation.md#players-who-have-lost-their-account), or set the code for the player with `.setaccmovecode Bob secret`. It is then the code for all characters of that account.

What is in the [bank](bank.md) and in the [depots](depot.md) belongs to the account, so it isn't moved.

## Limiting the Letters of Names

**Ascii names only**, **Allowed signs** and **Refuse unreadable names** keep out names that others can't type or read. They apply to new characters and to `/rename`, and don't change the names of characters that exist. The last two come from [Freelancer: Sirius Revival](https://github.com/Freelancer-Sirius-Revival/FLSR).

## Protecting the Tag of a Clan

1. The leader types `/tag create [LN] master The Liberty Navy`. This costs the **Tag cost**.
2. With `/tag password [LN] master member`, they set the password for the members. The tag is protected from now on.
3. Members type `/rename [LN]-Bob member`.

Nobody can create a new character with a protected tag. Members have to create one without it, and rename that.

`.showtags` shows all tags with their passwords and when they were last used, so you can remove old ones with `.droptag`.

## For Other Plugins

Plugins can rename characters that are offline, for example for a website. The rules and the price are those of `/rename`:

```cpp
#include "../rename/Rename.hpp"

using Plugins::Rename::RenameCommunicator;

if (const auto* rename = static_cast<RenameCommunicator*>(PluginCommunicator::ImportPluginCommunicator(RenameCommunicator::pluginName)))
	const std::wstring problem = rename->Rename(L"Bob", L"[LN]-Bob", L"member");
```

The last text is the password of the tag, or `{}` without one. The function returns why it did not work, or an empty text if it did. `GetProblem` only checks this, and `GetCost` returns the price.

## Commands

<!-- commands of rename -->
### For players

| Command | What it does |
| --- | --- |
| `/tag create <tag> <master password> <description>` | Makes a tag yours, for example [LN], so that others can't start their names with it. You need the master password to change it later. |
| `/tag password <tag> <master password> <new password>` | Sets the password for the members. They type it after the new name in /rename to use the tag. |
| `/tag delete <tag> <master password>` | Gives a tag free again. |
| `/rename <new name> [password]` | Renames your character. A name with a protected tag needs the password of the tag. |
| `/movechar <name> <code>` | Moves a character from another account to this one. |
| `/movecode <code>` | Sets the code that is needed to move this character to another account. The code "none" stops anyone from moving it. |

### For admins

| Command | What it does | Right |
| --- | --- | --- |
| `.setaccmovecode <player> <code>` | Sets the code with which a character can be moved to another account. | superadmin |
| `.showtags` | Lists the tags that are reserved for clans. | superadmin |
| `.addtag <tag> <master password> <description>` | Reserves a tag for a clan. | superadmin |
| `.droptag <tag>` | Gives a reserved tag free again. | superadmin |
<!-- end -->

## Settings

<!-- settings of rename -->
These are in the file `config/rename.json`, and in the window under *Settings* > *Rename*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Rename cost**<br>`renameCost` | What it costs to rename a character, in credits. | `0` |
| **Rename wait time**<br>`renameWaitTime` | How long players have to wait until they can rename a character again, in seconds. 86400 is a day, and 0 switches it off. | `86400` |
| **Move cost**<br>`moveCost` | What it costs to move a character, in credits. | `0` |
| **Tag cost**<br>`tagCost` | What it costs to protect the tag of a clan with /tag create, in credits. Only players who know its password can use it then. | `2500000` |
| **Ascii names only**<br>`asciiNamesOnly` | Only allows letters without accents, digits and the usual signs in names. | `false` |
| **Allowed signs**<br>`allowedSigns` | If this is not empty, names can only have letters without accents, digits and these signs, for example &()[]{}&lt;&gt;-.:='\_ | nothing |
| **Refuse unreadable names**<br>`refuseUnreadableNames` | Refuses names with four or more l and I in a row, such as lIlIlI, because nobody can read or type them. | `false` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "allowedSigns": "",
    "asciiNamesOnly": false,
    "moveCost": 0,
    "refuseUnreadableNames": false,
    "renameCost": 0,
    "renameWaitTime": 86400,
    "tagCost": 2500000
}
```

</details>
<!-- end -->
