# Carrier

<!-- description of carrier -->
Players can dock at the large ships of others. While they are on board, they are on a base that you choose. When they undock, they are where the ship is then, and they come back to it when they die.
<!-- end -->

1. Somebody with a large ship and the player who wants to dock are in a group.
2. The player selects the large ship, flies close to it and types `/dock`.
3. They are on board now. This is a base of the game, where they can do what is possible there, for example repair their ship.
4. When they undock, they are at the large ship again, wherever it is then. If it is in another system, they get there through the jump gates and jump holes on the way, without having to do anything.

Whoever dies after that is on board again. So a large ship can bring its whole group to a fight far away, and keep them there. This ends when they dock somewhere else, or leave the group.

If the large ship is on a base when a player undocks, they get to this base. If its player is not online, they get to the last base where it has been, or to where they have docked at it if it was at none since. So nobody gets lost, also if the server is restarted while they are on board. If the large ship is on the base that is also its own interior, they just undock from there and are not its passengers any more.

Nobody can leave the ship while it is in a trade lane, about to jump, or invisible with [Cloak](cloak.md).

## Setting It Up

Add an entry to **Ships** for each ship that others can dock at. There are none at first.

- **Interior** is the base where players are while they are on board. In a mod, this is best a base that only exists for this, in a system of its own with jump holes to the other systems. Without a mod, it can be any base, for example a battleship. Choose one with jump gates or jump holes that lead to where the players fly.
- **Dock position** is where players have to fly to, and where they are when they leave. It should be outside of the ship, so that nobody crashes into it. For example, `x: 0, y: -90, z: -120` is 90 metres below the middle of the ship and 120 metres in front of it.
- **Too large ships** are those that are not supposed to dock at another one, for example gunboats and transports.

[Docking Rules](docking_rules.md) also apply to the jump gates on the way. A player who can't use one of them doesn't get to the ship.

This comes from [Freelancer: Sirius Revival](https://github.com/Freelancer-Sirius-Revival/FLSR) by Skotty.

## Commands

<!-- commands of carrier -->
### For players

| Command | What it does |
| --- | --- |
| `/dock` | Docks at the ship of another player that is large enough. Select it, and fly close to it first. |
<!-- end -->

## Settings

<!-- settings of carrier -->
These are in the file `config/carrier.json`, and in the window under *Settings* > *Carrier*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Ships**<br>`ships` | The ships that can take others on board. | see below |
| **Too large ships**<br>`tooLargeShips` | Ships that are too large to dock at another one. Those that can take others on board always are. | nothing |
| **Dock distance**<br>`dockDistance` | How far away from the dock position somebody can be to dock, in metres. | `100` |
| **Only group**<br>`onlyGroup` | Players can only dock at ships of their own group. | `true` |

### Ships

`ships`: The ships that can take others on board. Each entry has these settings:

| Setting | What it does | Default |
| --- | --- | --- |
| **Ship**<br>`ship` | The ship. | `li_freighter` |
| **Slots**<br>`slots` | How many ships there is room for. At least 1. | `2` |
| **Interior**<br>`interior` | The base where players are while they are on board. All ships of this kind have the same one. | `li01_03_base` |
| **Dock position**<br>`dockPosition` | Where others dock and leave, in metres from the middle of the ship. x is to the right, y is up, and z is to the back. | X: `0`<br>Y: `-50`<br>Z: `0` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "dockDistance": 100.0,
    "onlyGroup": true,
    "ships": [],
    "tooLargeShips": []
}
```

</details>
<!-- end -->
