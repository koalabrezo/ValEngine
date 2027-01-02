#!/bin/bash
# Puts ValEngine for Mac in ~/Games/ValEngine and its icon in Applications. Run again with a newer version, it updates the game and keeps the rest.
#   ./install.sh [folder]
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd); to=${1:-$HOME/Games/ValEngine}
[ "$(uname -m)" = arm64 ] || { echo "ValEngine for Mac needs Apple silicon" >&2; exit 1; }
[ "$(sw_vers -productVersion | cut -d. -f1)" -ge 14 ] || { echo "ValEngine for Mac needs macOS 14 or newer" >&2; exit 1; }
[ -x "$here/play/ValEngine" ] && [ -x "$here/extractor/extractor" ] || { echo "Run the install.sh of a release, not the one of the code" >&2; exit 1; }
mkdir -p "$to"; to=$(cd "$to" && pwd)
if pgrep -f "^$to/play/ValEngine" >/dev/null; then echo "Close ValEngine first" >&2; exit 1; fi
mkdir -p "$to/play" "$to/local"
cp "$here/play/"* "$to/play/"
rm -rf "$to/extractor.new"; cp -R "$here/extractor" "$to/extractor.new"
rm -rf "$to/extractor"; mv "$to/extractor.new" "$to/extractor"
cp -R "$here/licenses" "$here/LICENSE" "$here/THIRD_PARTY.md" "$to/"
if [ ! -e "$to/.env" ]; then
  cp "$here/.env.example" "$to/.env"
  # the files of VALORANT of Val-Macos serve here too. The key is for each one to write.
  other=$HOME/Games/Val-Macos
  if [ -d "$other/valorant/ShooterGame/Content/Paks" ]; then
    sed -i '' -e "s|^VAL_MAPPINGS=.*|VAL_MAPPINGS=$other/local/valorant.usmap|" \
      -e "s|^#VAL_PAKS=.*|VAL_PAKS=$other/valorant/ShooterGame/Content/Paks|" "$to/.env"
    echo "Found the files of VALORANT of Val-Macos: they will be used"
  fi
fi

apps=${APPS:-/Applications}; [ -w "$apps" ] || { apps=$HOME/Applications; mkdir -p "$apps"; }
app=$apps/ValEngine.app; icons=$(mktemp -d)/icon.iconset
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources" "$icons"
for s in 16 32 128 256; do
  sips -z $s $s "$here/logo.png" --out "$icons/icon_${s}x$s.png" >/dev/null
  sips -z $((s * 2)) $((s * 2)) "$here/logo.png" --out "$icons/icon_${s}x$s@2x.png" >/dev/null
done
iconutil -c icns "$icons" -o "$app/Contents/Resources/icon.icns"
version=$(cat "$here/play/version.txt")
cat > "$app/Contents/Info.plist" <<P
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>ValEngine</string><key>CFBundleIdentifier</key><string>io.github.valengine-mac</string>
<key>CFBundleName</key><string>ValEngine</string><key>CFBundleIconFile</key><string>icon</string><key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>$version</string><key>CFBundleVersion</key><string>$version</string>
<key>NSHighResolutionCapable</key><true/><key>LSMinimumSystemVersion</key><string>14.0</string></dict></plist>
P
{
  echo '#!/bin/zsh'
  printf 'G=%q\n' "$to"
  echo 'export DXMT_LOG_LEVEL=error VKD3D_DEBUG=none'
  echo 'cd "$G"; exec "$G/play/ValEngine" "$@" > "$G/last-run.log" 2>&1'
} > "$app/Contents/MacOS/ValEngine"
chmod +x "$app/Contents/MacOS/ValEngine"; touch "$app"
echo "ValEngine $version is in $app"
grep -qE '^VAL_AES_KEY=.+' "$to/.env" || echo "Before the first time, fill in $to/.env (see docs/MAC.md)"
