#!/usr/bin/env bash
# Copy the cross-built program and its unit to a board over SSH and restart the service.
#   TARGET_HOST=<host> TARGET_USER=<user> scripts/deploy.sh
#   DRY_RUN=1 ... prints the commands without contacting anything.
# Assumes the default install prefix (/usr/local) used to configure the unit file, and a user
# who may use sudo on the board. Credentials come from your SSH configuration, never from here.
set -euo pipefail

: "${TARGET_HOST:?set TARGET_HOST to the board, for example board.example.com}"
: "${TARGET_USER:?set TARGET_USER to your login on the board}"
name='{{project_slug}}'
binary=${BINARY:-build/cross-aarch64/$name}
unit=${UNIT:-build/cross-aarch64/$name.service}
dest="$TARGET_USER@$TARGET_HOST"
stage=".deploy-$name" # relative to the remote home directory

for file in "$binary" "$unit"; do
    if [[ ! -f $file ]]; then
        echo "deploy: $file not found; build first (make cross)" >&2
        exit 1
    fi
done

run() {
    printf '+'
    printf ' %q' "$@"
    printf '\n'
    if [[ ${DRY_RUN:-0} != 1 ]]; then
        "$@"
    fi
}

run ssh "$dest" "mkdir -p $stage"
run scp "$binary" "$dest:$stage/$name"
run scp "$unit" "$dest:$stage/$name.service"
# -t gives sudo a terminal to ask for a password on.
run ssh -t "$dest" "sudo install -m 0755 $stage/$name /usr/local/bin/$name &&
    sudo install -m 0644 $stage/$name.service /etc/systemd/system/$name.service &&
    sudo systemctl daemon-reload && sudo systemctl enable $name.service &&
    sudo systemctl restart $name.service"
