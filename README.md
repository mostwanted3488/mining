# MINING

**by BUYORBEALOSER**

A playable VST3 instrument: 145 sounds (pads, pianos, electric pianos, mallets, bells, plucks, strings, choirs, brass, leads, basses, organs, winds, shimmers, drones, textures and arps). Every sound is a pixel-art block that a floating diamond pickaxe strikes on each note.

## Install

Download the zip for your system from the latest **Release** (one zip, unzip once, it contains an INSTALL.txt):

| System | File | Contents |
|---|---|---|
| macOS 11 or later (Apple Silicon + Intel) | `MINING-mac.zip` | `MINING.vst3`, `MINING.component` (AU), `MINING.app` (Standalone) |
| Windows 10/11 64-bit | `MINING-windows.zip` | `MINING.vst3`, `MINING.exe` (Standalone) |

Pro Tools (AAX) is not supported.

## Controls

- **Sound browser**: click the sound name, search by sound, block or category, arrows + Enter to pick.
- **SOUND**: Attack, Release, Cutoff, Reso · **PLAY**: Motion, Glide, Bend range, Velocity · **FX**: Chorus, Delay, Space, Volume.
- **ARP**: On, Latch, Host Sync, Mode (Up, Down, Up/Down, Random, Played, Chord), Rate (1/4 to 1/32 with triplets), Octaves, Gate, Swing, BPM. Arp blocks load their own pattern.
- **MONO** + **GLIDE** for legato slides. Mod wheel adds vibrato and filter movement, sustain pedal and pitch bend are supported.

## Build

GitHub Actions builds macOS and Windows on every push (`.github/workflows/build.yml`). Locally: `cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --target MINING_VST3`.

`docs/preview.html` is the browser preview the plugin was designed from.
