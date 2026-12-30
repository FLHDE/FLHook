# Login Sound

<!-- description of login_sound -->
Plays a sound when a player logs in. It is a random one from your list.
<!-- end -->

The sounds have to be ones that the players have, because only the name is sent to them. In the window, you can choose from all sounds in the files of the game. For a sound of your own, every player needs your mod.

[Voice Lines](../reference/voice-lines/README.md#cutscenes) has what is said in the cutscenes. For example, `dx_s003x_0802_trent` is Trent, who asks: "What is this stuff?"

## Settings

<!-- settings of login_sound -->
These are in the file `config/login_sound.json`, and in the window under *Settings* > *Login Sound*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Sounds**<br>`sounds` | One of these is played when a player logs in. | `dx_s075x_03a03_or_pilot_03`, `dx_s032a_01a01_hvis_xtr_1`, `dx_s075x_03a01_or_pilot_01`, `dx_s075x_03a02_or_pilot_02`, `dx_s003x_0801_trent`, `dx_s003x_0802_trent` and 3 more |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "sounds": [
        "dx_s075x_03a03_or_pilot_03",
        "dx_s032a_01a01_hvis_xtr_1",
        "dx_s075x_03a01_or_pilot_01",
        "dx_s075x_03a02_or_pilot_02",
        "dx_s003x_0801_trent",
        "dx_s003x_0802_trent",
        "dx_s004x_1302_juni",
        "dx_s009d_0101_trent",
        "dx_s071c_0101_trent"
    ]
}
```

</details>
<!-- end -->
