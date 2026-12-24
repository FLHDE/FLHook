# Jump Drive

<!-- description of jump_drive -->
Ships with a jump drive can jump to another place in the system, or through a jump gate or a jump hole that is far away. The drive is an item that you choose. It needs time to charge, and fuel.
<!-- end -->

1. The player mounts an item that you have made a drive, and has enough fuel on board.
2. They select a target and type `/jump`, or give a position, for example `/jump 10000 0 -25000`.
3. After the **Charge time** the ship jumps. Players nearby are warned by the **Charging message**, and have this time to stop it with a cruise disruptor.
4. The drive needs the **Cooldown** until the next jump.

If the target is a jump gate or a jump hole, the ship goes through it. Typing `/jump` again while the drive is charging stops it.

## Setting It Up

Choose an item that players can mount but that doesn't matter otherwise, for example one that your mod adds. You can have several drives with different ranges.

Put systems into **Blocked systems** where nobody should appear out of nowhere, for example those of an [arena](arena.md). Jump drives also get players past the bases of others, but not past [Docking Rules](docking_rules.md) for a gate.

## Commands

<!-- commands of jump_drive -->
### For players

| Command | What it does |
| --- | --- |
| `/jump [x] [y] [z]` | Jumps to your target, or to a position in this system. If your target is a jump gate or a jump hole, you go through it. |
<!-- end -->

## Settings

<!-- settings of jump_drive -->
These are in the file `config/jump_drive.json`, and in the window under *Settings* > *Jump Drive*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Drives**<br>`drives` | Ships can jump if one of these items is mounted on them. | see below |
| **Blocked systems**<br>`blockedSystems` | Jump drives don't work in these systems. | `li01` |
| **Minimum hull**<br>`minimumHull` | How much of the hull must be left to jump, in percent. From 0 to 100. | `50` |
| **Disruptors stop charging**<br>`disruptorsStopCharging` | A cruise disruptor that hits the ship stops the drive while it is charging. | `true` |
| **Charging message**<br>`chargingMessage` | What players within 15K are told. %player is replaced. If this is empty, they are told nothing. | `%player is charging a jump drive.` |

### Drives

`drives`: Ships can jump if one of these items is mounted on them. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Item** | The name of the entry in the file. | `cloak_fighter` |
| **Fuel**<br>`fuel` | What is needed for each jump. If this is empty, the drive needs no fuel. | `commodity_h_fuel` |
| **Fuel amount**<br>`fuelAmount` | How much fuel each jump needs. | `10` |
| **Charge time**<br>`chargeTime` | How long the drive needs before the ship jumps, in seconds. | `10` |
| **Cooldown**<br>`cooldown` | How long it takes after a jump until the next one is possible, in seconds. | `60` |
| **Range**<br>`range` | How far a ship can jump, in metres. 0 is for any distance. | `100000` |
| **Can use gates**<br>`usesGates` | Lets ships go through jump gates and jump holes from far away, if these are in range. | `true` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "blockedSystems": [
        "li01"
    ],
    "chargingMessage": "%player is charging a jump drive.",
    "disruptorsStopCharging": true,
    "drives": {
        "cloak_fighter": {
            "chargeTime": 10,
            "cooldown": 60,
            "fuel": "commodity_h_fuel",
            "fuelAmount": 10,
            "range": 100000.0,
            "usesGates": true
        }
    },
    "minimumHull": 50.0
}
```

</details>
<!-- end -->
