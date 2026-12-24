# System Sensor

<!-- description of system_sensor -->
Players with some equipment see who uses the trade lanes and jump gates of the system, and can look up what ship and cargo they had.
<!-- end -->

This is for clans that control a system, for police, and for pirates.

1. Add a sensor for the **System**, and choose the **Equipment** that a ship needs to use it, for example a certain scanner.
2. A player with this equipment is told about the sensor when they undock or jump into the system.
3. `/net all` shows them who enters or leaves trade lanes and who comes out of jump gates, and where. `/net jumponly` shows only the jump gates.
4. `/showscan Bob` shows which weapons and cargo Bob had at that time.

Jump holes don't have sensors, so smugglers can use those.

Sensors with the same number as **Network** work together. For example, someone with a sensor for New York sees California too, if both have the number 1.

## Commands

<!-- commands of system_sensor -->
### For players

| Command | What it does |
| --- | --- |
| `/showscan <player>` | Shows the weapons and the cargo that a player had when the sensors saw them. |
| `/net <all/jumponly/off>` | Shows who uses trade lanes and jump gates, or only jump gates. Your ship needs a sensor for the system. |
<!-- end -->

## Settings

<!-- settings of system_sensor -->
These are in the file `config/system_sensor.json`, and in the window under *Settings* > *System Sensor*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Sensors**<br>`sensors` | The sensors that show players who uses jump gates and trade lanes. | see below |

### Sensors

`sensors`: The sensors that show players who uses jump gates and trade lanes. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **System**<br>`system` | The system that it works in. | `fp7_system` |
| **Equipment**<br>`equipment` | What players need to have mounted to use it. | `ge_s_scanner_01` |
| **Network**<br>`network` | Sensors with the same number work together: players in one of the systems also see what happens in the others. | `1` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "sensors": [
        {
            "equipment": "ge_s_scanner_01",
            "network": 1,
            "system": "fp7_system"
        }
    ]
}
```

</details>
<!-- end -->
