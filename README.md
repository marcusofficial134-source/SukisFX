# Suki's FX (v0.1)

## Status
- Tested: the audio engine and region logic (Tests/EngineTests.cpp).
- Not yet compiled: the JUCE plugin and interface code. Expect possible compile fixes on the first build.
- No binaries included.

## Get binaries without installing tools
1. Create a GitHub repository and upload the contents of this folder, including `.github`.
2. Open Actions, choose "build", press "Run workflow".
3. Download the Windows or macOS artifact. If it fails, send the error log back to Claude.

## Build locally
Needs CMake 3.22+, Git, and Visual Studio 2022 (C++) or Xcode.

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release
    ctest --test-dir build -C Release

## Install for Ableton Live 12
- Windows: copy `Sukis FX.vst3` to `C:\Program Files\Common Files\VST3`
- macOS: copy it to `~/Library/Audio/Plug-Ins/VST3`; the AU `.component` goes in `~/Library/Audio/Plug-Ins/Components`
- In Live: Settings > Plug-Ins, enable VST3 / Audio Units, then Rescan.
- Unsigned macOS builds may be blocked. For your own build: `xattr -dr com.apple.quarantine "<plugin path>"`
- AU permits an unsigned build less often than VST3; try VST3 first.

## Use
Import or record. Pick an effect card, then drag on the waveform to paint it. To layer effects, select a region,
pick another card and press Add. Card knobs set the amount; the side panel holds the other settings.
Click the ruler to move the playhead. Wheel zooms, shift-wheel scrolls.
With Sync on, the sample starts at bar 1 of the Live set.

## Limits in v0.1
- No formant control on Demon; its pitch shifter adds some grain and up to 60 ms of smear.
- Sample audio is not time-stretched to the project tempo.
- Regions cannot overlap. No DAW parameter automation or settings panel.
- Recording is limited to 60 s and needs audio routed into the track.
- Interface is functional styling; animations and custom controls are not done.

JUCE has its own licence; check its terms before selling the plugin.
