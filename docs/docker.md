# A Server with Docker

The Docker image has everything that a server needs: the server of Freelancer with the 1.1 patch, FLHook with all plugins, and Wine to run them on Linux. The universe is that of the original game, so players don't need a mod, but you can also add [your own](#mods). The settings are the same as after a [normal installation](installation.md), with the same plugins switched on.

## What You Need

- A computer with an Intel or AMD processor and [Docker](https://docs.docker.com/engine/install/). Only version 29.4.2 doesn't work, because it blocks the network for 32-bit programs. The download has about 600 MB, which become up to 2.5 GB on the disk. The server needs about 500 MB of memory and about half of a processor core, even if nobody plays.
- UDP port 2302, which the firewall and the router have to let through, so that others can join over the internet.

## Starting It

1. Create a folder for the server, and in it a file `compose.yaml` with this text:

   ```yaml
   services:
     freelancer:
       image: ghcr.io/flhde/flhook:latest
       environment:
         ACCEPT_EULA: "no"
         SERVER_NAME: My Server
         SERVER_DESCRIPTION: Everybody is welcome
         WINDOW_PASSWORD: ""
       ports:
         - 2302:2302/udp
         - 127.0.0.1:6080:6080
       volumes:
         - freelancer:/data
       restart: unless-stopped
       stop_grace_period: 1m

   volumes:
     freelancer:
   ```

2. Read the license of Freelancer: `docker compose run --rm --entrypoint cat freelancer /server/EULA.RTF > EULA.rtf`. If you agree, change `ACCEPT_EULA` to `"yes"`.
3. Change the name and the description, and choose a password for the [windows](#the-windows).
4. Start the server with `docker compose up -d`. `docker compose logs -f` shows what it does. When it says `The server is ready`, players can join.

## Settings of FLServer

These go under `environment`. They replace the dialog that FLServer shows when it starts on Windows.

| Name | What it does | Default |
| --- | --- | --- |
| `ACCEPT_EULA` | `yes` means that you agree to the license of Freelancer. The server doesn't start without it. | `no` |
| `SERVER_NAME` | The name in the server list, with up to 32 characters. | `Freelancer Server` |
| `SERVER_DESCRIPTION` | The description in the server list, with up to 128 characters. | nothing |
| `SERVER_PASSWORD` | Only players who know it can join. It can have up to 16 characters. | nothing |
| `MAX_PLAYERS` | The most players at the same time, up to 128. | `16` |
| `NEW_PLAYERS` | Whether players can join who were never on this server. | `yes` |
| `PVP` | Whether players can hurt each other. | `yes` |
| `PUBLIC` | Whether the server is in the [server lists](installation.md#the-server-list) on the internet. | `yes` |
| `WINDOW_PASSWORD` | Shows the [windows](#the-windows) in the browser, with this password. | nothing |
| `TZ` | Where the server is, for the times of restarts and logs, for example `Europe/London`. | UTC |

After a change, use `docker compose up -d` again. If you leave a setting out, it stays as it was.

## The Windows

FLServer and [FLHook](window.md) have windows. If `WINDOW_PASSWORD` is set, you can open them in the browser on the computer with Docker: <http://localhost:6080/vnc.html>

![The windows of FLServer and FLHook in the browser](images/docker.png)

- The window of FLServer is behind the one of FLHook. *Show main window* in the tab *Server* brings it to the front.
- The password needs at least 6 characters. Only the first 8 count.
- Whoever has the password controls the server, and the connection is not encrypted. So with `127.0.0.1:6080:6080`, only this computer can open the page. From another computer, use a tunnel, for example `ssh -L 6080:localhost:6080 <server>`, and then open the same address.
- Without a password, there are no windows, which saves some memory. The settings are in files then, and [admins](admins.md) can use commands in the game.

Don't close the window of FLServer to stop the server. FLWatcher would start it again. Use `docker compose stop` instead.

## Files

Everything that has to survive an update is in the volume `freelancer`, which is `/data` in the container:

| What | Where |
| --- | --- |
| Characters, bans, and [everything else that players own](operating.md#backups) | `/data/players` |
| Settings of FLHook | `/data/FLHook.json` |
| Settings of the plugins | `/data/config` |
| Logs | `/data/logs` |

This copies all of it into a folder, for example as a backup: `docker compose cp freelancer:/data backup`. Stop the server before.

You can also use a folder of your computer instead of the volume, for example with `./data:/data`. It has to belong to the user 1000: `sudo chown -R 1000 data`.

## Updating

```
docker compose pull
docker compose up -d
```

This gets the newest version of FLHook, and the versions of Wine and Linux that were current when it was released. The server restarts if there is something new, so players are disconnected for a moment. Settings and characters are kept.

`latest` is always the newest version, but never a release candidate. To stay on one version, or to try a candidate, use its name instead, for example `ghcr.io/flhde/flhook:2027R1` or `ghcr.io/flhde/flhook:2027R1-rc1`.

## Mods

To use a mod, put it into a folder next to `compose.yaml`, for example `mod`, and add the last line of this to `compose.yaml`:

```yaml
    volumes:
      - freelancer:/data
      - ./mod:/mod:ro
```

Then use `docker compose up -d`, and after changes in the folder `docker compose restart`.

- The folder needs at least one of the folders `DATA`, `DLLS` and `EXE`, like Freelancer itself. Their files replace those of the original game, and all others stay. So it can be only the files that the mod changes, or a complete server. Everything else in the folder is ignored.
- If it has settings for FLHook, `EXE/FLHook.json` and the folder `EXE/config`, a new server starts with them. After that, only the [files in `/data`](#files) count.
- FLHook and its plugins are always those of the image. If the folder has other plugins in `EXE/plugins`, they are added.
- Everybody needs the right to read the files. `chmod -R a+rX mod` gives it to them.
- The server never changes anything in the folder, so it can also be a Git repository.

[Freelancer: HD Edition](https://github.com/FLHDE/freelancer-hd-edition) has not been tried like this yet. Use a [normal installation](installation.md) for it.
