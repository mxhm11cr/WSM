#!/bin/sh
# WSM first-login watchdog for macOS 27 (started at boot by com.wsm.firstlogin as root).
# Under Liberator's ARM->x86 translator the first-login work is very slow: end an IndexSettings or
# UserAccountUpdater that has been stuck for over 4 minutes, so loginwindow goes on to Finder and Dock.
i=0
old() { case "$1" in *:*:*|[4-9]:*|[1-9][0-9]:*) return 0 ;; esac; return 1; }   # etime over 4 minutes
while [ $i -lt 360 ]; do
    if pgrep -x Finder >/dev/null 2>&1 && pgrep -x Dock >/dev/null 2>&1 && [ "$(stat -f %Su /dev/console)" = wsm ]; then break; fi
    for pid in $(pgrep -f SettingsUAUPlugin.bundle/Contents/Resources/IndexSettings) $(pgrep -x UserAccountUpdater); do
        et=$(ps -o etime= -p "$pid" | tr -d ' ')
        old "$et" && { echo "$(date) killing $pid ($et)"; kill "$pid"; }
    done
    i=$((i + 1)); sleep 5
done
# On the Metal path the panel can stay off after boot (reims-vgpu shows black while the display is
# powered down, and the GPU wrangler's wake doesn't relight it): cycle display sleep once.
sleep 20; pmset displaysleepnow; sleep 5; caffeinate -u -t 3
echo "$(date) desktop up or gave up (i=$i); display cycled"
