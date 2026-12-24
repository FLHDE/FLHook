# Connection Monitor

<!-- description of connection_monitor -->
Measures the ping, the lost packets and the lag of all players. Can kick those with a bad connection.
<!-- end -->

Players type `/ping` to see their own connection, or that of the player they have targeted. The first values appear after about two minutes.

## Kicking Players with a Bad Connection

Nobody is kicked until you set a limit, because all of them are 0 at first. Start with high values, for example 500 for the **Maximum ping** and 20 for the **Maximum loss**, and watch who is kicked. The reasons are in the [log of kicks](../moderation.md#logs).

Players who were kicked can't come back for an hour. This needs **Allow temporary bans** in the [settings of FLHook](../reference/settings.md#general). Without it, they are not kicked at all.

A player with a bad connection is less of a problem as long as the server has little to do. With **Minimum server load**, nobody is kicked until the load is at least that high.

## For Admins

`.getstats` shows the connection of all players. The plugin also replaces the `.kick` of FLHook, so that it works for players whose connection hangs.

## Commands

<!-- commands of connection_monitor -->
### For players

| Command | What it does |
| --- | --- |
| `/ping` | Shows the ping, the loss and the lag of the player that you have targeted, or your own. |

### For admins

| Command | What it does | Right |
| --- | --- | --- |
| `.getstats` | Shows the ping, the loss and the lag of all players. | other |
| `.kick <player> [reason]` | Disconnects a player from the server. | kickban |
<!-- end -->

## Settings

<!-- settings of connection_monitor -->
These are in the file `config/connection_monitor.json`, and in the window under *Settings* > *Connection Monitor*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Maximum ping**<br>`maximumPing` | Players with a higher average ping are kicked, for example 400. In milliseconds, 0 switches it off. | `0` |
| **Ping time**<br>`pingTime` | Over how many seconds the ping is measured. At least 1. | `120` |
| **Maximum fluctuation**<br>`maximumFluctuation` | Players whose ping goes up and down by more than this are kicked, for example 300. In milliseconds, 0 switches it off. | `0` |
| **Maximum loss**<br>`maximumLoss` | Players who lose more than this percentage of their data are kicked, for example 10. 0 switches it off. | `0` |
| **Loss time**<br>`lossTime` | Over how many seconds the lost data is measured. At least 4. | `120` |
| **Maximum lag**<br>`maximumLag` | Players are kicked if more than this percentage of their updates come late, for example 50. 0 switches it off. | `0` |
| **Lag updates**<br>`lagUpdates` | Over how many updates the lag is measured. | `50` |
| **Lag threshold**<br>`lagThreshold` | How late an update has to be to count as lag, in milliseconds. | `50` |
| **Minimum server load**<br>`minimumServerLoad` | Players are only kicked if the load of the server is at least this, in milliseconds. | `0` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "lagThreshold": 50,
    "lagUpdates": 50,
    "lossTime": 120,
    "maximumFluctuation": 0,
    "maximumLag": 0,
    "maximumLoss": 0,
    "maximumPing": 0,
    "minimumServerLoad": 0,
    "pingTime": 120
}
```

</details>
<!-- end -->
