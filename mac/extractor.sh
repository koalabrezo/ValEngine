#!/bin/bash
# Builds the reader of the game content on a Mac, in build/extractor: what "tools/dev.ps1 setup" does on Windows. After mac/deps.sh, and again after
# changes in tools/extractor. Tools: .NET 10 SDK and cmake.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
parser=$root/third_party/CUE4Parse; patch=$root/third_party/cue4parse.patch; out=$root/build/extractor; shaders=$root/build/deps/vkd3d
command -v dotnet >/dev/null || { echo "The .NET 10 SDK is missing" >&2; exit 1; }
[ -f "$shaders/out/libvkd3d-shader.a" ] || { echo "Run mac/deps.sh first" >&2; exit 1; }
[ -d "$parser/CUE4Parse" ] || git -C "$root" submodule update --init --depth 1 third_party/CUE4Parse
[ -d "$parser/CUE4Parse-Natives/ACL/external/acl/external/rtm/includes" ] ||
  git -C "$parser" submodule update --init --recursive --depth 1 CUE4Parse-Natives/ACL/external/acl
git -C "$parser" apply --check --reverse --ignore-whitespace "$patch" 2>/dev/null || git -C "$parser" apply --ignore-whitespace "$patch"
git -C "$parser" sparse-checkout set --no-cone '/*' '!/CUE4Parse.Example/' '!/CUE4Parse.Tests/'
# the compiler of Apple is stricter with a template of ACL than the one of Microsoft
export CXXFLAGS="${CXXFLAGS:-} -Wno-missing-template-arg-list-after-template-kw"
# with .NET inside, so that who plays does not need it
DOTNET_CLI_TELEMETRY_OPTOUT=1 dotnet publish "$root/tools/extractor" -c Release -r osx-arm64 --self-contained -p:DebugType=none -v:m -nologo -o "$out"
# the library of Windows that reads the programs of the scenery
clang++ -std=c++20 -O2 -fvisibility=hidden -mmacosx-version-min=14.0 -dynamiclib -DVKD3D_SHADER_API_VERSION_CURRENT=VKD3D_SHADER_API_VERSION_1_15 \
  -I "$shaders/include" "$root/mac/disassembler.cpp" "$shaders/out/libvkd3d-shader.a" -Wl,-dead_strip -Wl,-install_name,@rpath/d3dcompiler_47.dll.dylib \
  -Wl,-exported_symbol,_D3DDisassemble -o "$out/d3dcompiler_47.dll.dylib"
