#!/bin/zsh
# Installs or updates ValEngine on Apple silicon Macs using Wine + Game Porting Toolkit and a native arm64 extractor.
# Resumable: already-completed steps are skipped when run again.
#   mac/install.sh              all steps
#   mac/install.sh game app     selected steps: tools wine programs extractor settings game app
# Nothing is written outside this folder, except /Applications/ValEngine.app.
# Originally adapted from https://github.com/20ch/Val-Macos (GPL 3.0).
set -e -u -o pipefail
root=${0:A:h:h}
repo=koalabrezo/ValEngine
. "$root/mac/env.sh"
cd "$root"
mkdir -p build local

say() { print -P "%B%F{1}▸%f $1%b" }
die() { print -P "%F{1}$1%f" >&2; exit 1 }
fetch() { # <url> <file> <SHA-512>
    curl -fL --progress-bar -o "$2" "$1"
    [[ $(shasum -a 512 "$2" | cut -d' ' -f1) == $3 ]] || { rm -f "$2"; die "$1 did not match expected SHA-512." }
}

step_tools() {
    [[ $(uname -m) == arm64 ]] || die "A Mac with Apple silicon is needed."
    arch -x86_64 /usr/bin/true 2>/dev/null || die "Rosetta is missing: softwareupdate --install-rosetta"
    xcode-select -p >/dev/null 2>&1 || die "Command Line Tools are missing: xcode-select --install"
    [[ -f /opt/homebrew/lib/libzstd.dylib || -f /usr/local/lib/libzstd.dylib ]] || die "zstd is missing: brew install zstd"
    command -v gh >/dev/null || die "GitHub CLI is missing: brew install gh && gh auth login"
    git config core.hooksPath tools/hooks
}

step_wine() {
    if [[ ! -x $wine ]]; then
        say "Wine and Game Porting Toolkit"
        fetch https://github.com/Gcenx/game-porting-toolkit/releases/download/Game-Porting-Toolkit-3.0-3/game-porting-toolkit-3.0-3.tar.xz build/wine.tar.xz \
            c99ee45d9d4bb9cbfcac32b0e743c490b92327c90c9c9d2aada638d0dfeb70e5b080fa8e63e1c828e83913740afdfe622cd518d6f443ee2501da3312e32453c2
        mkdir -p wine && tar -xf build/wine.tar.xz -C wine && rm build/wine.tar.xz
        xattr -dr com.apple.quarantine wine 2>/dev/null || true
    fi
    if [[ ! -f prefix/system.reg ]]; then
        say "Initializing Wine prefix"
        WINEDLLOVERRIDES="mscoree,mshtml=" "$wine" wineboot -i >/dev/null 2>&1
        "$wine" winecfg -v win10 >/dev/null 2>&1
        "$wineserver" -w
    fi
    local fonts=prefix/drive_c/windows/Fonts from=/System/Library/Fonts/Supplemental pair
    mkdir -p $fonts
    for pair in Arial:arial Arial:segoeui Impact:impact "Arial Unicode:seguisym"; do
        [[ -f $fonts/${pair#*:}.ttf ]] || cp "$from/${pair%:*}.ttf" $fonts/${pair#*:}.ttf
    done
}

step_programs() {
    local last=$(gh release view --repo $repo --json tagName -q .tagName) || die "No release found for $repo."
    local ver=${last#v}
    local zip="ValEngine-$ver-windows-x64.zip"
    if [[ $(cat play/release.txt 2>/dev/null) != $last ]]; then
        say "ValEngine $last"
        gh release download "$last" --repo $repo --pattern "$zip" --pattern "SHA256SUMS.txt" --pattern "extractor-bridge.exe" --dir build --clobber
        local expected=$(grep "  $zip\$" build/SHA256SUMS.txt | awk '{print $1}')
        [[ -n $expected && $(shasum -a 256 "build/$zip" | awk '{print $1}') == $expected ]] || { rm -f "build/$zip" build/SHA256SUMS.txt; die "$zip did not match SHA256SUMS.txt." }
        rm -rf build/unpack && mkdir -p build/unpack
        unzip -qo "build/$zip" -d build/unpack
        cp -R build/unpack/ValEngine/. .
        rm -rf build/unpack "build/$zip" build/SHA256SUMS.txt
        if [[ -f build/extractor-bridge.exe ]]; then
            mkdir -p play/extractor
            mv -f build/extractor-bridge.exe play/extractor/extractor.exe
        fi
        print $last > play/release.txt
    fi
    [[ -f play/d3dcompiler_47.dll ]] || fetch https://github.com/mozilla/fxc2/raw/master/dll/d3dcompiler_47.dll play/d3dcompiler_47.dll \
        ad8c7ce7f6f353da5e2cf816e1a69f1ec14011612e8041e4f9bb6ebed3e0fa4e4ebc069155a0c66e23811467012c201893b9b3b7a947d089ce2c749d5e8910c6
}

step_extractor() {
    local code=$(git rev-parse HEAD:tools/extractor HEAD:third_party HEAD:data_versions.txt | shasum | cut -d' ' -f1)
    [[ $(cat build/extractor.txt 2>/dev/null) == $code && -x build/extractor/extractor && -z $(git status --porcelain tools/extractor data_versions.txt) ]] && return
    if [[ ! -x dotnet/dotnet ]]; then
        say ".NET 10 (arm64)"
        curl -fsSL -o build/dotnet-install.sh https://dot.net/v1/dotnet-install.sh
        bash build/dotnet-install.sh --channel 10.0 --architecture arm64 --install-dir dotnet --no-path >/dev/null
    fi
    say "Building native arm64 extractor"
    local parser=third_party/CUE4Parse patch=$root/third_party/cue4parse.patch
    [[ -d $parser/CUE4Parse ]] || git submodule update --init --depth 1 $parser
    git -C $parser submodule update --init --recursive --depth 1 CUE4Parse-Natives/ACL/external/acl
    git -C $parser apply --check --reverse --ignore-whitespace $patch 2>/dev/null || git -C $parser apply --ignore-whitespace $patch
    local native=$parser/CUE4Parse-Natives
    clang++ -std=c++17 -O2 -arch arm64 -shared -fPIC -DWITH_ACL -Wno-missing-template-arg-list-after-template-kw \
        -I$native/ACL/external/acl/includes -I$native/ACL/external/acl/external/rtm/includes -I$native/common \
        $native/ACL/ACL.cpp $native/Features.cpp -o build/CUE4Parse-Natives.dylib
    CUE4PARSE_SKIP_NATIVE=true dotnet/dotnet build tools/extractor -c Release -o build/extractor -v:q -nologo -clp:ErrorsOnly
    print $code > build/extractor.txt
}

step_settings() {
    local version=$(curl -fsS https://valorant-api.com/v1/version)
    field() { print -r -- $version | plutil -extract data.$1 raw -o - - }
    manifest=$(field manifestId) branch=$(field branch)
    if [[ $(cat local/version.txt 2>/dev/null) != $branch ]]; then
        say "Type mappings for $branch"
        curl -fsSL -o local/valorant.usmap "$(field mappingsUrl)"
        print $branch > local/version.txt
    fi
    [[ -f .env ]] || (umask 077; cp .env.example .env)
    grep -qE '^VAL_AES_KEY=0x[0-9a-fA-F]{64}$' .env || die "Write the key for VALORANT $branch in $root/.env as VAL_AES_KEY and re-run."
}

step_game() {
    [[ -n ${manifest:-} ]] || step_settings
    say "VALORANT files ($branch)"
    local whole=(valorant/.manifest/*.complete(N))
    caffeinate -i /usr/bin/python3 -I mac/manifest.py $manifest get valorant
    (( $#whole )) || [[ ! -d data ]] || find data -mindepth 1 ! -name profile.txt ! -name loadout.txt -delete
    say "Verifying key"
    DOTNET_ROOT="$root/dotnet" VAL_PAKS="$root/valorant/ShooterGame/Content/Paks" build/extractor/extractor table build/key-test.txt > build/key-test.log 2>&1 \
        || { tail -3 build/key-test.log >&2; die "Could not read VALORANT packages. Check VAL_AES_KEY in .env." }
}

step_app() {
    local app=/Applications/ValEngine.app new=build/ValEngine.app s
    rm -rf $new build/icon.iconset && mkdir -p $new/Contents/{MacOS,Resources} build/icon.iconset
    for s in 16 32 128 256 512; do
        sips -z $s $s assets/logo.png --out build/icon.iconset/icon_${s}x$s.png >/dev/null
        sips -z $((s * 2)) $((s * 2)) assets/logo.png --out build/icon.iconset/icon_${s}x$s@2x.png >/dev/null
    done
    iconutil -c icns build/icon.iconset -o $new/Contents/Resources/icon.icns
    sed "s/@VERSION@/$(cut -d. -f1-3 VERSION)/" mac/Info.plist > $new/Contents/Info.plist
    print -r -- "#!/bin/zsh
exec ${(q)root}/mac/launch.sh" > $new/Contents/MacOS/ValEngine
    chmod +x $new/Contents/MacOS/ValEngine
    codesign -s - -f $new 2>/dev/null
    rm -rf $app && mv $new $app && rm -rf build/icon.iconset
    say "Ready: open ValEngine in Applications"
}

manifest= branch=
steps=($@)
(( $#steps )) || steps=(tools wine programs extractor settings game app)
ps -axo command= | grep "ValEngine\.exe" | grep -vqE "grep|zsh|bash" && die "Close ValEngine first."
for s in $steps; do
    (( $+functions[step_$s] )) || die "Unknown step: $s"
    step_$s
done
