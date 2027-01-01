#!/bin/zsh
# Started by play/extractor/extractor.exe (mac/bridge.cpp): runs the native arm64 extractor and writes its exit code to build/run/<id>.
# Originally from https://github.com/20ch/Val-Macos (GPL 3.0).
root=${0:A:h:h}
id=$1; shift
run="$root/build/run"
mkdir -p "$run"
export DOTNET_ROOT="$root/dotnet" VAL_PAKS="$root/valorant/ShooterGame/Content/Paks"
arch -arm64 "$root/build/extractor/extractor" "$@" &
reader=$!
# Stop the native extractor if the Wine bridge stops updating its heartbeat (game closed or cancelled).
# Allow five consecutive unchanged checks so brief sleep/wake does not kill an active extraction.
(
    last= still=0
    while sleep 2 && kill -0 $reader 2>/dev/null; do
        now=$(cat "$run/$id.alive" 2>/dev/null)
        if [[ $now == $last ]]; then (( ++still )); else still=0; fi
        last=$now
        (( still < 5 )) && continue
        kill $reader; rm -f "$run/$id.alive"
        break
    done
) >/dev/null 2>&1 &
wait $reader
print $? > "$run/.$id" && mv "$run/.$id" "$run/$id"
