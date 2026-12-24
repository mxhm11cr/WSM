#!/bin/bash
# No developer-specific drive paths in the PowerShell scripts (#189): they find the WSM
# root from their own location, or from $env:WSM_ROOT, so they run from any folder and
# drive. provision-guest.ps1 assumed the original developer's F: drive, which also broke
# wsmd's "deploy guest agent" action on every other PC.
set -euo pipefail
root=$1
fail=0
for script in "$root"/scripts/*.ps1; do
    # Comment lines may show an example path; code may not use one.
    if grep -v '^[[:space:]]*#' "$script" | grep -q 'F:\\WSM'; then
        echo "FAIL $script hard-codes F:\\WSM"
        fail=1
    fi
    if ! grep -q 'WSM_ROOT' "$script"; then
        echo "FAIL $script does not honour \$env:WSM_ROOT"
        fail=1
    fi
done
# The guest-agent files provision-guest.ps1 copies must exist under the root it derives.
for f in src/wsm-guest-agent/wsm_guest_agent.m \
         src/wsm-guest-agent/com.wsm.guestagent.plist \
         src/wsm-guest-agent/install-in-guest.sh; do
    if [ ! -f "$root/$f" ]; then
        echo "FAIL $f missing"
        fail=1
    fi
done
[ "$fail" -eq 0 ] && echo "portable paths: all checks passed"
exit "$fail"
