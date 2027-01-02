#!/bin/sh
# In the place of xcrun for the build of DXMT, which only asks it for Apple's shader compiler, and that comes with Xcode alone.
#   metal -c: the commands of DXMT become a single text, which macOS compiles when the program starts (see dxmt.patch). The others only
#   serve tessellation, msad and the position of the samples, which ValEngine does not use: if one is ever asked for, DXMT says so.
#   metallib: the same text.
out= in= tool=
while [ $# -gt 0 ]; do
  case "$1" in
    -sdk) shift ;;
    metal|metallib) tool=$1 ;;
    -o) shift; out=$1 ;;
    -c) ;;
    -*) ;;
    *) in=$1 ;;
  esac
  shift
done
[ -n "$tool" ] && [ -n "$in" ] && [ -n "$out" ] || { echo "no_xcode_xcrun.sh: only metal and metallib" >&2; exit 1; }
case "$tool:$in" in
  metal:*dxmt_command.metal)
    awk -v dir="$(dirname "$in")" '/^#include "/ { split($0, q, "\""); while ((getline line < (dir "/" q[2])) > 0) print line; next } { print }' "$in" > "$out" ;;
  metal:*) printf 'not built: %s needs Xcode\n' "$(basename "$in")" > "$out" ;;
  *) cat "$in" > "$out" ;;
esac
