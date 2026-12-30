# Operating a Server

## Stopping the Server

Use **Shut down** in the tab [Server](window.md#server) of the window, or this command:

```
.shutdown 15
```

The players are warned now, and again 10, 5, 2 and 1 minutes and 30 and 10 seconds before the end. Then all characters are saved, the players are disconnected, and the server ends. Without a number this happens at once. `.cancelshutdown` stops the countdown.

Don't end the process in the task manager. What players have done since the last save would be lost.

## Restarts

FLServer gets slower and less reliable if it runs for a long time, so it restarts every day at 3:00, in the time zone of the computer. You can change the time, or add more, under *Settings* > *FLHook* > *Restarts*. Without any time there, it doesn't restart.

Players are warned 10, 5 and 1 minutes before. You can change this under *Warnings* in the same place: how many warnings there are, when each of them comes, and what it says. Players can also ask with `/nextrestart`. `.cancelshutdown` skips a restart that has already been announced.

The server also restarts if it uses more than 1200 MB of memory for a minute, or if its load is higher than 3000 ms for that long. Players are warned a minute before. You can change both limits there too. A healthy server only needs a few hundred MB, and FLServer crashes at about 2000 MB.

**FLHook can only stop the server, not start it again.** That is what FLWatcher is for. If it isn't running, FLHook leaves out the daily restarts.

## FLWatcher

`FLWatcher.exe` is a small program that starts the server, and starts it again whenever that is necessary:

| What happens | What FLWatcher does |
| --- | --- |
| The server crashes or is closed, for example by a daily restart | It starts the server again after 10 seconds. |
| The server hangs, so it doesn't react for a minute | It ends the server, and starts it again. |
| The server isn't ready after 5 minutes | The same. |
| The server keeps crashing | It waits longer each time, up to 5 minutes. |

It is in `EXE` with the rest of FLHook. Start it instead of `FLServer.exe`. There is nothing to set up. If the server already runs, FLWatcher takes over from there.

- If the server runs without FLWatcher, the console and the top of the [window](window.md) say so.
- **To keep the server off**, close FLWatcher first, and then shut down the server. The server runs on if you only close FLWatcher.
- `EXE\logs\FLWatcher.log` says when the server was started again, and why.
- If the server hangs, players lose what they have done since the last save, because FLServer can't save anything then. FLWatcher writes a file `EXE\logs\debug\flserver_hangs_<date>.dmp`, which shows programmers where it was stuck.
- If FLServer needs other arguments, such as `/p2302` for the port, start FLWatcher with them. It adds `-c` itself. Without that, FLServer would wait until somebody presses *OK*.
- `FLWatcher.exe` and `FLHook.dll` have to be from the same version.

### Starting It with the Computer

On Windows, put a shortcut to `FLWatcher.exe` into the folder that opens if you enter `shell:startup` in *Run* (Windows key + R). The user has to be logged in, because FLServer has a window.

On Linux, FLWatcher runs in Wine like the server. Use a service of systemd, for example this one:

```ini
[Unit]
Description=Freelancer server
After=network-online.target

[Service]
User=freelancer
Environment=WINEPREFIX=/home/freelancer/.wine
Environment=DISPLAY=:1
WorkingDirectory=/home/freelancer/server/EXE
ExecStart=/usr/bin/wine FLWatcher.exe
Restart=always
RestartSec=15
KillMode=process

[Install]
WantedBy=multi-user.target
```

- `DISPLAY` has to be a display that exists before the service starts, for example one of Xvfb or VNC. A display of remote desktop only exists after somebody has logged in.
- With `KillMode=process`, stopping the service only ends FLWatcher. Otherwise systemd would also kill FLServer, without saving the characters. So to stop the server, stop the service first, and then use `.shutdown`.

## Backups

Everything that players own is in the folder `My Games\Freelancer`, in the documents of the user who runs the server. If there is a `SavePath` in `EXE\dacom.ini`, it is that folder instead.

| What | Where |
| --- | --- |
| Characters, bans, rights of admins | The folder `Accts` |
| Banks | `banks.sqlite` next to `Accts` |
| Depots | `depot.sqlite` next to `Accts` |
| Hangars | `hangar.sqlite` next to `Accts` |
| Mails that wait for players | `mail.sqlite` next to `Accts` |
| Progress of community goals | `CommunityGoals.json` next to `Accts` |
| How much is left in the fields of [Mining Control](plugins/mining_control.md) | `MiningStats.json` next to `Accts` |
| Who is on board of a [carrier](plugins/carrier.md) | `Passengers.json` next to `Accts` |
| Settings of FLHook | `EXE\FLHook.json` |
| Settings of the plugins, and character files for restarts | `EXE\config` |

Always copy all of them together. If you only restored the characters, for example, credits that somebody has moved to the bank since then would be there twice.

The best time is while the server is stopped, because then nothing changes during the copy. Keep more than one backup, and try once whether you can restore it.

`FLHook.json` has the passwords for the admin socket, so don't put your backups where others can read them.

## Updating

1. Make a [backup](#backups) of the characters.
2. Close FLWatcher, and then stop the server.
3. Start the [installer of the new version](installation.md#installing-it-on-windows), and choose the folder of the server.
4. Start FLWatcher, and look for red and yellow lines in the console of FLHook.

The installer first puts what is there into a folder such as `EXE\FLHook backup 2026-12-29`, with the date of that day:

| What | What happens to it |
| --- | --- |
| FLHook, FLWatcher and all plugins | They move into the backup, and the new ones are installed. New plugins stay off until you switch them on. |
| Plugins by others | They are only in the backup then. They have to be compiled again for the new version. |
| Settings of FLHook: HD Edition | They stay as they are, and the backup has a copy. |
| Settings of FLHook 4.0 and older | They move into the backup, because they don't fit. The server starts with the default settings. |

When the server starts, new settings are added with their default values, and those that no longer exist are removed. Before that, FLHook makes a [copy of the file](configuration.md#changing-them-with-a-text-editor) with `.old` at the end of the name.

If you use the zip file, make a backup of `EXE` yourself, and replace all files with those from the zip file. `FLHook.dll`, `FLWatcher.exe` and all plugins have to be from the same version.

### Going Back to the Old Version

1. Close FLWatcher, and then stop the server.
2. Delete `FLHook.dll`, `FLWatcher.exe` and the folder `plugins` in `EXE`, and also `FLHook.json` and the folder `config` if the backup has them.
3. Move everything from the folder of the backup into `EXE`.
