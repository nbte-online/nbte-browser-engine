#!/bin/sh
# run.sh FILE [ARGS] - upload a QNX executable into the emulator guest under a new name (QNX caches exe images) and run it.
set -eu
SSH="${EMU_SSH:?set EMU_SSH to a script that runs its argument in the emulator guest shell}"
F=$1; shift
N=$(basename "$F")-$(shasum -a 256 "$F" | cut -c1-8)
sh "$SSH" "mkdir -p /var/opt/qtwk"
sh "$SSH" "ls /var/opt/qtwk/$N >/dev/null 2>&1" || { sh "$SSH" "cat > /var/opt/qtwk/$N.part" < "$F"; sh "$SSH" "chmod 755 /var/opt/qtwk/$N.part && mv /var/opt/qtwk/$N.part /var/opt/qtwk/$N"; }
sh "$SSH" "cd /var/opt/qtwk && ${PROBE_ENV:-} ./$N $*; echo exit=\$?"
