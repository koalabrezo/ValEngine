# What every script in this folder needs. Use: root=<folder of the project>; . "$root/mac/env.sh"
export WINEPREFIX="$root/prefix" WINEDEBUG="${WINEDEBUG:--all}" WINEESYNC=1
# Microsoft's shader compiler, in play/: Wine's built-in one does not cover all of HLSL.
export WINEDLLOVERRIDES="mshtml=;d3dcompiler_47=n"
export DOTNET_ROOT="$root/dotnet" DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
wine="$root/wine/Game Porting Toolkit.app/Contents/Resources/wine/bin/wine64"
wineserver="${wine%wine64}wineserver"
