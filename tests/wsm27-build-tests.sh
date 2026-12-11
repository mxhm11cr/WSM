#!/bin/bash
set -eu

SCRIPT=${1:-"$(cd "$(dirname "$0")/../src/wsm-guest/macos27" && pwd)/wsm27-build.sh"}
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

STUB="$TMP/bin"
WORK="$TMP/WSMWork"
mkdir -p "$STUB" "$WORK/kit/v3-kit/laydown"

# Stub `id` so the root check passes when running tests unprivileged.
cat > "$STUB/id" <<'EOF'
#!/bin/sh
if [ "${1:-}" = "-u" ]; then echo 0; else /usr/bin/id "$@"; fi
EOF
chmod +x "$STUB/id"

# Test 1: collections tightens group-writable WSMWork (775 -> 755) and pre-existing kc/kcwork (755 -> 700),
# and records the non-zero exit code when make-kernel-collections.sh fails under `set -e`.
chmod 775 "$WORK"
mkdir -p "$WORK/kc" "$WORK/kcwork"
chmod 755 "$WORK/kc" "$WORK/kcwork"

cat > "$WORK/kit/v3-kit/laydown/make-kernel-collections.sh" <<'EOF'
#!/bin/bash
set -eu
out=""
work=""
while [ $# -gt 0 ]; do
    case "$1" in
        --out) out=$2; shift 2 ;;
        --work) work=$2; shift 2 ;;
        *) shift ;;
    esac
done
parent=$(dirname "$out")
for d in "$parent" "$out" "$work"; do
    mode=$(stat -c '%a' "$d" 2>/dev/null || stat -f '%Lp' "$d")
    case "$d" in
        "$parent")
            if [ $((8#$mode & 022)) -ne 0 ]; then
                echo "STOP --out: $d is writable by group or others (mode $mode)"
                exit 2
            fi ;;
        *)
            if [ "$mode" != "700" ]; then
                echo "STOP $d expected mode 700, got $mode"
                exit 3
            fi ;;
    esac
done
echo "OK permissions verified"
exit 42
EOF
chmod +x "$WORK/kit/v3-kit/laydown/make-kernel-collections.sh"

out=$(PATH="$STUB:$PATH" WSM27_WORK="$WORK" bash "$SCRIPT" collections)
case "$out" in
    *"WSM27-BUILD: STARTED collections"*) ;;
    *) echo "FAIL: expected STARTED collections, got: $out" >&2; exit 1 ;;
esac

for _ in $(seq 1 50); do
    [ -f "$WORK/wsm27/collections.exit" ] && break
    sleep 0.1
done

if [ ! -f "$WORK/wsm27/collections.exit" ]; then
    echo "FAIL: collections.exit was not written when set -e aborted do_collections" >&2
    cat "$WORK/wsm27/collections.log" >&2 || true
    exit 1
fi

rc=$(cat "$WORK/wsm27/collections.exit")
if [ "$rc" != "42" ]; then
    echo "FAIL: expected exit code 42 in collections.exit, got: $rc" >&2
    cat "$WORK/wsm27/collections.log" >&2 || true
    exit 1
fi

status_out=$(PATH="$STUB:$PATH" WSM27_WORK="$WORK" bash "$SCRIPT" status collections)
case "$status_out" in
    *"WSM27-BUILD: FAIL collections exit 42:"*"OK permissions verified"*) ;;
    *) echo "FAIL: unexpected status output: $status_out" >&2; exit 1 ;;
esac

echo "PASS: wsm27-build tightens WSMWork/kc/kcwork permissions and preserves background exit codes"
