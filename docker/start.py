"""Starts the server when its container starts, and closes it when the container is stopped. docs/docker.md explains the settings."""

import os
import re
import shutil
import signal
import subprocess
import sys
import threading
import time
from pathlib import Path

SERVER = Path("/server")
MOD = Path("/mod")  # only there if somebody has a mod
SERVER_WITH_MOD = Path.home() / "server"
DATA = Path("/data")
SERVER_SETTINGS = DATA / "players/Accts/MultiPlayer/FLServer.cfg"
LOGS = ("FLWatcher.log", "FLHook.log")

# What a mod can't replace: FLHook and its plugins have to be from the same version, and its settings and logs are in /data
FLHOOK = ("exe/flhook.dll", "exe/flwatcher.exe", "exe/plugins/")
SETTINGS = ("exe/flhook.json", "exe/config/")
LINKS = ("FLHook.json", "config", "logs")

# FLServer saves its dialog "Server Configuration" in a file of 369 bytes: the variable, the place in the file, and the characters that fit
TEXTS = (("SERVER_NAME", 4, 32), ("SERVER_DESCRIPTION", 70, 128), ("SERVER_PASSWORD", 328, 16))
SWITCHES = (("NEW_PLAYERS", 362), ("PUBLIC", 363), ("PVP", 368))
MAX_PLAYERS = 364


def fail(text):
    """Ends the container with a reason."""
    sys.exit(f"The server can't start: {text}")


def read_switch(name, value):
    """Reads a variable that is yes or no."""
    if value.lower() in ("yes", "true", "1", "on"):
        return True
    if value.lower() in ("no", "false", "0", "off"):
        return False
    return fail(f"{name} has to be yes or no, and not {value}.")


def find_files(folder):
    """Finds the files in DATA, DLLS and EXE, by their place in lowercase letters. Windows doesn't distinguish between DATA and Data, but Linux does."""
    def give_up(error):
        fail(f"it can't read {error.filename}. Everybody needs the right to read the files of the mod: chmod -R a+rX <folder>")

    files = {}
    for parent, folders, names in os.walk(folder, onerror=give_up):
        if parent == str(folder):
            folders[:] = [name for name in folders if name.lower() in ("data", "dlls", "exe")]
            continue
        for name in names:
            file = Path(parent, name)
            files[file.relative_to(folder).as_posix().lower()] = file
    return files


def add_mod(mod):
    """Puts the server and a mod together in a new folder, so that both stay as they are. Files of the mod replace those of the server."""
    server = find_files(SERVER)
    files = server | {place: file for place, file in mod.items() if not (place in server and place.startswith(FLHOOK))}
    shutil.rmtree(SERVER_WITH_MOD, ignore_errors=True)
    for place, file in files.items():
        if place.startswith((*SETTINGS, "exe/logs/")):
            continue
        target = SERVER_WITH_MOD / place
        target.parent.mkdir(parents=True, exist_ok=True)
        if place.startswith("exe/"):  # FLHook also writes there
            shutil.copyfile(file, target)
        else:
            target.symlink_to(file)
    for name in LINKS:
        (SERVER_WITH_MOD / "exe" / name).symlink_to(DATA / name)
    print(f"The mod has {len(mod)} files, and {len(mod.keys() & server.keys())} of them are also in the original game.")
    return SERVER_WITH_MOD / "exe"


def change_ini(file, pattern, new):
    """Changes a file of the game: replaces all lines that fit to the pattern. Returns whether there was one."""
    text, count = re.subn(rb"^[ \t]*" + pattern + rb".*\n", lambda _: new, file.read_bytes(), flags=re.IGNORECASE | re.MULTILINE)
    file.write_bytes(text)
    return count > 0


def prepare_server(mod):
    """Prepares the files of the game, and returns the folder EXE."""
    game = add_mod(mod) if mod else SERVER / "EXE"
    # Microsoft's list server is gone
    change_ini(game / "freelancer.ini", rb"hostname\s*=\s*fllistserver\.zone\.msn\.com", b"hostname = gun.fllistserver.com\r\n")
    # FLHook reads from here where the characters are
    change_ini(game / "dacom.ini", rb"SavePath\s*=", b"")
    if not change_ini(game / "dacom.ini", rb"\[DACOM\]", b"[DACOM]\r\nSavePath = Z:\\data\\players\r\n"):
        fail("dacom.ini has no section [DACOM].")
    return game


def prepare_folders(mod):
    """Creates what is missing in /data. FLHook adds its own settings to the file."""
    try:
        for folder in ("config", "logs", "players/Accts/MultiPlayer"):
            (DATA / folder).mkdir(parents=True, exist_ok=True)
        settings = DATA / "FLHook.json"
        if not settings.exists():  # a new server starts with the settings of the mod, if it has any
            for place, file in mod.items():
                if place.startswith(SETTINGS):
                    target = settings if place == SETTINGS[0] else DATA / place.removeprefix("exe/")
                    target.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copyfile(file, target)
        if not (DATA / "config/restarts").exists():
            shutil.copytree("/server/restarts", DATA / "config/restarts")
        if not settings.exists():
            settings.write_text("{}\n")
        for file in (settings, SERVER_SETTINGS):
            if file.exists() and not os.access(file, os.W_OK):
                raise PermissionError(f"{file} is read-only")
    except OSError as error:
        fail(f"it can't write to /data ({error}). If that is a folder of yours, it has to belong to the user 1000: sudo chown -R 1000 <folder>")


def write_server_settings():
    """Changes the settings of FLServer. Those without a variable stay as they are, or as they are in the dialog for a new server."""
    if SERVER_SETTINGS.exists() and SERVER_SETTINGS.stat().st_size == 369:
        file = bytearray(SERVER_SETTINGS.read_bytes())
    else:
        file = bytearray(369)
        file[0] = 3
        file[4:4 + 34] = "Freelancer Server".encode("utf-16-le")
        file[MAX_PLAYERS] = 16
        for _, place in SWITCHES:
            file[place] = 1

    for name, place, length in TEXTS:
        if (value := os.environ.get(name)) is not None:
            text = value.encode("utf-16-le")
            if len(text) > length * 2:
                fail(f"{name} can have {length} characters at most.")
            file[place:place + length * 2 + 2] = text.ljust(length * 2 + 2, b"\0")

    for name, place in SWITCHES:
        if value := os.environ.get(name):
            file[place] = read_switch(name, value)

    if value := os.environ.get("MAX_PLAYERS"):
        if not value.isdecimal() or not 1 <= int(value) <= 128:
            fail(f"MAX_PLAYERS has to be a number from 1 to 128, and not {value}.")
        file[MAX_PLAYERS] = int(value)

    SERVER_SETTINGS.write_bytes(file)


def change_registry(has_screen):
    """Tells FLServer that the license is accepted, and Wine whether there is a screen."""
    changes = Path.home() / "changes.reg"
    changes.write_text(
        "REGEDIT4\n\n"
        "[HKEY_CURRENT_USER\\Software\\Microsoft\\Microsoft Games\\Freelancer\\1.0]\n"
        '"FIRSTRUN"=dword:00000001\n\n'
        "[HKEY_CURRENT_USER\\Software\\Wine\\Drivers]\n"
        f'"Graphics"="{"x11" if has_screen else "null"}"\n'
    )
    subprocess.run(["wine", "reg", "import", str(changes)], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    # Programs only notice a different screen after everything of Wine has ended
    subprocess.run(["wineserver", "-k"], check=False)
    subprocess.run(["wineserver", "-w"], check=False)


def open_screen(password):
    """Creates a screen that can be opened in the browser. Anybody with the password controls the server there."""
    if len(password) < 6:
        fail("WINDOW_PASSWORD needs at least 6 characters. Only the first 8 count.")
    file = Path.home() / "password"
    file.write_bytes(subprocess.run(["tigervncpasswd", "-f"], input=password.encode(), stdout=subprocess.PIPE, check=True).stdout)
    file.chmod(0o600)

    # A container that was stopped still has these. The new screen would think that the old one is still open.
    connection = Path("/tmp/.X11-unix/X1")
    for left in (Path("/tmp/.X1-lock"), connection):
        left.unlink(missing_ok=True)

    quiet = {"stdout": subprocess.DEVNULL, "stderr": subprocess.DEVNULL}
    subprocess.Popen(["Xtigervnc", ":1", "-geometry", "1280x800", "-depth", "24", "-localhost", "-SecurityTypes", "VncAuth", "-PasswordFile", str(file)], **quiet)
    subprocess.Popen(["websockify", "--web", "/usr/share/novnc", "6080", "localhost:5901"], **quiet)
    os.environ["DISPLAY"] = ":1"
    for _ in range(100):
        if connection.exists():
            return
        time.sleep(0.1)
    fail("the screen for the browser doesn't open.")


def follow(log):
    """Shows new lines of a log, so that "docker logs" has them."""
    place = log.stat().st_size if log.exists() else 0
    while True:
        if log.exists():
            with log.open(encoding="utf-8", errors="replace") as file:
                file.seek(place)
                for line in file:
                    print(line.rstrip())
                place = file.tell()
        time.sleep(1)


def is_running():
    """Finds out whether FLServer runs."""
    return subprocess.run(["pgrep", "-if", r"flserver\.exe"], stdout=subprocess.DEVNULL, check=False).returncode == 0


def stop(watcher):
    """Closes the server like the X of its window does. FLServer saves the characters then. FLWatcher would start it again, so that has to end first."""
    log = DATA / "logs/FLWatcher.log"
    is_ready = log.exists() and log.read_text(errors="replace").rstrip().endswith("The server is ready.")
    watcher.kill()
    subprocess.run(["pkill", "-9", "-if", r"flwatcher\.exe"], check=False)
    if not is_ready:  # it hangs if it is closed while it starts, but nobody could join yet
        print("The server was not ready yet, so there is nothing to save.")
        os._exit(0)

    while is_running():  # Docker ends the container if this takes too long
        subprocess.run(["wine", "taskkill", "/IM", "FLServer.exe"], check=False, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        time.sleep(1)
    time.sleep(1.5)  # for the last lines of the logs
    print("The server is closed, and the characters are saved.")
    os._exit(0)


def main():
    """Starts the server, and waits until the container is stopped."""
    if not read_switch("ACCEPT_EULA", os.environ.get("ACCEPT_EULA") or "no"):
        fail("you first have to accept the license of Freelancer. It is in /server/EULA.RTF. If you agree, set ACCEPT_EULA to yes.")
    mod = find_files(MOD) if MOD.exists() else {}
    if MOD.exists() and not mod:
        fail("there is no mod in /mod. It needs at least one of the folders DATA, DLLS and EXE, like Freelancer itself.")
    if any(not os.access(file, os.R_OK) for file in mod.values()):
        fail("it can't read all files of the mod. Everybody needs the right to read them: chmod -R a+rX <folder>")
    prepare_folders(mod)
    write_server_settings()
    game = prepare_server(mod)

    password = os.environ.pop("WINDOW_PASSWORD", "")
    if password:
        open_screen(password)
    change_registry(has_screen=bool(password))

    for name in LOGS:
        threading.Thread(target=follow, args=[DATA / "logs" / name], daemon=True).start()

    command = ["wine", "FLWatcher.exe"]
    if password:  # without a window manager, the desktop of Wine is what makes it possible to move the windows
        command = ["wine", "explorer", "/desktop=FLHook,1280x800", *command[1:]]
    watcher = subprocess.Popen(command, cwd=game, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    signal.signal(signal.SIGTERM, lambda *_: stop(watcher))
    signal.signal(signal.SIGINT, lambda *_: stop(watcher))
    watcher.wait()
    fail("FLWatcher has ended. The reason is in /data/logs/FLWatcher.log.")


if __name__ == "__main__":
    main()
