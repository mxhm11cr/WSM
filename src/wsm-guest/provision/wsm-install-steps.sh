#!/bin/sh
# Sourced by WSM's setup in the macOS installer's Recovery Terminal (bash 3.2, root), from a
# read-only FAT stick ("WSMSETUP") that setup attaches next to the installer. Typing these steps
# over QEMU's USB keyboard (hundreds of characters each) dropped and repeated keys and broke
# their quoting (#4, #7); with the stick only a short line is typed:
#   ( . "$(ls /Volumes/*/wsm-install-steps.sh | head -1)" && wsm_prep_disk ) && G || R
# Each function's exit status is the step's verdict. Keep them identical to the typed fallbacks
# in provisioner.cpp (step_install), which still run when the stick isn't visible.

G(){ printf '\033[42m'; printf '\033[2J\033[3J\033[H'; i=0; while [ $i -lt 40 ]; do printf '%130s\n' ''; i=$((i+1)); done; printf '\033[0m'; }
R(){ printf '\033[41m'; printf '\033[2J\033[3J\033[H'; i=0; while [ $i -lt 40 ]; do printf '%130s\n' ''; i=$((i+1)); done; printf '\033[0m'; }

# The system disk is the internal physical disk that holds neither OpenCore nor the installer.
# If it already carries "Macintosh HD" with the Install app (an interrupted earlier run), keep it.
wsm_prep_disk() {
    if [ -d '/Volumes/Macintosh HD/Applications' ] || [ -d /Volumes/MacintoshHD/Applications ]; then return 0; fi
    T=
    for d in $(diskutil list internal physical | grep '^/dev/disk' | cut -d' ' -f1); do
        diskutil list $d | grep -qE 'OPENCORE|Installer|RECOVERY' || T=$d
    done
    [ -n "$T" ] && diskutil eraseDisk APFS 'Macintosh HD' GPT $T
}

# V = the prepared volume, only if it is mounted and writable.
wsm_pick_target() {
    V=
    for c in '/Volumes/Macintosh HD' /Volumes/MacintoshHD; do
        diskutil info "$c" 2>/dev/null | grep -qE '(Volume Read-Only|Read-Only Volume): *No' && V=$c
    done
    [ -n "$V" ]
}

wsm_copy_installer() {
    wsm_pick_target || return 1
    A=$(ls -d "$V"/Applications/Install\ macOS*.app 2>/dev/null | head -1)
    if [ -z "$A" ]; then
        L="${V}Applications"; mkdir -p "$V/Applications"; ln -sfn "$V/Applications" "$L"
        CM_BUILD=CM_BUILD installer -pkg /Volumes/Installer/InstallAssistant.pkg -target "$V"; rm -f "$L"
        A=$(ls -d "$V"/Applications/Install\ macOS*.app | head -1)
    fi
    [ -f "$A/Contents/SharedSupport/SharedSupport.dmg" ] || {
        mkdir -p "$A/Contents/SharedSupport"
        cp /Volumes/Installer/InstallAssistant.pkg "$A/Contents/SharedSupport/SharedSupport.dmg"
    }
    chmod -R 755 "$A" && [ -x "$A/Contents/Resources/startosinstall" ]
}

# License acceptance was given by the user in WSM's setup wizard before setup could start.
wsm_start_install() {
    wsm_pick_target || return 1
    A=$(ls -d "$V"/Applications/Install\ macOS*.app | head -1) &&
        "$A/Contents/Resources/startosinstall" --agreetolicense --volume "$V"
}
