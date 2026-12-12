#!/bin/bash
set -e
cd "$(dirname "$0")"
if [ -d "/Applications/Xcode.app/Contents/Developer" ]; then
  export DEVELOPER_DIR="/Applications/Xcode.app/Contents/Developer"
else
  for _xc in /Volumes/*/Xcode*.app/Contents/Developer "$HOME/Downloads/Xcode.app/Contents/Developer"; do
    if [ -d "$_xc" ]; then
      export DEVELOPER_DIR="$_xc"
      break
    fi
  done
fi
COPY_FLAG="-DCL_COPY_AFTER_BUILD=ON"
if [ "$1" = "--no-copy" ]; then
  COPY_FLAG="-DCL_COPY_AFTER_BUILD=OFF"
fi
cmake -B build -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=$(xcrun -f clang) -DCMAKE_CXX_COMPILER=$(xcrun -f clang++) \
  -DCMAKE_OSX_SYSROOT=$(xcrun --show-sdk-path) \
  -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" \
  -DJUCE_PATH=$HOME/Documents/jpkplugins/JUCE \
  ${COPY_FLAG}
cmake --build build --config Release -j$(sysctl -n hw.ncpu)
if [ "$1" != "--no-copy" ]; then
  killall -9 AudioComponentRegistrar 2>/dev/null || true
  auval -v aufx Cln1 Jpkl | tail -3
  auval -v aufx Dcl1 Jpkl | tail -3
fi
