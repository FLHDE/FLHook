#!/bin/bash
# test.sh <image>: starts servers from the image, and checks that they work. They are not in any server list, and nobody can connect to them.
set -e
image=$1
name=flhook-test-$$

fail() {
	echo "FAILED: $1"
	docker logs "$name" 2>&1 | tail -40
	exit 1
}

wait_until_ready() { # <how often the server has started in this container>
	for _ in $(seq 90); do
		if [[ "$(docker logs "$name" 2>&1 | grep -cF "The server is ready.")" = "$1" ]]; then return; fi
		if [[ "$(docker inspect -f '{{.State.Running}}' "$name")" = false ]]; then fail "The container has ended"; fi
		sleep 1
	done
	fail "The server doesn't start"
}

create() { # <more options>
	docker run -d --name "$name" --volume "$name:/data" --network "$name" --memory 1500m -e ACCEPT_EULA=yes -e PUBLIC=no "$@" "$image" > /dev/null
}

stop() {
	docker stop -t 60 "$name" > /dev/null
	docker logs "$name" 2>&1 | grep -qF "the characters are saved." || fail "The server was not closed properly"
	[[ "$(docker inspect -f '{{.State.ExitCode}}' "$name")" = 0 ]] || fail "The container has ended with an error"
	if docker logs "$name" 2>&1 | grep -E "\[(error|critical)\]"; then fail "The log has errors"; fi
}

# Asks the server for its name, like the game does for its list of servers (EnumQuery of DirectPlay 8)
ask_for_name() { # <the right name>
	docker exec -i "$name" python3 - "$1" <<-'END' || fail "The server doesn't answer the game"
		import socket, sys
		server = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
		server.settimeout(10)
		server.sendto(b"\x00\x02\x34\x12\x02", (socket.gethostname(), 2302))
		sys.exit(sys.argv[1].encode("utf-16-le") not in server.recv(2000))
	END
}

echo "Without accepting the license"
if docker run --rm "$image" > /dev/null 2>&1; then
	echo "FAILED: The server starts"
	exit 1
fi

mod=$(mktemp -d)
trap 'docker rm -f "$name" > /dev/null; docker volume rm "$name" > /dev/null; docker network rm "$name" > /dev/null; rm -r "$mod"' EXIT
docker network create --internal "$name" > /dev/null # without the internet

echo "With windows"
create -e WINDOW_PASSWORD=test1234 -e "SERVER_NAME=Test server"
wait_until_ready 1
ask_for_name "Test server"
docker exec "$name" test -s /data/config/chat.json || fail "The plugins were not loaded"
docker exec "$name" grep -q moreListServers /data/FLHook.json || fail "FLHook has no settings"
docker exec "$name" test -s /data/config/restarts/zoner.fl || fail "The characters for restarts are missing"
docker exec "$name" python3 -c 'import urllib.request; urllib.request.urlopen("http://localhost:6080/vnc.html")' || fail "The page with the windows doesn't open"
stop

echo "The same container again"
docker start "$name" > /dev/null
wait_until_ready 2
stop

echo "A new container with the same data, and without windows"
docker rm "$name" > /dev/null
create
wait_until_ready 1
ask_for_name "Test server"
stop

echo "With an empty folder for a mod"
if docker run --rm -e ACCEPT_EULA=yes --volume "$mod:/mod:ro" "$image" > /dev/null 2>&1; then
	echo "FAILED: The server starts"
	exit 1
fi

echo "A new server with a mod"
docker rm "$name" > /dev/null
docker volume rm "$name" > /dev/null
mkdir -p "$mod/Data" "$mod/EXE/plugins"
docker run --rm --entrypoint cat "$image" /server/DATA/initialworld.ini > "$mod/Data/InitialWorld.ini"
echo '{"general": {"maxGroupSize": 5}}' > "$mod/EXE/FLHook.json"
echo "The plugin of the image has to be used, and not this" > "$mod/EXE/plugins/afk.dll"
chmod -R a+rX "$mod"
create --volume "$mod:/mod:ro"
wait_until_ready 1
ask_for_name "Freelancer Server"
docker exec "$name" grep -q '"maxGroupSize": 5' /data/FLHook.json || fail "The settings of the mod were not copied"
# shellcheck disable=SC2016 # this is for the shell in the container
files=$(docker exec "$name" sh -c 'for process in $(pgrep -if "flserver\.exe"); do readlink "/proc/$process/cwd" "/proc/$process/cwd/../data/initialworld.ini" || true; done')
grep -qx /mod/Data/InitialWorld.ini <<< "$files" || fail "The server doesn't use the files of the mod, but $files"
stop

echo "The same container with a mod again"
docker start "$name" > /dev/null
wait_until_ready 2
stop
echo "Everything works"
