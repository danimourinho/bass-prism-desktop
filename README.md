# Bass Prism (desktop)

<p align="center">
  <img src="docs/bass-prism-face.jpg" alt="The Bass Prism plugin window: a worn black pedal with LOW, MID and HIGH bands, crossover and output knobs, a Feed switch and a footswitch" width="360">
</p>

Bass Prism by HLG Audio Labs: a free three-band parallel distortion for bass.
A clean, levelled low band keeps the bottom end big and tight, while the mid and high bands
are driven into a smooth clipper for body and bite.

This repo holds the **desktop** versions: **VST3** and **CLAP** for Windows, macOS and Linux.
The MOD version (Dwarf, Duo, Duo X) lives in its own repo:
[danimourinho/bass-prism](https://github.com/danimourinho/bass-prism).

## Same sound as the MOD version

The sound engine is copied unchanged from the MOD version. Every build runs a sound check
(`tests/check-sound.sh`) that plays the same test audio, with the same knob moves, through the
MOD version and the desktop version on the same computer, and compares the outputs sample by
sample. The build fails if a single sample is different.

## Controls

| Control | Range | Default |
|---|---|---|
| Low Comp | 0 to 100 % | 50 |
| Low Level | -48 to 0 dB | -12 |
| Mid Drive | 0 to 100 % | 50 |
| Mid Level | -48 to 0 dB | -12 |
| High Drive | 0 to 100 % | 50 |
| High Level | -48 to 0 dB | -12 |
| Low/Mid Split | 70 to 400 Hz | 200 |
| Mid/High Split | 100 to 2000 Hz | 800 |
| Output | 0 to 100 % | 70 |
| Feed | DI / PRE-DRIVEN | DI |
| Low / Mid / High Mute | off / on | off |
| Bypass | off / on | off |

Mono in, mono out.

## The pedal face

The plugin window shows the Bass Prism pedal (the same pictures as the MOD version).
- Drag a knob up or down to turn it. Hold Shift for fine moves. The mouse wheel works too.
- Put the mouse on a knob to see its number (for example 62 %, -12.0 dB or 250 Hz) in place of its name.
  The number stays while you turn the knob, and the name comes back when the mouse moves away.
- Click a knob without moving the mouse to type a number. Press Enter (or click anywhere else) to use it,
  or Esc to cancel. Numbers outside a knob's range are kept inside it; for the Levels, "6" means -6 dB.
- Double-click a knob to put it back to its starting value.
- Click the rocker (or the DI / PRE-DRIVEN words) to change Feed.
- Click the small **M** button next to LOW, MID or HIGH to mute that band. The button lights red when the band is muted.
- Click the footswitch to bypass. The blue light is on when Bass Prism is working.
- Drag the window corner to make it bigger or smaller; it keeps the pedal's shape.

## Download and install

Open the **Actions** tab, pick the latest green build, and download the file for your system
(you need to be signed in to GitHub).

- **Windows:** download **Bass-Prism-Windows-Installer**, unzip it and run `Bass-Prism-1.0-Setup.exe`.
  It puts the VST3 (and, if you keep it ticked, the CLAP) in the standard plugin folders.
  To remove Bass Prism later, use Windows' *Add or remove programs*.
  The installer is not code-signed, so Windows may say "Windows protected your PC":
  click **More info**, then **Run anyway**.
- **macOS:** download **Bass-Prism-macOS-Installer**, unzip it and open `Bass-Prism-1.0.pkg`.
  It puts the VST3 (and, if you keep it ticked, the CLAP) in /Library/Audio/Plug-Ins for all users.
  The installer is not notarised by Apple, so the first time macOS will refuse to open it:
  click **Done**, open **System Settings > Privacy & Security**, scroll down and click **Open Anyway**
  next to the Bass Prism message, then open the installer again.
  (On macOS 14 or older you can also right-click the installer and choose **Open**.)
  To remove Bass Prism later, delete `/Library/Audio/Plug-Ins/VST3/bass-prism.vst3` and
  `/Library/Audio/Plug-Ins/CLAP/bass-prism.clap`.
- **Linux** (or Windows / macOS without an installer): download the file for your system;
  it has an `INSTALL.txt` with the steps.

## Build it yourself

```
git clone --recursive https://github.com/danimourinho/bass-prism-desktop.git
cd bass-prism-desktop
make          # plugins appear in bin/
make check    # sound check against the MOD version
```

Built with [DPF](https://github.com/DISTRHO/DPF) (ISC licence).

## Licence

MIT. Free for everyone.
