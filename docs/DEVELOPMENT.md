# Development

## Layout

```
CMakeLists.txt
cmake/clang-cl-xwin.cmake      Windows cross-compile toolchain (clang-cl + xwin SDK)
.github/workflows/             manually run macOS build
src/TonnetzCore.h              pure C++: lattice geometry, pitch mapping, chords, trace trajectory
src/PluginProcessor.*          MIDI engine and parameters
src/PluginEditor.*             window layout and controls
src/TonnetzView.*              lattice and chicken-wire drawing, hit testing
src/InfoPanel.*                the Info overlay
src/KeyboardView.*             keyboard, hand brackets and bars
tests/core_tests.cpp           unit tests for TonnetzCore.h
tests/ui_snapshot.cpp          renders the editor to PNGs and checks the MIDI engine
third_party/JUCE               JUCE 7.0.12
dist/                          built Windows plugin
```

## Windows (cross-compiled from Linux)

Needs an xwin-based clang-cl toolchain (layout described at the top of `cmake/clang-cl-xwin.cmake`).
Point `XWIN_TOOLCHAIN_ROOT` at it; the default is `~/xwin-toolchain`.

```sh
cmake -S . -B build-win -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/clang-cl-xwin.cmake -DCMAKE_BUILD_TYPE=Release \
  -DXWIN_TOOLCHAIN_ROOT=/path/to/toolchain
cmake --build build-win
cp -r "build-win/TonnetzChords_artefacts/Release/VST3/Tonnetz Chords.vst3" dist/
```

## Tests

```sh
cmake -S . -B build-linux -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-linux --target tonnetz_core_tests
./build-linux/tonnetz_core_tests
```

`tonnetz_ui_snapshot <outdir>` is built with the Windows plugin and run on Windows.
Pass a built `.vst3` as a second argument to host it and check that MIDI comes out.

## macOS (GitHub Actions)

`.github/workflows/macos-build.yml` builds a universal (Apple Silicon and Intel) VST3. It only runs by hand:
**Actions > macOS build > Run workflow**. Download the artifact from the finished run, unzip the outer zip, and
attach `Tonnetz-Chords-macOS-VST3.zip` to a GitHub release.

## Licensing notes

Source files carry SPDX headers. The GPL option of JUCE is what permits disabling its splash screen. Anyone
distributing the plugin binary must also make the matching source available under the GPL.
