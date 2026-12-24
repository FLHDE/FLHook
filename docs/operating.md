# Operating a Server

## Stopping the Server

Use **Shut down** in the tab [Server](window.md#server) of the window, or this command:

```
.shutdown 15
```

The players are warned now, and again 10, 5, 2 and 1 minutes and 30 and 10 seconds before the end. Then all characters are saved, the players are disconnected, and the server ends. Without a number this happens at once. `.cancelshutdown` stops the countdown.

Don't end the process in the task manager. What players have done since the last save would be lost.

## Daily Restarts

FLServer gets slower and less reliable if it runs for a long time, so most servers restart once a day. Add the times under *Settings* > *FLHook* > *Daily restarts*. They are in the time zone of the computer.

Players are warned like with `.shutdown`, by default from 10 minutes before. They can also ask with `/nextrestart`. `.cancelshutdown` skips a restart that has already been announced.

**FLHook can only stop the server, not start it again.** You need one of the ways below for that.

## Starting the Server Again

Something has to start the server again after a restart or a crash.

### DS Process Manager

[DS Process Manager](https://github.com/TheStarport/DS-Process-Manager/) (DSPM) is a program that watches FLServer. If the server isn't running, it starts it. If the server no longer answers, uses too much memory or is too slow, it restarts it.

1. Set a password for the [admin socket](admin-socket.md#switching-it-on), and switch it on. DSPM runs on the same computer, so use `127.0.0.1` as the address.
2. Start `DSProcessManager.exe` and press **Settings**.
3. Choose `FLServer.exe`, and enter the port and the password. The normal port is 1919. If you tick the option for Unicode, use 1920.
4. Look at the log. It has to say `Server is running: connected to flhook` after a while.

If DSPM can't connect, it restarts the server every 15 minutes. So if your server does that, check the port and the password.

DSPM has daily restarts of its own. Use those or the ones of FLHook, but not both. It can also run commands every day, for example for a [backup](#backups).

### A Script

If you only want the server to start again whenever it ends, a file such as `start.bat` in `EXE` is enough on Windows:

```bat
:start
start /wait FLServer.exe
timeout /t 10
goto start
```

This doesn't help if the server is still running but no longer answers.

### Linux

DSPM also works in Wine, with Wine Mono instead of .NET. Install it in the same Wine prefix as the server.

If it doesn't start and says `Window class name is not valid`, that is because of the `riched30` that FLServer needs. These commands let only DSPM use the one of Wine:

```sh
for dll in riched20 riched32 msftedit; do
  wine reg add 'HKCU\Software\Wine\AppDefaults\DSProcessManager.exe\DllOverrides' /v "*$dll" /t REG_SZ /d builtin /f
done
```

Don't use the variable `WINEDLLOVERRIDES` for this. FLServer would get it as well when DSPM starts it.

To start all of this with the computer, use a service of systemd. Here is an example for DSPM:

```ini
[Unit]
Description=Freelancer server
After=network-online.target

[Service]
User=freelancer
Environment=WINEPREFIX=/home/freelancer/.wine
Environment=DISPLAY=:1
WorkingDirectory=/home/freelancer/dspm
ExecStart=/usr/bin/wine DSProcessManager.exe
Restart=always
RestartSec=15
KillMode=process

[Install]
WantedBy=multi-user.target
```

- `DISPLAY` has to be a display that exists before the service starts, for example one of Xvfb or VNC. A display of remote desktop only exists after somebody has logged in.
- With `KillMode=process`, stopping the service only ends DSPM. Otherwise systemd would also kill FLServer, without saving the characters.
- To run FLServer without DSPM, start `FLServer.exe` in its `EXE` folder instead, and leave out `KillMode`. Use `.shutdown` instead of stopping the service, for the same reason.

## Backups

Everything that players own is in the folder `My Games\Freelancer`, in the documents of the user who runs the server. If there is a `SavePath` in `EXE\dacom.ini`, it is that folder instead.

| What | Where |
| --- | --- |
| Characters, bans, rights of admins | The folder `Accts` |
| Banks | `banks.sqlite` next to `Accts` |
| Depots | `depot.sqlite` next to `Accts` |
| Hangars | `hangar.sqlite` next to `Accts` |
| Mails that wait for players | `mail.sqlite` next to `Accts` |
| Progress of event missions | `EventMissions.json` next to `Accts` |
| Settings of FLHook | `EXE\FLHook.json` |
| Settings of the plugins, and character files for restarts | `EXE\config` |

Always copy all of them together. If you only restored the characters, for example, credits that somebody has moved to the bank since then would be there twice.

The best time is while the server is stopped, because then nothing changes during the copy. Keep more than one backup, and try once whether you can restore it.

`FLHook.json` has the passwords for the admin socket, so don't put your backups where others can read them.

## Updating

1. Make a backup.
2. Stop the server. If DSPM or a service would start it again, stop that first.
3. Replace `FLHook.dll` and the plugins that you use. They have to be from the same version, because plugins of another one may not work.
4. Start the server, and look for red lines in the console.

Settings files stay as they are. New settings are added with their default values, and those that no longer exist are removed.
