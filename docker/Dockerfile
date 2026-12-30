# A server of Freelancer with FLHook, which runs in Wine. docs/docker.md tells how to use it, and "Docker Image" in docs/CONTRIBUTING.md how to build it.

ARG SERVER=ghcr.io/flhde/freelancer-server:1.1
FROM ${SERVER} AS server

# The current Visual C++ Redistributable, without its installer
FROM debian:trixie-slim AS runtime
RUN apt-get update && apt-get install -y --no-install-recommends ca-certificates cabextract curl
RUN curl --proto '=https' -fsSLo /redistributable.exe https://aka.ms/vc14/vc_redist.x86.exe \
	&& mkdir /cabinets /system32 \
	&& cabextract -q -d /cabinets /redistributable.exe \
	&& for cabinet in /cabinets/a*; do cabextract -q -d /cabinets -F '*140*.dll_x86' "$cabinet" 2>/dev/null || true; done \
	&& for name in concrt140 msvcp140 vcruntime140; do mv "/cabinets/$name.dll_x86" "/system32/$name.dll"; done

FROM debian:trixie-slim
LABEL org.opencontainers.image.source=https://github.com/FLHDE/FLHook
LABEL org.opencontainers.image.description="A server of Freelancer (2003) with FLHook: HD Edition"

RUN dpkg --add-architecture i386 \
	&& apt-get update \
	&& apt-get install -y --no-install-recommends fonts-wine novnc procps python3 tigervnc-standalone-server tigervnc-tools tini tzdata websockify wine wine32:i386 \
	&& rm -rf /var/lib/apt/lists/* \
	&& useradd --create-home --uid 1000 freelancer \
	&& install -d -o freelancer /data /server

USER freelancer
ENV WINEPREFIX=/home/freelancer/.wine WINEARCH=win32 WINEDEBUG=-all

# Wine copies all of its DLLs into its folder. Links to them save 550 MB.
RUN --mount=from=server,source=/system32,target=/mnt/server --mount=from=runtime,source=/system32,target=/mnt/runtime \
	wineboot -i && wineserver -w \
	&& cd "$WINEPREFIX/drive_c/windows/system32" \
	&& for file in *; do \
		original="/usr/lib/i386-linux-gnu/wine/i386-windows/$file"; \
		if cmp -s "$file" "$original"; then ln -sf "$original" "$file"; fi; \
	done \
	&& rm -f $(cd /mnt/server && ls) $(cd /mnt/runtime && ls) \
	&& cp /mnt/server/* /mnt/runtime/* . \
	&& for name in dplaysvr.exe dplayx dpmodemx dpnet dpnhpast dpnhupnp dpnsvr.exe dpwsockx mfc42 mfc42u msls31 riched20 concrt140 msvcp140 vcruntime140; do \
		wine reg add 'HKCU\Software\Wine\DllOverrides' /v "*$name" /d native /f || exit 1; \
	done \
	&& for name in dplayx dpnet dpnhpast dpnhupnp; do wine regsvr32 /s $name.dll || exit 1; done \
	&& wineserver -w

COPY --from=server --chown=freelancer /server /server
# The files of the release, which --build-context flhook=... names
COPY --from=flhook --chown=freelancer FLHook.dll FLWatcher.exe /server/EXE/
COPY --from=flhook --chown=freelancer plugins/*.dll /server/EXE/plugins/
# start.py copies these to /data
COPY --from=flhook --chown=freelancer config/restarts/*.fl /server/restarts/
COPY start.py /usr/local/bin/start.py

# Microsoft's list server is gone. What has to survive an update of the image is in /data.
RUN sed -i 's/^hostname = fllistserver.zone.msn.com .*/hostname = gun.fllistserver.com\r/' /server/EXE/freelancer.ini \
	&& grep -q '^hostname = gun.fllistserver.com' /server/EXE/freelancer.ini \
	&& cd /server/EXE && wine FLWatcher.exe --add-flhook && wineserver -w \
	&& ln -s /data/config /data/logs /data/FLHook.json . \
	&& sed -i 's/^\[DACOM\].*/&\nSavePath = Z:\\data\\players\r/' dacom.ini && grep -q '^SavePath' dacom.ini

VOLUME /data
EXPOSE 2302/udp 6080/tcp
HEALTHCHECK --start-period=2m CMD pgrep -if 'flserver\.exe' > /dev/null
ENTRYPOINT ["tini", "--", "python3", "-u", "/usr/local/bin/start.py"]
