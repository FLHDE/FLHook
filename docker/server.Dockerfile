# The server of Freelancer with the 1.1 patch, and the old parts of Windows that it needs. Nothing in here ever changes, so it is only built once, by hand.
# FLHook is not part of it, see Dockerfile. "Docker Image" in docs/CONTRIBUTING.md tells how to build it.

FROM debian:trixie-slim AS windows
RUN dpkg --add-architecture i386 \
	&& apt-get update \
	&& apt-get install -y --no-install-recommends ca-certificates cabextract curl unzip wine wine32:i386 xauth xvfb
ADD https://raw.githubusercontent.com/Winetricks/winetricks/20260125/src/winetricks /usr/local/bin/winetricks

ENV WINEPREFIX=/wine WINEARCH=win32 WINEDEBUG=-all
# Microsoft doesn't offer this file anymore, and the archive that winetricks uses instead takes an hour. Winetricks checks its hash too.
RUN mkdir -p ~/.cache/winetricks/directx9 \
	&& cd ~/.cache/winetricks/directx9 \
	&& curl --proto '=https' -fsSLO https://files.holarse-linuxgaming.de/mirrors/microsoft/directx_feb2010_redist.exe \
	&& echo "f6d191e89a963d7cca34f169d30f49eab99c1ed3bb92da73ec43617caaa1e93f  directx_feb2010_redist.exe" | sha256sum -c
RUN xvfb-run -a sh /usr/local/bin/winetricks -q directplay mfc42 riched30 \
	&& mkdir /system32 \
	&& cd /wine/drive_c/windows/system32 \
	&& cp dplaysvr.exe dplayx.dll dpmodemx.dll dpnet.dll dpnhpast.dll dpnhupnp.dll dpnsvr.exe dpwsockx.dll mfc42.dll mfc42u.dll msls31.dll riched20.dll /system32

FROM scratch
# Connects the image with the repository, so that its workflow can use it, even if the image is private
LABEL org.opencontainers.image.source=https://github.com/FLHDE/FLHook
LABEL org.opencontainers.image.description="The server of Freelancer (2003) with the 1.1 patch, for the image flhook"
COPY --from=windows /system32 /system32
# The folder of the server, which --build-context game=... names. The game itself (Freelancer.exe) isn't needed, and neither are its programs for errors.
COPY --from=game --exclude=EXE/Freelancer.exe --exclude=EXE/dw15.exe --exclude=EXE/1033 / /server
