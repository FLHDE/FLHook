# Status File

<!-- description of status_file -->
Writes who is online and the load of the server into a JSON file, for example for a website.
<!-- end -->

The file is written when the server has started, and again whenever somebody joins, undocks or leaves. It looks like this:

```json
{
    "players": [
        {
            "group": "None",
            "name": "Bob",
            "rank": "12",
            "ship": "Starflier",
            "system": "New York"
        }
    ],
    "serverload": 4
}
```

- `serverload` is in milliseconds. More than 100 is too much.
- `group` is a number. Players with the same one are in a group.

If the file should be somewhere else, for example in the folder of your website, click on `...` next to **File** in the window, or type the complete path. The user who runs FLServer has to be able to write there.

## Settings

<!-- settings of status_file -->
These are in the file `config/status_file.json`, and in the window under *Settings* > *Status File*.

| Setting | What it does | Default |
| --- | --- | --- |
| **File**<br>`file` | Where the list of players who are online is saved, for example for a website. The folder is created if needed. | `EXPORTS/stats.json` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "file": "EXPORTS/stats.json"
}
```

</details>
<!-- end -->
