#!/usr/bin/env bash
# Files is moved onto two drives made for it: one too small, and one pulled
# out halfway. Both are held in memory in a namespace of their own, so the
# machine's drives and mounts are never touched.
set -euo pipefail

test_binary="$1"
if ! unshare --user --map-root-user --mount true 2>/dev/null; then
    echo "SKIP: this machine allows no mounts of its own to a test" >&2
    exit 77
fi
work="$(mktemp -d "${TMPDIR:-/tmp}/tettegouche-drives.XXXXXX")"
trap 'rm -rf -- "${work}"' EXIT
mkdir -p "${work}/small" "${work}/beside" "${work}/pulled" "${work}/home" "${work}/runtime"
chmod 700 "${work}/runtime"

TETTE_SMALL_DRIVE="${work}/small" TETTE_PULLED_DRIVE="${work}/pulled" TETTE_PULLED_BESIDE="${work}/beside" \
HOME="${work}/home" XDG_RUNTIME_DIR="${work}/runtime" QT_QPA_PLATFORM=offscreen LANG=en_US.UTF-8 \
unshare --user --map-root-user --mount bash -euo pipefail -c '
    mount -t tmpfs -o size=4m tmpfs "$TETTE_SMALL_DRIVE"
    for replacing in "" 1; do
        # Each run ends with this one pulled out.
        mkdir -p "$TETTE_PULLED_DRIVE"
        mount -t tmpfs -o size=600m tmpfs "$TETTE_PULLED_BESIDE"
        mount --bind "$TETTE_PULLED_BESIDE" "$TETTE_PULLED_DRIVE"
        env ${replacing:+TETTE_PULL_REPLACING=1} dbus-run-session --config-file="$2" -- "$1" smallDrives
        umount "$TETTE_PULLED_BESIDE"
    done
' drives "${test_binary}" "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/panel-test-bus.conf"
