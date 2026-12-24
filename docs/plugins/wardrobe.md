# Wardrobe

<!-- description of wardrobe -->
Players can change the head and the body of their character. You choose which ones there are.
<!-- end -->

Players type `/wardrobe head` or `/wardrobe body` at a base to see what they can choose, and for example `/wardrobe head edo` to change it. They are kicked for a moment while FLHook changes their character.

The name is what players type, so it should be short and without spaces. The heads and bodies are those from `bodyparts.ini` of the game, and you can choose them from a list in the window.

Heads and bodies have to fit together. A head for a woman on a body for a man looks wrong, so better give them names that show this, such as `f_juni`.

## Commands

<!-- commands of wardrobe -->
### For players

| Command | What it does |
| --- | --- |
| `/wardrobe <head/body> [name]` | Changes your head or body. Without a name, it lists what you can choose. |
<!-- end -->

## Settings

<!-- settings of wardrobe -->
These are in the file `config/wardrobe.json`, and in the window under *Settings* > *Wardrobe*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Heads**<br>`heads` | The heads that players can choose. They type the name in the chat, so it can't have spaces. It has a list with these two columns: Name, Head. | `edo`: `ku_edo_head`<br>`trent`: `benchmark_male_head` |
| **Bodies**<br>`bodies` | The bodies that players can choose, in the same way. It has a list with these two columns: Name, Body. | `edo`: `ku_edo_body`<br>`journeyman`: `pl_male1_journeyman_body` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "bodies": {
        "edo": "ku_edo_body",
        "journeyman": "pl_male1_journeyman_body"
    },
    "heads": {
        "edo": "ku_edo_head",
        "trent": "benchmark_male_head"
    }
}
```

</details>
<!-- end -->
