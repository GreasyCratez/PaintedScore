# GreasyCratez Painted Score 0.5.1

![Painted Score](docs/screenshots/painted-score.png)

Standalone instrument • own skin • standard MIDI • version 0.5.1, 31 December 2026

A four-voice optical synthesizer by GreasyCratez for standalone MPC. Hold a note and paint on the illuminated plate. Time runs left to right. Pitch rises from the bottom. Black is silent and brighter ink sounds louder.

## First play

1. Start with **Solar Thread** and hold a low C. On PLAY tap **Freeze**, then drag across the plate to scrub it by hand.
2. On DRAW tap **Clear**. Pick **Line**, touch where it starts and drag: the line follows your finger until you let go. Try **Box** for a held cluster and **Ring** for a swell.
3. Tap **4x**. The window opens round the place you last drew, with cells as big as a fingertip. Touch the small map, or turn Across and Height, to move it.
4. On LANES draw the **Pitch** curve, then a **Waveform**. Every row of the plate now plays the wave you drew.

There are 64 programs (list below). Each loads a new score and new lanes, so save the project before changing programs. Your score, lanes and edits to imported pictures travel in the project. Undo history, the copied area and original image files do not.

## Install

Extract the release ZIP and copy the complete **GreasyCratez - VST - Painted Score** folder into **VST2 Plugins** on a drive. Use MPC OS **3.10.1 or later**. Under **Preferences → Enhancements (Beta)** turn on **Enable Enhancements** and **External Plugin Support**. Load it under **Sounds → Plugins** on a plugin track. Standalone ARM32 and ARM64 only. No desktop version and no MPE. It is an instrument, so it does not run on the MPC Sample.

## Bring a photo, drawing or sound

- Open **Content/Score Studio.html** in a computer browser. Drop a photo to crop it, adjust light or isolate outlines. Drop a **WAV or MP3** (up to the first minute) to turn its loudest pitches into a drawing: pick the pitch mapping and the lowest note, then set Detail. Draw over it and audition it, select a slot and save. Everything runs locally. The four-second audition is a mono guide.
- A sound becomes 24 pitches at 64 moments. It keeps the shape of the sound, not the recording. Set Tuning on the MPC to the mapping you used.
- **Adding a photo:** copy it anywhere on any drive (card, USB stick or internal). No special folder is needed. PNG, JPG and BMP; up to 32 MB and 25 megapixels. iPhone HEIC files are not read: export them as JPG.
- Open the **PHOTO** page. It starts with your drives. Tap a name ending in **>** to open that folder, and tap a picture to paint it onto the plate; **\*** marks the last one chosen. **Back** leaves the folder, **Drives** goes to the top, the arrows (or the **List** knob) move through the list, **Refresh** finds files you have just copied, **Undo** brings the old drawing back. **Score Studio** in the list holds pictures saved by Score Studio. A folder shows up to 2000 entries. You cannot take a picture on the MPC itself: it has no camera.
- A picture is stretched to fit the plate, ignores the camera's rotation tag and treats transparency as black. A dense photo can sound like a chord cluster: use Outlines or lower Light in Studio, or use Harmonic tuning and turn down Tone.

**Or without a touch screen:** put pictures in `Content/Banks` inside the plugin folder, then turn **Bank** (first knob of the PHOTO Q-Links): the picture is painted onto the plate. Added pictures? Turn the knob back to None and it looks again. Updating the plugin replaces that folder, so keep a copy of your pictures.

## Pages

Every knob sits in a vertical Q-Link column of four.

**PLAY.** Volume, Beats (one pass, half a beat to 64), Start, Length / Tone, Blur, Air, Space. Keys: Forward, Reverse, Bounce, Freeze, Once, Random (jumps to a new column each step). **On Key** starts a pass with every note. **On Song** keeps the light in step with the song while the MPC plays; Freeze and Once ignore it. Touching the plate here plays it: across sets Start, up and down sets Tone.

**DRAW.** Zoom (1x, 2x, 4x), Across, Height, Brush.
- Tools: Pen, Line, Box, Ring, Spray. Inks: Erase, Dim, Mid, Bright.
- Brushes: Fine, Wide, Triad (adds rows +4 and +7), Dash, Fat (3 x 3), Soft (bright with a dimmer edge), Octave (adds row +12). Box and Spray use single cells.
- Arrows nudge the whole drawing: time wraps round, pitch falls off the edge. Undo and Redo go back 24 steps. Mirror reverses time, Flip turns pitch over, Invert swaps bright and dark, Glow adds a dimmer halo.
- Copy takes what the window shows. Paste lays it into the window you are in and never darkens what is there. Seed draws something new.
- The read-out gives the pen's column and its pitch above the key.
- The screen never tells the plugin that a finger lifted, so a short pause ends a stroke. Leave about a tenth of a second between pen strokes. A shape may rest for half a second.

**LANES.** Curves read along the plate, 32 points each: Loudness, Pitch (Bend sets the reach, up to 24 semitones), Tone, Air Amount, and the Waveform. Keys: Reset, Rise, Fall, Hill, Random, Smooth, Undo, Redo.

**SOUND.**

| Column | Top to bottom |
|---|---|
| Pitch | Tuning, Octave, Stretch (25 to 400 % of the row spacing), Glide |
| Voice | Attack, Release, Touch (soft notes play darker), Volume |
| Ink | Wave (Sine, Triangle, Hollow, Reed, Glass, Drawn), Contrast (thins faint marks), Drift (an unsteady disc), Air (turns tones into pitched breath) |
| Space | Tone (opens the upper rows), Width, Echo (cross-fed 231/317 ms), Space (room) |

Tunings: Harmonic, Chromatic, Minor 5, 24 EDO, 72 EDO, Major, Dorian, Major 5, Whole, Fourths, Odd (odd harmonics). Chromatic with Stretch at 400 % covers almost eight octaves. MIDI includes velocity, sustain, +/-2-semitone bend and all notes off.

## Programs

1 to 14 are the originals. 15 to 64 are grouped by use:

| Programs | Kind | Names |
|---|---|---|
| 15-22 | Bass | Tar Pit Bass, Rubber Reel, Acid Etching, Sub Lantern, Growl Plate, Half Step Dub, Upright Shadow, Octave Ferry |
| 23-32 | Keys and plucks | Felt Tines, Ink Marimba, Music Box Film, Broken Clavier, Cathedral Keys, Drawbar Study, Koto Negative, Glass Kalimba, Dulcimer Rain, Vibes in Fog |
| 33-38 | Leads | Whistler, Reed Lantern, Square Moon, Drawn Voice, Siren Thread, Fifth Ladder |
| 39-50 | Pads and choirs | Velvet Emulsion, Aurora Strip, Tide Chart, Blue Hour, Gauze Choir, Frozen Lake, Sepia Strings, Four Windows, Slow Eclipse, Copper Haze, Long Exposure, Salt Flat |
| 51-60 | Sequences | Tape Arcade, Clockmaker, Paper Trail, Gamelan Window, Stepwell, Morse Harbor, Kite Arp, Rain Gauge, Midnight Loom, Pulse Gate |
| 61-64 | Effects | Falling Satellite, Radio Weather, Riser Sheet, Insect Slide |

- **Drawbar Study** holds eight organ registrations side by side: turn Start to change stops.
- **Four Windows** plays a four-chord minor progression from one held key. The sequences and Four Windows mostly use On Song, so they lock to the MPC when it plays.
- The struck sounds make one pass per note, so their decay follows the project tempo. Turn Beats for longer or shorter notes.

## Scope and checks

The plate is 64 x 24 cells at four levels: zoom makes them easier to hit, it does not add more. Up to 96 partials in four voices, with waveforms limited to the harmonics that fit below the sample rate. A diagonal crossfades between rows; use the Pitch lane for a true glide. One plate, no colour layers, no live camera or microphone, no MPE.

**Status:** 0.5.1 was tested on an MPC Key 61 (MPC OS 3.11.0.12); not tried on a 64-bit MPC. The engine, the
Studio tool and the standalone binaries were also checked on a PC (simulator at 32, 128 and 512 frames), and the
programs were matched for loudness there (the short plucks sit 2 to 4 dB lower). CPU use on the MPC has not been
measured: start with one instance.

For development run `python tools/build_all.py` from this project inside the SDK on Windows with Pillow and NumPy. The panel plates in tools/chassis are baked with Blender (tools/render_plates.py).

## Changes

- **0.5.1**: a `Banks` folder inside the plugin folder, with a Bank knob on the PHOTO Q-Links, so your pictures load without a touch screen. Tested on the MPC Key 61 (MPC OS 3.11.0.12).
- **0.5.0**: the PHOTO page opens any folder on any drive; no special folder name is needed.
- **0.4.0**: a new **PHOTO** page with the picture names on screen: tap one to paint it. The **Photo** and **Load** keys are gone from DRAW. Older projects open as before; the new parameters are at the end of the list.
- **0.3.1**: **Photo** and **Load** now browse the pictures on your drives (any file name, no eight-slot limit, no reload), with the name on screen. Phone-sized photos are accepted. Older projects open as before; the picture choice is two new parameters at the end of the list.
- **0.3.0** (2026-12-22): first release.

## Contact

Found a bug? Open an issue here with the plugin version, your MPC model and MPC OS version.
Anything else: [support@greasy.wtf](mailto:support@greasy.wtf). New releases and announcements:
[Discord](https://greasy.wtf/discord). Made something with it? We love being tagged:
[X @GreasyCratez](https://x.com/GreasyCratez) · [Instagram @greasy.wtf](https://instagram.com/greasy.wtf) ·
[Reddit u/GreasyCratez](https://www.reddit.com/user/GreasyCratez/),
or post it in #show-and-tell on [Discord](https://greasy.wtf/discord).
All GreasyCratez plugins: [greasy.wtf/cratez](https://greasy.wtf/cratez) and [mpcplug.com](https://mpcplug.com).
The plugins are free. [Leave a tip](https://ko-fi.com/greazy).

## Licence

MIT, Copyright (c) 2026 GreasyCratez. Original synthesis with MIT MPC Plugin SDK helpers and GreasyCratez preset
reporting and controls. Image decoding uses stb_image by Sean Barrett and contributors under its public-domain option.
Fonts: Archivo Black, Barlow Semi Condensed and Titillium Web (SIL Open Font License, see `tools/fonts/`).
