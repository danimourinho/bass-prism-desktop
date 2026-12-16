# Bass Prism (desktop)

<p align="center">
  <img src="docs/bass-prism-face.jpg" alt="The Bass Prism plugin window: a worn black pedal with LOW, MID and HIGH bands, crossover and output knobs, a Feed switch, a footswitch and a CAB section" width="360">
</p>

Bass Prism by HLG Audio Labs: a free three-band parallel distortion for bass.
A clean, levelled low band keeps the bottom end big and tight, while the mid and high bands
are driven into a smooth clipper for body and bite.
A built-in speaker cabinet loader lets you load your own cabinet impulse response (IR).

<p align="center">
  <a href="https://www.tone3000.com"><img src="docs/tone3000-logo.png" alt="TONE3000" width="300"></a>
</p>

**Cabinet IRs from [TONE3000](https://www.tone3000.com), right inside the pedal.** Click **IR** on the pedal, then
**Browse TONE3000**, sign in on [tone3000.com](https://www.tone3000.com) (free), pick any cabinet IR from a huge
library shared by players around the world, and it loads straight into the pedal. No downloading,
unzipping or hunting through folders. [How it works](#cabinet-irs-from-tone3000).

This repo holds the **desktop** versions: **VST3** and **CLAP** for Windows, macOS and Linux.
The MOD version (Dwarf, Duo, Duo X) lives in its own repo:
[danimourinho/bass-prism](https://github.com/danimourinho/bass-prism).

## Same sound as the MOD version

The sound engine is copied from the MOD version. The only desktop changes are in how the
cabinet file is opened (so file and folder names with accents work on every system). Every build runs a sound check
(`tests/check-sound.sh`) that plays the same test audio, with the same knob moves, through the
MOD version and the desktop version on the same computer, and compares the outputs sample by
sample. The build fails if a single sample is different. This includes tests with a cabinet
loaded, switched off, and changed while playing.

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
| Cab | off / on | on |
| Low thru Cab | off / on | off |
| Cab IR | a .wav file | none |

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
- **CAB** (bottom right) is the speaker cabinet:
  - Click **IR** to open its menu (the mouse wheel scrolls a long list):
    - the **list of IRs you already have**: click one to load it;
    - **Browse your files**: pick a cabinet impulse response (.wav file) from your computer. Bass Prism keeps a
      copy, so it stays in the list;
    - **Browse TONE3000**: pick one online, see [Cabinet IRs from TONE3000](#cabinet-irs-from-tone3000).
  - The name of the loaded IR is shown under CAB ("no IR loaded" when there is none).
    **Right-click** IR, or the name, to take the cabinet out.
  - **ON** (yellow light) switches the cabinet on or off.
  - **LOW THRU** (blue light): off = only Mid and High go through the cabinet and Low stays clean;
    on = all three bands go through it. This can make it a little louder, because many cabinets add bass.
  - Loudness is matched automatically, so a new file does not jump in volume, and switching makes no clicks.
    There is no added latency.
  - Any common WAV file works (16, 24 or 32-bit, float, mono or stereo, any sample rate).
    Only the first 2048 samples are used (about 43 ms at 48 kHz), which is plenty for a speaker cabinet.
  - With no file loaded, or with ON off, Bass Prism sounds exactly as it does without a cabinet.
  - Your project remembers *where* the IR is, not the file itself. Files you pick are copied to the folder below,
    so moving the original does no harm. If the IR is missing, the pedal shows "IR file not found" and plays
    without a cabinet. If a file is not a WAV file, it shows "IR not loaded".
  - Your own IRs are in this folder. Put .wav files there yourself to add many at once, or delete the ones you
    no longer want:
    - Windows: `%APPDATA%\HLG Audio Labs\Bass Prism\IRs\`
    - macOS: `~/Library/Application Support/HLG Audio Labs/Bass Prism/IRs/`
    - Linux: `~/.local/share/hlg-audio-labs/bass-prism/IRs/`

  <img src="docs/ir-menu.jpg" alt="The menu of the IR button: a list of IRs, then Browse your files and Browse TONE3000" width="340">

- Click the footswitch to bypass. The blue light is on when Bass Prism is working.
- Drag the window corner to make it bigger or smaller; it keeps the pedal's shape.

## Cabinet IRs from TONE3000

[TONE3000](https://www.tone3000.com) is a free online library of tones made and shared by players, with
a huge choice of speaker cabinet IRs. Bass Prism is connected to it, so you can try a new cabinet in seconds.

<p align="center">
  <img src="docs/tone3000-loaded.jpg" alt="The pedal with a cabinet IR from TONE3000 loaded: at the top right a block with the tone's picture, the T3K mark, its name, Cab and IR, and its creator" width="340">
  <img src="docs/tone3000-details.jpg" alt="The tone details window: TONE3000 logo, picture, name, creator, licence, description, a MODEL list of every IR in the tone, and the buttons View on TONE3000, Browse TONE3000 and Sign out" width="340">
  <br><em>A cabinet IR from TONE3000 loaded in the pedal, and its details window (example tone).</em>
</p>

1. Click **IR**, then **Browse TONE3000**. The first time, a welcome window opens: click **Continue**.
2. Your web browser opens TONE3000, showing cabinet IRs only. Sign in (free) and pick a cabinet.
3. Your browser asks to open **Bass Prism Link**: allow it.
4. The IR downloads and loads into the CAB section. A block at the top right shows the tone's picture,
   name, kind and creator, and the IR joins the list in the IR menu. The block fades out 5 seconds after the mouse
   leaves it. Point at its place (top right) to see it again.

- **Click the block** for the tone's details: creator, licence, description, and the **MODEL** list with every
  IR in that tone (many have several microphones or positions). Click one to switch. **Sign out** forgets your
  TONE3000 sign-in on this computer.
- Your project remembers the IR, like any other cabinet file. The downloaded IRs are kept here:
  - Windows: `%APPDATA%\HLG Audio Labs\Bass Prism\TONE3000\`
  - macOS: `~/Library/Application Support/HLG Audio Labs/Bass Prism/TONE3000/`
  - Linux: `~/.local/share/hlg-audio-labs/bass-prism/TONE3000/`
- Open the project on another computer and the block says **Not on this computer: click to get it**.
  One click (and a sign-in, if needed) downloads it again.
- **Bass Prism Link** is the small helper that brings the sign-in back from your browser to the pedal.
  The Windows and Mac installers set it up. With the zip downloads: on Windows, double-click
  `bass-prism-link.exe` once (keep it where it is); on Mac, see `INSTALL.txt`. Linux sets it up by itself.
- Only the IRs you pick are downloaded. Each IR stays the work of its creator, under the licence shown in the
  details window; please respect it. Powered by [TONE3000](https://www.tone3000.com).

## Download and install

**[Download the latest version here](https://github.com/danimourinho/bass-prism-desktop/releases/latest)**: the files
are at the bottom of that page, under **Assets**. You do not need a GitHub account.

- **Windows:** download the file ending in `-Setup.exe` and run it.
  It puts the VST3 (and, if you keep it ticked, the CLAP) in the standard plugin folders.
  To remove Bass Prism later, use Windows' *Add or remove programs*.
  The installer is not code-signed, so Windows may say "Windows protected your PC":
  click **More info**, then **Run anyway**.
- **macOS:** download the file ending in `.pkg` and open it.
  It puts the VST3 (and, if you keep it ticked, the CLAP) in /Library/Audio/Plug-Ins for all users.
  The installer is not notarised by Apple, so the first time macOS will refuse to open it:
  click **Done**, open **System Settings > Privacy & Security**, scroll down and click **Open Anyway**
  next to the Bass Prism message, then open the installer again.
  (On macOS 14 or older you can also right-click the installer and choose **Open**.)
  To remove Bass Prism later, delete `/Library/Audio/Plug-Ins/VST3/bass-prism.vst3` and
  `/Library/Audio/Plug-Ins/CLAP/bass-prism.clap`, and the folder
  `/Library/Application Support/HLG Audio Labs/Bass Prism` (Bass Prism Link).
- **Windows, for 32-bit music programs:** download the file ending in `-Windows-32bit.zip`.
- **Linux** (or Windows / macOS without an installer): download the `.zip` for your system. Each zip has an `INSTALL.txt` with the steps.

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

The TONE3000 logo and T3K mark belong to TONE3000 and are not covered by the MIT licence. The notices of the
free components inside Bass Prism are in [THIRD-PARTY.txt](THIRD-PARTY.txt), which comes with every download.
