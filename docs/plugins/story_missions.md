# Story Missions

<!-- description of story_missions -->
Admins can start a mission of the single player story for a player.
<!-- end -->

For example, `.storystart Bob mission_01a` starts the first mission of the story. Only one of them can run at a time, and `.storystop` ends it. They are the missions from the files of the game, in `DATA\MISSIONS`.

This is for events and for trying things out. The missions were made for a single player, so don't expect all of them to work well on a server. With **Show triggers** you can see how far the mission is.

The mission also ends if its player leaves, or if the plugin is unloaded.

To write missions of your own, for any number of players and as many at the same time as you want, use [Missions](missions.md).

## Commands

<!-- commands of story_missions -->
### For admins

| Command | What it does | Right |
| --- | --- | --- |
| `.storystart <player> <mission>` | Starts a mission of the story for a player and their group. | superadmin |
| `.storystop` | Ends the mission of the story that is running. | superadmin |
<!-- end -->

## Settings

<!-- settings of story_missions -->
These are in the file `config/story_missions.json`, and in the window under *Settings* > *Story Missions*.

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
