# Death Penalty

<!-- description of death_penalty -->
Players lose credits when they die, depending on what their ship is worth. Their killer can get a part of it.
<!-- end -->

With a **Penalty** of 5, a player whose ship, cargo and credits are worth 1,000,000 loses 50,000 credits when they die. This is worked out when they undock. Players are told how much it is, unless they switch this off with `/dp off`.

With a **Killer share** of 50, the player who killed them gets half of it.

Nothing happens while the penalty is 0, which it is at first. Two ideas:

- Put the system of your [arena](arena.md) into **Excluded systems**.
- Set the starter ship to 0 in **Ship penalties**, so that new players lose nothing.

## Commands

<!-- commands of death_penalty -->
### For players

| Command | What it does |
| --- | --- |
| `/dp [on/off]` | Shows the credits you would be charged if you died, or turns the notices about them on or off. |
<!-- end -->

## Settings

<!-- settings of death_penalty -->
These are in the file `config/death_penalty.json`, and in the window under *Settings* > *Death Penalty*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Penalty**<br>`penalty` | How much of what they are worth players lose when they die, in percent. For example 5. They never lose more credits than they have. From 0 to 100. | `0` |
| **Killer share**<br>`killerShare` | How much of what the victim loses the killer gets, in percent. From 0 to 100. | `0` |
| **Excluded systems**<br>`excludedSystems` | Dying costs nothing in these systems. | `fp7_system` |
| **Ship penalties**<br>`shipPenalties` | Ships that cost more or less to lose. They have this penalty in place of the normal one, in percent. It has a list with these two columns: Ship, Penalty. | `ge_fighter`: `0` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "excludedSystems": [
        "fp7_system"
    ],
    "killerShare": 0.0,
    "penalty": 0.0,
    "shipPenalties": {
        "ge_fighter": 0.0
    }
}
```

</details>
<!-- end -->
