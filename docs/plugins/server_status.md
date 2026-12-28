# Server Status

<!-- description of server_status -->
Writes who is online and how the server is doing into a JSON file, for example for a website. Can also show it in Discord.
<!-- end -->

The file is written again whenever somebody joins, undocks or leaves. It looks like this:

```json
{
    "players": [
        {
            "group": "None",
            "name": "Bob",
            "rank": "12",
            "ship": "Starflier",
            "system": "New York"
        }
    ],
    "serverload": 4
}
```

- `serverload` is in milliseconds. More than 100 is too much.
- `group` is a number. Players with the same one are in a group.

If the file should be somewhere else, for example in the folder of your website, click on `...` next to **File** in the window, or type the complete path. The user who runs FLServer has to be able to write there.

## Showing It in Discord

The plugin can write into a channel of Discord who is online, with the ship of each player. It is one message, which is updated every minute.

1. In Discord, open the settings of the channel, and create a webhook under *Integrations*.
2. Copy its address into **Discord webhook**. It looks like `https://discord.com/api/webhooks/1234/abcd`. Keep it secret, because everybody who knows it can write into the channel.

If somebody deletes the message, the plugin writes a new one. When FLServer is closed, the message says that the server is offline. After a crash it can't do that, but the message always shows how long ago it was updated.

On Linux, Wine needs the 32-bit version of GnuTLS for this. On Debian, that is the package `libgnutls30:i386`.

The idea comes from the bot of [Freelancer: Sirius Revival](https://github.com/Freelancer-Sirius-Revival/FLSR).

## Settings

<!-- settings of server_status -->
These are in the file `config/server_status.json`, and in the window under *Settings* > *Server Status*.

| Setting | What it does | Default |
| --- | --- | --- |
| **File**<br>`file` | Where the list of players who are online is saved, for example for a website. The folder is created if needed. | `EXPORTS/stats.json` |
| **Discord webhook**<br>`discordWebhook` | The address of a webhook of Discord. The plugin writes a message into its channel, and updates it every minute. Everybody who knows the address can write there, so keep it secret. Nothing is sent if it is empty. | nothing |
| **Discord title**<br>`discordTitle` | The title of the message in Discord, for example the name of the server. | `Server Status` |
| **Discord show systems**<br>`discordShowSystems` | Also shows in Discord which system the players are in. | `false` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "discordShowSystems": false,
    "discordTitle": "Server Status",
    "discordWebhook": "",
    "file": "EXPORTS/stats.json"
}
```

</details>
<!-- end -->
