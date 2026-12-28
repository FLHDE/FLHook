# Discord

<!-- description of discord -->
A bot on Discord shows how many players are online, and who. It can also connect the chat of the game to a channel.
<!-- end -->

The bot is offline while the server is down, so everyone can see on Discord whether they can play. With `/online` it answers like this:

> **Who Is Online**
> Players: 2 of 69
>
> **Anna** – Starflier
> **Bob** – Patriot

The game never waits for Discord. If Discord can't be reached, the bot tries it again from time to time.

## Creating the Bot

You need the right *Manage Server* on your Discord server for this.

1. Open the [Developer Portal](https://discord.com/developers/applications) of Discord and click on **New Application**. Its name is the name of the bot.
2. On the page **Bot**, you can choose a picture. Click on **Reset Token** there and copy the token, because Discord only shows it once.
3. On the page **OAuth2**, tick **bot** and **applications.commands** in the *URL Generator*. Open the address that it creates, and choose your Discord server.
4. Paste the token into the setting **Token**. After a few seconds, the console tells that the bot is online, and the bot appears in the list of members.

**Keep the token secret.** Everybody who has it can use the bot. It is in the file `config/discord.json`, so don't publish this file, for example on GitHub. If the token gets out, click on **Reset Token** again, and use the new one.

Use a bot of its own for each server. If another program uses the same bot, both change its status, and both answer to `/online`.

If you type `/` on Discord and the command is not there, restart Discord. It only asks for new commands from time to time.

## Connecting the Chat

The players and the people in one channel on Discord can read each other. This is off by default. To switch it on:

1. Open the [Developer Portal](https://discord.com/developers/applications), choose your bot, and switch on **Message Content Intent** on the page **Bot**. Otherwise, the bot can't read messages.
2. Switch on the *Developer Mode* in the settings of Discord, right-click on the channel, and choose *Copy Channel ID*.
3. Paste the ID into the setting **Channel for the chat**. The bot needs the rights *View Channel* and *Send Messages* there.

- **From the game to Discord:** Everything that the players write to everyone, which is `/universe` or `/u`. If all normal chat should be on Discord, set [Normal chat goes to](../moderation.md#who-reads-the-chat) to `Universe`. What they write to their system, to their group or to each other stays in the game.
- **From Discord to the game:** Players see `[Discord] Bob: Hello`. Pictures and emojis are left out, because the game can't show them, and long messages are shortened. What other bots write is ignored.

Players who don't want to read it type `/ignore tag [Discord]`, or `/set universechat off` to read only their own system.

Nobody can call people on Discord with `@everyone` or `@Bob` from the game. The word filter of [Chat](chat.md) also works for what goes to Discord, but not for what comes from there. Discord has its own under *Server Settings* > *AutoMod*.

## Linux

The connection to Discord is encrypted. Wine needs the 32-bit version of GnuTLS for that. On Debian 12, this installs it:

```
apt install libgnutls30:i386 ca-certificates
```

## For Other Plugins

Plugins can write into the channels of Discord with the bot:

```cpp
#include "../discord/Discord.hpp"

using Plugins::Discord::DiscordCommunicator;

if (const auto* discord = static_cast<DiscordCommunicator*>(PluginCommunicator::ImportPluginCommunicator(DiscordCommunicator::pluginName)))
	discord->Write("123456789012345678", std::format(L"**{}** has won the race!", discord->Escape(name)));
```

The first text is the ID of the channel. The bot needs the right to write there. The function returns immediately, and the bot sends the text soon after. It takes care of how much Discord allows at once.

## Settings

<!-- settings of discord -->
These are in the file `config/discord.json`, and in the window under *Settings* > *Discord*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Token**<br>`token` | The token of your bot, which is its password. The guide tells how to get one. Keep it secret, because everybody who has it can use the bot. Without it, the plugin does nothing. | nothing |
| **Status**<br>`status` | What Discord shows below the name of the bot. %online and %max are replaced with how many players there are and how many there can be. Nothing is shown if it is empty. | `with %online/%max players` |
| **Title**<br>`title` | The title of the answer to /online, for example the name of your server. | `Who Is Online` |
| **Show systems**<br>`showSystems` | /online also tells which system the players are in. | `false` |
| **Channel for the chat**<br>`chatChannel` | The ID of a channel on Discord. The players and the people in this channel can read each other then, as far as the players write to everyone on the server. The guide tells how to find the ID. The chat stays in the game if it is empty. | nothing |
| **Address of Discord**<br>`address` | Where Discord is. Only change it if the server can't reach Discord directly, and you know another way. | `https://discord.com/api/v10` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "address": "https://discord.com/api/v10",
    "chatChannel": "",
    "showSystems": false,
    "status": "with %online/%max players",
    "title": "Who Is Online",
    "token": ""
}
```

</details>
<!-- end -->
