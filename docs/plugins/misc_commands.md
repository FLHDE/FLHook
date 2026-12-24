# Misc Commands

<!-- description of misc_commands -->
Small commands that need no plugin of their own: ship lights, shields, the position, the value of the ship, coins and dice, and help for ships that are stuck.
<!-- end -->

Some notes on the commands:

- `/lights toggle` is for the lights at the docking point. For colored lights, see [Ship Customization](ship_customization.md).
- `/shields` keeps the shield empty until the player types it again, for example for role play.
- `/droprep` is for players who belong to a faction and want to leave it. It takes effect after they have logged in again.
- `.smiteall` takes the shields of all players within 15K of you, and plays some music for it. `.smiteall die` destroys their ships. Players who are still alive get their shields back with `/shields`.

If you don't want one of the commands for players, add it to **Switched-off commands** in the [settings of FLHook](../reference/settings.md#general).

## Commands

<!-- commands of misc_commands -->
### For players

| Command | What it does |
| --- | --- |
| `/lights toggle` | Switches the lights of your ship on or off, if it has some at its docking point. |
| `/shields` | Switches your shields on or off. |
| `/pos` | Shows the position of your ship. |
| `/stuck` | Moves your ship a few metres, if it is stuck and stands still. |
| `/droprep` | Lowers your reputation with the faction that you belong to, so that you can leave it. |
| `/dice [sides]` | Rolls a dice, and shows the result to everyone nearby. It has 6 sides if you type no number. |
| `/coin` | Tosses a coin, and shows the result to everyone nearby. |
| `/value` | Shows how much your ship is worth, with its equipment and cargo. |

### For admins

| Command | What it does | Right |
| --- | --- | --- |
| `.smiteall [die]` | Takes the shields of all players near you, or destroys their ships as well. Only works in the game. | superadmin |
<!-- end -->

## Settings

<!-- settings of misc_commands -->
These are in the file `config/misc_commands.json`, and in the window under *Settings* > *Misc Commands*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Drop rep cost**<br>`dropRepCost` | What this costs, in credits. | `0` |
| **Stuck message**<br>`stuckMessage` | What players nearby are told when someone uses /stuck. %player is replaced with the name. | `Attention! Stand Clear. Towing %player` |
| **Dice message**<br>`diceMessage` | What players nearby are told when someone uses /dice. %player, %number and %max are replaced. | `%player rolled %number of %max` |
| **Coin message**<br>`coinMessage` | What players nearby are told when someone uses /coin. %player and %result are replaced. | `%player tosses %result` |
| **Smite music**<br>`smiteMusic` | The music that is played when an admin uses .smiteall. | `music_danger` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "coinMessage": "%player tosses %result",
    "diceMessage": "%player rolled %number of %max",
    "dropRepCost": 0,
    "smiteMusic": "music_danger",
    "stuckMessage": "Attention! Stand Clear. Towing %player"
}
```

</details>
<!-- end -->
