# Cargo Drop

<!-- description of cargo_drop -->
Decides what happens to the cargo of players who disconnect in space or die. It can stay in space for others to collect. Destroyed ships can also leave parts behind.
<!-- end -->

Nothing happens until you switch something on.

## Players Who Disconnect

Without this, players can save their cargo from pirates by simply disconnecting. These settings only work while the ship is still in space. So first set **Delay after F1** and **Delay after disconnecting** in the [settings of FLHook](../reference/settings.md#general), for example to 10000 for 10 seconds. During this time, the ship stops and loses its shield.

**Drop cargo** and **Kill** only happen if another player is in range, so nobody is punished for a bad connection while they are alone.

See also [Anti Jump Disconnect](anti_jump_disconnect.md) and [Tax](tax.md), which have more for this.

## Players Who Die

With **Drop cargo**, others can collect what the ship was carrying. Goods for missions and what is in **Never dropped** are lost.

## Settings

<!-- settings of cargo_drop -->
These are in the file `config/cargo_drop.json`, and in the window under *Settings* > *Cargo Drop*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Disconnecting**<br>`disconnecting` | What happens to players who disconnect while they are in space. Report: Tells everyone nearby. Message: What they are told. %player is replaced with the name, and %time with the time. Drop cargo: Drops the cargo of the player if another player is nearby. Kill: Kills the player if another player is nearby. Range: What counts as nearby, in metres. | Report: `false`<br>Message: `%player is attempting to engage cloaking device`<br>Drop cargo: `false`<br>Kill: `false`<br>Range: `5000` |
| **Death**<br>`death` | What the destroyed ship of a player leaves behind. | see below |
| **Container**<br>`container` | The container that floats in space with the dropped cargo. | `lootcrate_ast_loot_metal` |
| **Never dropped**<br>`neverDropped` | These items are never dropped, but lost. | `commodity_vips`, `commodity_prisoners` |

### Death

`death`: What the destroyed ship of a player leaves behind.

| Setting | What it does | Default |
| --- | --- | --- |
| **Drop cargo**<br>`dropCargo` | Drops the cargo, and all equipment that isn't mounted. | `false` |
| **Maximum count**<br>`maximumCount` | The most that is dropped of each kind of cargo. | `3000` |
| **Drop ship parts**<br>`dropShipParts` | Drops parts of the ship. | `false` |
| **Parts per mass**<br>`partsPerMass` | How many parts there are for the mass of the ship. With 0.1, a ship with a mass of 100 leaves 10 of each. | `0.1` |
| **Ship parts**<br>`shipParts` | What the parts of a ship are. | `commodity_super_alloys`, `commodity_engine_components` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "container": "lootcrate_ast_loot_metal",
    "death": {
        "dropCargo": false,
        "dropShipParts": false,
        "maximumCount": 3000,
        "partsPerMass": 0.10000000149011612,
        "shipParts": [
            "commodity_super_alloys",
            "commodity_engine_components"
        ]
    },
    "disconnecting": {
        "dropCargo": false,
        "kill": false,
        "message": "%player is attempting to engage cloaking device",
        "range": 5000.0,
        "report": false
    },
    "neverDropped": [
        "commodity_vips",
        "commodity_prisoners"
    ]
}
```

</details>
<!-- end -->
