# Dynamic Missions

<!-- description of dynamic_missions -->
Admins can start a mission of the single player story for a player.
<!-- end -->

For example, `.startmission Bob Mission_01a` starts the first mission of the story. Only one mission can run at a time, and `.endmission` ends it. The missions are those from the files of the game, in `DATA\MISSIONS`.

This is for events and for trying things out. The missions were made for a single player, so don't expect all of them to work well on a server. With **Show triggers** you can see how far the mission is.

The mission also ends if its player leaves, or if the plugin is unloaded.

## Commands

<!-- commands of dynamic_missions -->
### For admins

| Command | What it does | Right |
| --- | --- | --- |
| `.startmission <charname> <mission>` | Starts a mission of the story for a player and their group. | superadmin |
| `.endmission` | Ends the mission that is running. | superadmin |
<!-- end -->

## Settings

<!-- settings of dynamic_missions -->
These are in the file `config/dynamic_missions.json`, and in the window under *Settings* > *Dynamic Missions*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Show triggers**<br>`showTriggers` | Shows in the console and to the player which triggers of the mission are activated. | `false` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "showTriggers": false
}
```

</details>
<!-- end -->
