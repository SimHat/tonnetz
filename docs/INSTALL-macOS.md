# Installing Tonnetz Chords on macOS

This is the manual install for the Mac VST3. It works on Apple Silicon and Intel Macs
(macOS 11 or later).

> The macOS build has not yet been tested on a Mac. Please report anything that doesn't work as described.

## 1. Download

Download **Tonnetz-Chords-macOS-VST3.zip** from the **Releases** page of this repository.

## 2. Unzip it

Double-click the zip to get **Tonnetz Chords.vst3** (Safari may already have done this). Finder shows it as a
single item; don't open or rename it.

## 3. Copy it into the plugin folder

1. Quit your DAW.
2. In Finder, choose **Go > Go to Folder...** (Shift+Cmd+G) and enter `~/Library/Audio/Plug-Ins/VST3/`
3. Drag **Tonnetz Chords.vst3** into that folder. Replace the old copy if you are updating.

That installs it for your user only. To install for every user, use `/Library/Audio/Plug-Ins/VST3/` instead
(needs an administrator password), and use that path in step 4.

## 4. Allow it to load

The plugin isn't notarised by Apple, so macOS blocks downloaded copies. Open **Terminal** and run:

```sh
xattr -dr com.apple.quarantine "$HOME/Library/Audio/Plug-Ins/VST3/Tonnetz Chords.vst3"
```

No output means it worked. Repeat this each time you install a new download.

## 5. Scan for it in your DAW

* **FL Studio:** *Options > Manage plugins*, then **Find installed plugins**. It is listed as an instrument (VST3).
* **Reaper:** *Settings > Plug-ins > VST > Re-scan*.

Then follow [Setup in the README](../README.md#setup) to send its MIDI to a synth.

## If it doesn't show up

* Check that the file is at exactly `.../VST3/Tonnetz Chords.vst3`, not inside another folder from unzipping.
* Run the command from step 4 again, then rescan with the DAW's option to verify or rescan all plugins.
* Your DAW must support VST3. There is no Audio Unit (AU) version, so Logic Pro and GarageBand can't load it.

## Uninstall

Quit your DAW and drag **Tonnetz Chords.vst3** from the plugin folder to the Trash.
