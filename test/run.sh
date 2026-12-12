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
mkdir -p shots
cmake -B build -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=$(xcrun -f clang) -DCMAKE_CXX_COMPILER=$(xcrun -f clang++) \
  -DCMAKE_OSX_SYSROOT=$(xcrun --show-sdk-path) \
  -DJUCE_PATH=$HOME/Documents/jpkplugins/JUCE \
  -DPLUG=$(cd .. && pwd)
cmake --build build --config Release -j$(sysctl -n hw.ncpu)
./build/DspTest_artefacts/Release/DspTest | tee shots/dsp.txt
./build/DspTestDyn_artefacts/Release/DspTestDyn | tee shots/dsp_dyn.txt
./build/ShotTest_artefacts/Release/ShotTest shots
./build/ShotTestDyn_artefacts/Release/ShotTestDyn shots
