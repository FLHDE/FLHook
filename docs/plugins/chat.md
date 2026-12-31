# Chat

<!-- description of chat -->
Messages for everyone: a greeting, the news that are shown regularly, and special banners. Also has private messages, texts on number keys, the time, invitations to a group, and a filter for swear words.
<!-- end -->

This plugin has everything for messages that FLHook doesn't have itself.

## Greeting, Tips and Announcement

- The **Greeting** is what players see each time they log in with a character, but not when they come back after a death. If it tells them about `/help`, you can switch off **Message about /help** in the [settings of FLHook](../reference/settings.md#messages), which says the same.
- **Tips** are shown one at a time, by default every 30 minutes.
- The **Announcement** is shown as a whole, by default every hour. There is none at first. Use it for an event or for the rules.

Each line has its own color and format. See [Colors and Formats](../configuration.md#colors-and-formats).

## Swear Words

A message with one of the **Words** is not sent, and the player gets a warning. The third time, they are kicked and can't come back for the **Ban duration**. This needs **Allow temporary bans** in the [settings of FLHook](../reference/settings.md#general). Group chat is not checked.

The words are also found inside of other words, so be careful with short ones. The list is empty at first.

## Saved Messages

Players can save ten messages for each character, for example with `/setmsg 1 I need help in #c!`, and send them with `/1`. `#c` is replaced with the place of the ship, and `#t` with the name of the target.

## Commands

<!-- commands of chat -->
### For players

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
<!-- end -->

## Settings

<!-- settings of chat -->
These are in the file `config/chat.json`, and in the window under *Settings* > *Chat*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Greeting**<br>`greeting` | What players see when they log in. | see below |
| **Tips**<br>`tips` | One of these is shown to everyone from time to time, one after the other. | see below |
| **Tip interval**<br>`tipInterval` | After how many seconds the next tip is shown. 0 switches it off. | `1800` |
| **Announcement**<br>`announcement` | All of these lines are shown to everyone from time to time, for example for an event or for the rules. | see below |
| **Announcement interval**<br>`announcementInterval` | After how many seconds the announcement is shown again. 0 switches it off. | `3600` |
| **Swearing**<br>`swearing` | What happens to players who swear. | see below |

### Greeting

`greeting`: What players see when they log in. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Text**<br>`text` |  | `Welcome to the server!` |
| **Color**<br>`color` |  | `#DA70D6` |
| **Format**<br>`format` | It can be Normal, Bold, Italic, Bold and italic, Underline, Bold and underline, Italic and underline, Bold and italic and underline, Big, Big and bold, Big and wide, Very big, Smoothest, Smoother, Small. | `Big` |

### Tips

`tips`: One of these is shown to everyone from time to time, one after the other. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Text**<br>`text` |  | `Tip: type /pm and a name to write to someone, even if they are offline.` |
| **Color**<br>`color` |  | `#32CD32` |
| **Format**<br>`format` | It can be Normal, Bold, Italic, Bold and italic, Underline, Bold and underline, Italic and underline, Bold and italic and underline, Big, Big and bold, Big and wide, Very big, Smoothest, Smoother, Small. | `Normal` |

### Announcement

`announcement`: All of these lines are shown to everyone from time to time, for example for an event or for the rules. Each entry has these settings:

| Setting | What it does | Default |
| --- | --- | --- |
| **Text**<br>`text` |  | nothing |
| **Color**<br>`color` |  | `#FFFFFF` |
| **Format**<br>`format` | It can be Normal, Bold, Italic, Bold and italic, Underline, Bold and underline, Italic and underline, Bold and italic and underline, Big, Big and bold, Big and wide, Very big, Smoothest, Smoother, Small. | `Normal` |

### Swearing

`swearing`: What happens to players who swear.

| Setting | What it does | Default |
| --- | --- | --- |
| **Words**<br>`words` | Messages with one of these words are not sent, except in groups. Small and large letters don't matter. | nothing |
| **Ban duration**<br>`banDuration` | How long players are banned the third time, in minutes. | `10` |
| **Message**<br>`message` | What players nearby are told about it. %player is replaced with the name, and %time with the time. | `%player has been kicked for swearing` |
| **Message range**<br>`messageRange` | How far away this message is seen, in metres. 0 switches it off. | `5000` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "announcement": [],
    "announcementInterval": 3600,
    "greeting": [
        {
            "color": "#DA70D6",
            "format": "Big",
            "text": "Welcome to the server!"
        },
        {
            "color": "#32CD32",
            "format": "Normal",
            "text": "Type /help to see the commands that you can use."
        }
    ],
    "swearing": {
        "banDuration": 10,
        "message": "%player has been kicked for swearing",
        "messageRange": 5000.0,
        "words": []
    },
    "tipInterval": 1800,
    "tips": [
        {
            "color": "#32CD32",
            "format": "Normal",
            "text": "Tip: type /pm and a name to write to someone, even if they are offline."
        },
        {
            "color": "#32CD32",
            "format": "Normal",
            "text": "Tip: type /time to see the time of the server."
        }
    ]
}
```

</details>
<!-- end -->
