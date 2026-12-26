# Tonnetz Chords (VST3)

A VST3 plugin that brings [thetonnetz.com](https://thetonnetz.com/) into your DAW as a chord-progression tool.
Play it from a MIDI keyboard or click the lattice; it sends **MIDI** to another instrument. It makes no sound
of its own.

* [Installation](#installation)
* [Setup](#setup)
* [Using the plugin](#using-the-plugin)
* [Feature reference](#feature-reference)
* [Building from source](docs/DEVELOPMENT.md)
* [License](#license)

## Installation

### Windows

1. Download this repository and quit your DAW.
2. Copy the whole `dist/Tonnetz Chords.vst3` folder to `C:\Program Files\Common Files\VST3\` (needs admin).
3. Start your DAW and rescan plugins. In FL Studio: *Options > Manage plugins > Find installed plugins*.

### macOS

See **[docs/INSTALL-macOS.md](docs/INSTALL-macOS.md)** for the manual install.

## Setup

The plugin is an **instrument** with MIDI in and out. Your keyboard plays *it*, and it plays your synth.

### FL Studio with a third-party synth

1. Add **Tonnetz Chords** to the Channel rack, then add the synth you want to hear as a second channel.
2. In the Tonnetz Chords window, click the **gear icon** (top left), and in the VST wrapper settings set the MIDI
   **Output port** to a free number, for example **1**.
3. In the synth's wrapper settings, set the MIDI **Input port** to the same number.
4. Enable your keyboard under *Options > MIDI settings > Input*.
5. Keep the **Tonnetz Chords channel selected** in the Channel rack, because the keyboard plays the selected channel.

### FL Studio with a native synth (FLEX, Sytrus, Harmor...)

Native FL plugins have no input port setting. Add **Patcher**, put Tonnetz Chords and the synth inside it, and wire
the Tonnetz Chords MIDI output to the synth.

### Other DAWs

* **Reaper:** put the plugin on a track and add a *MIDI only* send to the instrument track.
* **Bitwig / Cubase:** put it on a track and set the instrument track's MIDI input to the plugin's output.
* **Ableton Live:** Live cannot route a VST3 plugin's MIDI output to another track, so this build can't drive
  other instruments there.

FL Studio with Patcher is the setup that has been tested. Please report how the other routes work for you.

### A different instrument for each hand

1. Switch on **Hand zones**. In the **Hands** panel set the left hand to **Ch 1** and the right hand to **Ch 2**.
2. **FL Studio:** in Patcher, wire Tonnetz Chords into a **VFX Color Mapper** (FL calls MIDI channels note *colors*),
   then wire its color 1 output to one instrument and its color 2 output to the other. Don't leave a direct wire from
   Tonnetz Chords to either instrument. The **MIDI Out** plugin does not work for this, because it doesn't filter by
   channel.
3. **Other DAWs:** set each instrument to listen to only its own channel.

If you can't separate the channels, use two copies of Tonnetz Chords instead: switch the right hand off in one and the
left hand off in the other, and wire each to its own instrument.

### Recording a progression

Record on the track or channel that receives the plugin's MIDI, so you capture the chords rather than the keys
you pressed.

## Using the plugin

### Quick start

1. Pick a **Key** and **Scale** (C Major by default). The notes and chords in that scale are enabled.
2. Play your keyboard. Every note is snapped to an enabled one, so nothing is out of key.
3. Or **left-click** a note, edge dot or triangle on the lattice to play it. Only enabled ones sound.
4. **Right-click** to enable or disable things. **Re-snap** returns to the scale, **Enable all** and **Clear all**
   do what they say.

### One-finger chords

1. Switch on **Hand zones**.
2. Set a hand's mode to **Chord**.
3. Press one key to play the chord built on that note.
4. Try the **colour** buttons (Plain, Floaty, Tense, Dreamy) and the **richness** buttons (Triad to + 13th).

### Two hands

* Drag a hand's **bracket** (L / R tab) to choose which keys on your keyboard it uses.
* Drag its **line** under the keyboard to choose where it plays. Sliding it under a held chord steps through
  the inversions.
* Give each hand a mode (**Notes**, **Chord**, **Root**) and, if you like, its own **key and scale**.

### Arpeggiator and strum

Switch on **Arpeggiator** or **Strum** in the **Motion** panel and choose which hands it affects. Both act on your keyboard, not on lattice clicks.

### Controlling it from hardware

The settings are automatable, so you can put them on knobs or faders. The brackets are **Left keys from** and
**Right keys from**, and the bars are **Left plays from** and **Right plays from**.

**FL Studio, plugin on its own channel:** use *Link to controller* on the setting.

**FL Studio, inside Patcher:**

1. On the Patcher map, right-click **Tonnetz Chords**, open **Activate** and turn on the settings you want. Each one
   adds a connection point to the module.
2. On the **Surface** tab, add a knob or slider for each.
3. Back on the map, wire each Surface control to its connection point.
4. Right-click the Surface control, choose **Link to controller** and move your hardware knob.

### If something is wrong

| Problem | Check |
|---|---|
| No sound | The plugin is silent by design. In FL, check that an **Output port** is set in the Tonnetz Chords wrapper settings, then the port numbers or Patcher wiring |
| Keyboard does nothing | The Tonnetz Chords channel is selected, and something is enabled (**Re-snap**) |
| Some keys do nothing | With Hand zones on, keys outside both brackets are ignored |
| Clicking does nothing | That element is disabled; right-click it first |
| A note is stuck | Use your DAW's panic button or stop the transport |

## Feature reference

### Lattice and views

* **Tonnetz lattice** – click a note (single pitch), an edge dot (two notes) or a triangle (triad). Holding the
  mouse sustains; dragging across elements plays each one as you enter it. Sounding notes light up in colour.
* **Scale snapping** – pick a Key and a Scale (major, the modes, minor variants, pentatonics, blues, whole tone,
  chromatic, or Off) and the scale's notes plus every edge dot and triangle built only from them are enabled
  automatically. Right-click to add or remove anything afterwards. Changing key/scale re-snaps (discarding manual
  edits); **Re-snap**, **Enable all** and **Clear all** are buttons. The enabled set is saved with the project.
* **Interval sets** (drop-down, top right) – the twelve generalised Tonnetze (1,1,10 … 4,4,4). A warning appears for non-connected ones.
* **Dual** – the chicken-wire (hexagonal) representation: chord circles (italic = minor-ish), shared-note links, and
  note hexagons.
* **Trace trajectory (experimental)** – records the path of nodes/chords you visit (yellow notes, green triads,
  heavier edges) and auto-pans the lattice to follow you. Works for lattice clicks, and MIDI
  from your keyboard. "Reset trace" clears it.
* **Chord name** in the Chord panel on the left.
* **Dark** mode is on by default; switch it off for the light look.
* **Info** button explaining the Tonnetz.

### Keyboard, hand zones and one-finger chords

The strip at the bottom is a keyboard (C-1 to B6) for small controllers. Switch on **Hand zones** to use it:

* The **bracket** on the keys (drag the L / R tab) is the 12 *physical* keys that belong to that hand, starting on any
  note (e.g. C#3 to C4); the
  **line** under the keys (drag it) is the 12-note range that hand *plays*, also movable one semitone at a time. Brackets may overlap, so one key can sound two
  octaves at once. Keys outside both brackets are ignored.
* A key always plays **its own note name** inside the hand's bar, whatever note the bracket starts on (a B plays the
  B in the bar). A note that isn't enabled snaps to the nearest enabled one first.
* Each hand has a mode: **Notes** (snapped to the enabled notes), **Chord** (one finger plays a whole chord) or
  **Root** (just the chord root, handy for bass).
* **Right-clicking a note derives its chords:** enabling a note also enables every chord and note pair made only of enabled
  notes that includes it (add F# to C major and D major and B minor become playable); right-clicking it again removes
  them. Right-clicking a single triangle or dot afterwards still adds or removes just that one.
* **Chord mapping:** the key you press picks the enabled chord that has that note as its **root** (the note the chord is
  named after). With C major enabled in the 3-4-5 Tonnetz that is C, Dm, Em, F, G, Am and B diminished; keys
  with no enabled chord (C#...) snap to the nearest key that has one. **Diminished and augmented chords are derived
  from the enabled notes too:** a note with no triangle of its own gets a diminished (root, +3, +6 semitones) or augmented
  (root, +4, +8) chord when those notes are all enabled, so B in C major plays B diminished (B D F), and enabling
  C, E and G# gives an augmented chord on each. Triangles you enabled by hand are playable, so
  right-clicking a triangle adds a chord and right-clicking it again removes it. If both triangles of a root are
  enabled, **Prefer: Major first / Minor first** decides.
* **Chord colour and richness** (the in the **Chord** panel on the left): *Colour* reshapes the
  chord - **Floaty** (suspended), **Tense** (diminished), **Dreamy** (augmented) or **Plain** (the Tonnetz triangle).
  *Richness* stacks more notes on top - **Triad**, **+ 7th**, **+ 9th**, **+ 11th**, **+ 13th**. The extra notes are
  taken from your enabled notes, so the chords stay inside the scale you picked (G + 7th in C major is G7, C + 7th is
  Cmaj7). With a colour selected every enabled note is a chord root, including ones with no triangle of their own
  (e.g. B in C major). Hover a button for a one-line description. Both are automatable parameters.
* **Chord names** (in the Chord panel) are worked out from the notes that are actually sounding (clicks, keyboard,
  one-finger chords): C, Cm, Cmaj7, G7, Dm7, Cmaj9, Bm7b5, Cdim7, Caug, Csus4, C6, Cadd9, slash chords like C/E, and
  simple alterations such as (b9) or (#11).
* **Smooth voicing** picks the inversion and octave closest to the previous chord of that hand; otherwise chords are
  in root position.
* The lattice and keyboard light up with what is actually sent.

### Arpeggiator, strum and the "plays" bars

Both work on notes from your keyboard, not on clicks in the lattice.

* **Arpeggiator** plays the held notes one at a time at your project's tempo (120 bpm if there is none), starting when you press a key.
  *Hands* picks all notes, the left hand or the right hand (with Hand zones off everything is one group). *Pattern*: Up, Down, Up/Down, Random. *Rate*: 1/4, 1/8 or 1/16 notes.
  Switching it off while keys are held plays them as normal notes again.
* **Strum** spreads the notes pressed together (a one-finger chord, or keys pressed at the same moment) from low to high.
  *Speed* 1 to 5 (5 is the slowest; about 10, 20, 35, 55 and 85 ms between notes). *Octaves*: 1, or 2 to repeat the notes an octave higher.
  If both are on for the same hand, the arpeggiator wins.
* **The "plays" bar is a one-octave window.** In Chord mode the chord is voiced inside it: every chord note once, all of them under the bar. The key you press picks the chord, the bar picks the inversion.
  Moving the bar while a chord is held re-triggers it as the bar slides over the notes (the lowest note moves to the top when the bar's left edge passes it), and the held chord keeps its root.
  In Notes or Root mode a held note keeps its name and jumps an octave as the bar passes it. Nothing retriggers if the sounding notes don't change.
  With Smooth voicing on, a newly pressed chord stays close to the previous one rather than inside the bar; dragging the bar still moves held chords.
* All of these are automatable parameters (the bars are *Left plays from* / *Right plays from*), so in FL Studio you can link them to a knob or fader on your controller.

### Other controls

| Control | Meaning |
|---|---|
| Snap keyboard to scale | Incoming notes are moved to the nearest enabled note (ties go down) so only enabled notes can sound; the note-off follows the snapped note. If nothing is enabled, incoming notes are swallowed. CC, aftertouch etc. pass through unchanged, as does pitch bend when Detune is 0 |
| Left hand / Right hand key and scale | Locks a hand to its own scale (needs *Hand zones*). A locked hand snaps to that scale and builds its chords from it, ignoring the lattice selection and right-click edits. *Lattice scale* (default) follows the lattice |
| Detune (cents) | Shifts everything the plugin sends by -100 to +100 cents, using pitch bend. Your pitch wheel still works on top. Double-click to reset |
| Synth bend range | Set this to the pitch bend range of the instrument you are playing (often ±2), or the detune will be the wrong size |
| Left / Right hand channel | With *Hand zones* on, each hand can send on its own MIDI channel. Your pedal, wheels and other controllers go to both |
| Tonnetz / Dual / Trace | Also exposed as automatable parameters |

The editor is resizable (fixed aspect ratio) and the size is saved with the project.

## License

Tonnetz Chords is free software under the **GNU General Public License v3.0 or later** (see [LICENSE](LICENSE)).
It is built with [JUCE](https://juce.com/), which keeps its own license terms.

## Credits

Based on the [Web Hexachord](https://gitlab.com/guichaoua/web-hexachord) Tonnetz app behind
[thetonnetz.com](https://thetonnetz.com/), by Corentin Guichaoua, Moreno Andreatta and others (GPL-3.0).
