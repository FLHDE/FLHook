# Cloak

<!-- description of cloak -->
Players can make their ship invisible, if they have an item that you choose. They become visible near jump gates, when they dock or use a trade lane, and when a cruise disruptor hits them. The cloaking device can need fuel or energy.
<!-- end -->

1. The player buys the item that you have chosen, and undocks.
2. They type `/cloak`. The ship cloaks in the time that the cloaking device needs, 4 seconds with the one of the game. Nobody can see or target it then, also not the friends of the player.
3. `/cloak` again makes the ship visible. It also becomes visible near jump gates and jump holes, in the **Blocked areas**, in trade lanes, when it docks, when a cruise disruptor hits it, and when the fuel or the energy is used up.
4. The cloaking device needs the **Cooldown** until the ship can cloak again.

Cloaked ships can shoot, but their shield is off until they are completely visible again. Guided missiles don't find them.

## Setting It Up

Players of an unchanged game can use this, because all ships that they can buy have a place for the cloaking device of the game. You only choose the **Item** that they need for it:

- **Something in the cargo hold**, for example a commodity. This is the easiest way.
- **A piece of equipment**, for example a weapon that your mod adds. If it is a gun, a mine dropper or a countermeasure dropper, players can also cloak by switching it on in their list of weapons.
- **The cloaking device itself**, if your mod sells it. The game has none in its shops, so with the defaults nobody can cloak yet.
- **Nothing.** Then everybody can cloak.

You can have several devices, for example a better one for some **Ships**, or one that needs less **Fuel**. Players get the first one in the list that fits, so put the better ones first. They get it when they undock, not when they receive the item in space.

With **Uses energy**, the energy of the ship doesn't recharge while it is cloaked. If the item is a weapon, it is also fired all the time, and its energy per shot decides how long the ship can stay cloaked. Give it a weapon without damage and effects then.

Things to know:

- Ships that have just undocked, or that come into view, fade in like after cloaking. That is how the game shows every ship with a cloaking device.
- Unload the plugin only when nobody is in space. Otherwise cloaked ships stay so until they dock.

This comes from [Freelancer: Sirius Revival](https://github.com/Freelancer-Sirius-Revival/FLSR) by Skotty, and from an older plugin by Cannon.

## Commands

<!-- commands of cloak -->
### For players

| Command | What it does |
| --- | --- |
| `/cloak` | Makes your ship invisible, or visible again. It needs a cloaking device for that. |
<!-- end -->

## Settings

<!-- settings of cloak -->
These are in the file `config/cloak.json`, and in the window under *Settings* > *Cloak*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Devices**<br>`devices` | The cloaking devices. A player gets the first one for which they have the item and the ship. | see below |
| **Gate distance**<br>`gateDistance` | Ships that come closer to a jump gate than this become visible, in metres. 0 is for never. | `2000` |
| **Hole distance**<br>`holeDistance` | Ships that come closer to a jump hole than this become visible, in metres. 0 is for never. | `1000` |
| **Blocked areas**<br>`blockedAreas` | Other places where cloaking devices don't work. | see below |
| **Disruptors stop cloaks**<br>`disruptorsStopCloaks` | Ships that are hit by a cruise disruptor become visible. | `true` |

### Devices

`devices`: The cloaking devices. A player gets the first one for which they have the item and the ship. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Item**<br>`item` | What players need to cloak, mounted on the ship or in the cargo hold. If this is the cloaking device itself, it has to be mounted. If this is empty, everybody can cloak. | `cloak_fighter` |
| **Ships**<br>`ships` | The ships that can cloak with it. If there are none here, all ships can. | nothing |
| **Cloaking device**<br>`device` | The cloaking device of the game that hides the ship. The plugin puts it on the ship while it is in space. How long it needs and what it looks like is in the files of the game. | `cloak_fighter` |
| **Hardpoint**<br>`hardpoint` | The place on the ship for the cloaking device. All ships of the game that players can buy have this one. | `HpCloak01` |
| **Fuel**<br>`fuel` | What is used up while the ship is cloaked. If this is empty, it needs no fuel. | nothing |
| **Fuel seconds**<br>`fuelSeconds` | How long one unit of the fuel lasts, in seconds. At least 1. | `10` |
| **Cooldown**<br>`cooldown` | How long it takes until a ship can cloak again after it has become visible, in seconds. | `10` |
| **Uses energy**<br>`usesEnergy` | The energy of the ship doesn't recharge while it is cloaked, and the item is fired all the time if it is a weapon. The ship becomes visible when there is nearly no energy left. | `false` |
| **Cloak fuse**<br>`cloakFuse` | The name of a fuse from the files of the game that burns while the ship cloaks, for example for another effect. | nothing |
| **Uncloak fuse**<br>`uncloakFuse` | The name of a fuse that burns while the ship becomes visible. | nothing |

### Blocked areas

`blockedAreas`: Other places where cloaking devices don't work. Each entry has these settings:

| Setting | What it does | Default |
| --- | --- | --- |
| **Object**<br>`object` | The nickname of an object in space that is in the middle of the area. If this is empty, the system and the position count. | nothing |
| **System**<br>`system` | The system. | `li01` |
| **Position**<br>`position` | The middle of the area, in metres from the middle of the system. y is the height. | X: `0`<br>Y: `0`<br>Z: `0` |
| **Radius**<br>`radius` | How large the area is, in metres from its middle. | `1000` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "blockedAreas": [],
    "devices": [
        {
            "cloakFuse": "",
            "cooldown": 10,
            "device": "cloak_fighter",
            "fuel": "",
            "fuelSeconds": 10,
            "hardpoint": "HpCloak01",
            "item": "cloak_fighter",
            "ships": [],
            "uncloakFuse": "",
            "usesEnergy": false
        }
    ],
    "disruptorsStopCloaks": true,
    "gateDistance": 2000.0,
    "holeDistance": 1000.0
}
```

</details>
<!-- end -->
