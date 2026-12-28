# Friend or Foe

<!-- description of friend_or_foe -->
Players can make others their friends or enemies, so that the game shows them in green or red. Whoever attacks a player becomes an enemy of the whole group.
<!-- end -->

In the game, players don't see who is a friend and who is an enemy, because everyone else is neutral to them. With this plugin, they decide it themselves:

- **Enemies:** `/hostile Bob` is enough. Both see each other in red.
- **Friends:** `/friend Bob` asks Bob, who accepts with `/friend Anna`. Then both see each other in green.
- **Neither of both:** `/neutral Bob` ends it. If the other one is still hostile, nothing changes until they type it too.

Without a name, the commands are for the player who is targeted. Characters remember their friends and enemies, also when somebody is renamed. The players both have to be online to change something.

Whoever shoots at a player becomes an enemy of them and of their whole group. This doesn't happen in a group, between friends, in collisions, and where players can't fight each other. Switch off **Hostile when attacked** if you don't want it.

The plugin only changes what players see. It doesn't decide who can fight whom.

This comes from the IFF of [Freelancer: Sirius Revival](https://github.com/Freelancer-Sirius-Revival/FLSR) by Skotty.

## Commands

<!-- commands of friend_or_foe -->
### For players

| Command | What it does |
| --- | --- |
| `/hostile [player]` | You and a player see each other as enemies. Without a name, it is the player you have targeted. |
| `/neutral [player]` | Ends that you are hostile or friendly to a player. |
| `/friend [player]` | Asks a player to be your friend, or accepts it if they have asked you. |
| `/attitude [player]` | Shows whether you and a player are hostile, neutral or friendly to each other. |
<!-- end -->

## Settings

<!-- settings of friend_or_foe -->
These are in the file `config/friend_or_foe.json`, and in the window under *Settings* > *Friend or Foe*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Hostile when attacked**<br>`hostileWhenAttacked` | Players become hostile to whoever shoots at them or at somebody in their group. This doesn't apply to friends. | `true` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "hostileWhenAttacked": true
}
```

</details>
<!-- end -->
