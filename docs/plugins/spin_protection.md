# Spin Protection

<!-- description of spin_protection -->
Stops large ships from spinning wildly after a much smaller ship has hit them.
<!-- end -->

In Freelancer, a small ship can make a large one spin by flying into it. This plugin takes that push back if the one that was hit has at least twice the mass, and at least the **Minimum mass**.

The mass of ships is in `shiparch.ini` of the game. A Starflier has a mass of 100, and most freighters 300.

## Settings

<!-- settings of spin_protection -->
These are in the file `config/spin_protection.json`, and in the window under *Settings* > *Spin Protection*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Minimum mass**<br>`minimumMass` | Only ships with at least this mass are protected. They also need twice the mass of the ship that hits them. | `180` |
| **Strength**<br>`strength` | How much of the push is taken back. 1 is all of it, and 0.5 is half of it. | `1` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "minimumMass": 180.0,
    "strength": 1.0
}
```

</details>
<!-- end -->
