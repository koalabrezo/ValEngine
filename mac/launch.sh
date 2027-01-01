#!/bin/zsh
# Launches ValEngine under Wine + Game Porting Toolkit. ValEngine.app runs this.
# Originally from https://github.com/20ch/Val-Macos (GPL 3.0).
root=${0:A:h:h}
. "$root/mac/env.sh"
cd "$root"
if [[ ! -f play/ValEngine.exe || ! -x $wine ]]; then
    osascript -e 'display alert "ValEngine is not installed yet" message "Run mac/install.sh in the project folder."' >/dev/null
    exit 1
fi
if ! ls valorant/.manifest/*.complete >/dev/null 2>&1; then
    osascript -e 'display alert "VALORANT files are not fully downloaded" message "Run mac/install.sh again in the project folder to resume."' >/dev/null
    exit 1
fi
mkdir -p build
"$wine" ValEngine.exe > build/last-run.log 2>&1
exec "$wineserver" -w
