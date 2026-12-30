# Tax

<!-- description of tax -->
Players can demand credits from others, who can pay or refuse.
<!-- end -->

This is for pirates, who can demand credits without having to type a lot in the middle of a fight.

1. The pirate targets a player and types `/tax 300`.
2. The player sees the **Demand message** and types `/pay`, or tries to get away.

With `/tax 0`, the pirate says that they don't want credits, but a fight.

If the player leaves the server without having paid, their ship is destroyed. You can change this with **Kill disconnecting players**.

Taxes can't be demanded in [peaceful systems](../reference/settings.md#general). Adapt the **Maximum tax** to what players earn on your server. New characters can't be taxed in their first hour, which you can change with **Minimum play time**.

## Commands

<!-- commands of tax -->
### For players

| Command | What it does |
| --- | --- |
| `/tax <amount>` | Demand listed amount from your current target. An amount of 0 declares hostilities. |
| `/pay` | Pays a tax request that has been issued to you. |
<!-- end -->

## Settings

<!-- settings of tax -->
These are in the file `config/tax.json`, and in the window under *Settings* > *Tax*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Maximum tax**<br>`maximumTax` | The most that a player can demand, in credits. | `3000000` |
| **Minimum play time**<br>`minimumPlayTime` | Characters that were played for less than this can't be taxed, in minutes. This protects new players. 0 switches it off. | `60` |
| **Demand message**<br>`demandMessage` | What the victim is told about the demand. %player and %amount are replaced. | `You have received a tax request: Pay %amount credits to %player! Type "/pay" to pay the tax.` |
| **Hunting message**<br>`huntingMessage` | What the victim is told if the attacker demands nothing. %player is replaced. | `You are being hunted by %player. Run for cover, they want to kill you!` |
| **Hunting confirmation**<br>`huntingConfirmation` | What the attacker is told in this case. %player is replaced. | `Good luck hunting %player !` |
| **Cannot pay message**<br>`cannotPayMessage` | What the victim is told after /pay in this case. | `This rogue isn't interested in money. Run for cover, they want to kill you!` |
| **Message style**<br>`messageStyle` | What the messages to the victim look like. | Color: `#90EE90`<br>Format: `Small` |
| **Kill disconnecting players**<br>`killDisconnectingPlayers` | Kills players who disconnect in space instead of paying. | `true` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "cannotPayMessage": "This rogue isn't interested in money. Run for cover, they want to kill you!",
    "demandMessage": "You have received a tax request: Pay %amount credits to %player! Type \"/pay\" to pay the tax.",
    "huntingConfirmation": "Good luck hunting %player !",
    "huntingMessage": "You are being hunted by %player. Run for cover, they want to kill you!",
    "killDisconnectingPlayers": true,
    "maximumTax": 3000000,
    "messageStyle": {
        "color": "#90EE90",
        "format": "Small"
    },
    "minimumPlayTime": 60
}
```

</details>
<!-- end -->
