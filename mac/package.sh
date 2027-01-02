#!/bin/bash
# Makes the .zip of a release in build/package, from what  make -C mac game  and  mac/extractor.sh  built.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd); cd "$root"
version=$(cut -d. -f1-3 VERSION); name=ValEngine-Mac-$version; to=build/package/$name
rm -rf "build/package/$name" "build/package/$name.zip"
mkdir -p "$to/play" "$to/licenses"
cp build/mac/ValEngine build/deps/dxmt/build/src/dxmt-native/libdxmt-native.dylib "$to/play/"
echo "$version" > "$to/play/version.txt"
strip -S -x "$to/play/ValEngine" "$to/play/libdxmt-native.dylib" 2>/dev/null
old=$(otool -l "$to/play/ValEngine" | awk '/LC_RPATH/{f=1} f&&/ path /{print $2; exit}')
install_name_tool -rpath "$old" @executable_path "$to/play/ValEngine" 2>/dev/null
cp -R build/extractor "$to/extractor"; rm -f "$to"/extractor/*.pdb
cp assets/logo.png mac/install.sh LICENSE THIRD_PARTY.md .env.example "$to/"
cp third_party/licenses/* "$to/licenses/"
for f in "$to"/play/* "$to"/extractor/*.dylib "$to/extractor/extractor"; do if file -b "$f" | grep -q Mach-O; then codesign -f -s - "$f" 2>/dev/null; fi; done
python3 mac/check_clean.py "$to"
(cd build/package && zip -qry "$name.zip" "$name")
cp "build/package/$name.zip" build/package/ValEngine-Mac.zip  # the same name in every release
ls -la "build/package/$name.zip"; (cd build/package && shasum -a 256 ValEngine-Mac.zip | tee ValEngine-Mac.zip.sha256)
