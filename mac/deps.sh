#!/bin/bash
# What the Mac version needs besides ValEngine, in build/deps, always the same versions. Once:  mac/deps.sh
#   DXMT: Direct3D 11 on top of Metal (LGPL 2.1).  vkd3d-shader: what turns the text of the shaders into what Direct3D takes (LGPL 2.1).
# Tools: brew install cmake ninja llvm@15 bison spirv-headers; uv tool install meson
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
deps=$here/../build/deps
mkdir -p "$deps"; deps=$(cd "$deps" && pwd); cd "$deps"
brew=$(brew --prefix)
dxmt=0df22f61837f39c701f025aac1eb9783ec95a963
vkd3d=2.2
vkd3d_sum=142e120b6ae5abc63195f316df0110fa5598339e5d56125aeba43131d4c77874575dd46273c8ace1305be35896ad01138dafc79e6a6e7013d74a9f6911bf0652

if [ ! -d dxmt ]; then
  git init -q dxmt
  git -C dxmt fetch -q --depth 1 https://github.com/utmapp/dxmt $dxmt
  git -C dxmt checkout -q FETCH_HEAD
  git -C dxmt submodule update -q --init --recursive --depth 1
fi
[ "$(git -C dxmt rev-parse HEAD)" = $dxmt ] || { echo "build/deps/dxmt is another version" >&2; exit 1; }
git -C dxmt diff --quiet -- src && git -C dxmt apply "$here/dxmt.patch"
if [ ! -f dxmt/build/build.ninja ]; then
  printf "[binaries]\nxcrun = '%s'\n" "$here/no_xcode_xcrun.sh" > no_xcode.ini
  (cd dxmt && meson setup build --buildtype release --native-file ../no_xcode.ini -Dnative_llvm_path="$brew/opt/llvm@15")
fi
ninja -C dxmt/build

if [ ! -d vkd3d ]; then
  [ -f vkd3d-$vkd3d.tar.xz ] || curl -fLO https://dl.winehq.org/vkd3d/source/vkd3d-$vkd3d.tar.xz
  echo "$vkd3d_sum  vkd3d-$vkd3d.tar.xz" | shasum -a 512 -c -
  mkdir vkd3d && tar -xJf vkd3d-$vkd3d.tar.xz -C vkd3d --strip-components 1
  patch -s -p1 -d vkd3d < "$here/vkd3d.patch"
fi
# Only the shaders (with D3DCompile and D3DReflect), without the Vulkan half that its own build asks for.
cd vkd3d; mkdir -p out
cat > out/config.h <<'H'
#include <xlocale.h>
#define PACKAGE_VERSION "2.2"
#define HAVE_ATOMIC_EXCHANGE_N 1
#define HAVE_BUILTIN_ADD_OVERFLOW 1
#define HAVE_BUILTIN_CLZ 1
#define HAVE_BUILTIN_CTZ 1
#define HAVE_BUILTIN_POPCOUNT 1
#define HAVE_DLFCN_H 1
#define HAVE_PTHREAD_H 1
#define HAVE_PTHREAD_THREADID_NP 1
#define HAVE_SPIRV_UNIFIED1_SPIRV_H 1
#define HAVE_SPIRV_UNIFIED1_GLSL_STD_450_H 1
#define HAVE_STRTOF_L 1
#define HAVE_SYNC_ADD_AND_FETCH 1
#define HAVE_SYNC_BOOL_COMPARE_AND_SWAP 1
H
# its public header names these, which nothing here uses
mkdir -p out/vulkan
cat > out/vulkan/vulkan.h <<'H'
typedef void (*PFN_vkGetInstanceProcAddr)(void);
typedef void *VkInstance, *VkPhysicalDevice, *VkDevice, *VkQueue, *VkImage;
typedef int VkFormat;
#define VK_KHR_SURFACE_EXTENSION_NAME ""
#define VK_KHR_SWAPCHAIN_EXTENSION_NAME ""
H
echo '#define VKD3D_VCS_ID " (ValEngine for Mac)"' > out/vkd3d_version.h
for g in hlsl preproc; do
  "$brew/opt/bison/bin/bison" -d -o out/$g.tab.c libs/vkd3d-shader/$g.y 2> out/$g.bison.log
  flex -o out/$g.yy.c libs/vkd3d-shader/$g.l
done
ls libs/vkd3d-shader/*.c libs/vkd3d-common/*.c libs/vkd3d-utils/*.c out/*.tab.c out/*.yy.c | xargs -P 6 -I{} sh -c \
  'cc -O2 -w -std=gnu11 -DHAVE_CONFIG_H -DLIBVKD3D_SHADER_SOURCE -DLIBVKD3D_UTILS_SOURCE -DVKD3D_DEBUG_ENV=VKD3D_SHADER_DEBUG -Iout -Iinclude -Iinclude/private -Ilibs/vkd3d-shader -I'"$brew"'/opt/spirv-headers/include -mmacosx-version-min=14.0 -c "$1" -o "out/$(basename "$1" .c).o"' _ {}
libtool -static -o out/libvkd3d-shader.a out/*.o
ls -la "$deps/dxmt/build/src/dxmt-native/libdxmt-native.dylib" "$deps/vkd3d/out/libvkd3d-shader.a"
