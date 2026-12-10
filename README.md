# Kaigen Phantom

![Kaigen Phantom editor](docs/images/banner-main.png)

**A wavelet resynthesis effect for bass and low-end material.**
Phantom listens to the low band of your audio, detects its pitch, and rebuilds
it from harmonics you shape yourself — while everything above the crossover
passes through untouched. Two complete engines, a morph crossfader, a
MIDI-playable sampler, macro modulation and 54 factory presets are built in.

- **Format:** 64-bit VST3 audio effect (+ standalone app)
- **Platform:** Windows is the primary target (macOS can be built from source)
- **Current release line:** 0.9.0 RC1

---

## What it actually does

Most bass tools are EQ, saturation or a sub oscillator. Phantom is a
**resynthesizer**:

```
                    ┌──────────────────────────── rebuilt band ───┐
 input ──► crossover ─► pitch detector ─► harmonic engine H1–H8 ─► envelope ─► filters ─┐
                    │                                                                  ├─► ghost mix ─► binaural/stereo ─► reverb ─► output
                    └──────────── high band passes through ─────────────────────────────┘
```

- **Crossover** decides where the processing starts. Below it, Phantom
  analyses and rebuilds; above it, your original signal is untouched.
- **The pitch detector** follows the fundamental of the low band, so the
  rebuilt band is always in tune with the source.
- **The harmonic engine** builds the low band from H1 (the fundamental) and
  H2–H8 (harmonics). The recipe wheel is where you draw that harmonic mix.
- **The envelope follower** makes the rebuilt band follow the dynamics of
  the input, so it plays with you instead of sitting on top.
- **Ghost** blends the rebuilt band back against the dry band:
  *Replace* (wet replaces dry), *Combine* (dry + wet) or *Phantom Only*
  (dry muted).

Because the low band is *rebuilt*, not just distorted, you can remove mud,
add a missing fundamental, turn a bass into a pad, or make a sound that
wasn't there at all.

### Two engines, two characters

Each engine has:

- **EFFECT mode** — a continuous-phase harmonic shaper that adds H2–H8 to the
  detected pitch. Tight, musical, good for bass and keys.
- **RESYN mode** — rebuilds each detected *waveset* from scratch. This
  unlocks H1, Sub, Gate, Wavelet Length, Punch and upward expansion, and is
  where drones, pads and glitchy textures come from.

Engine **A** and engine **B** run in parallel with independent parameters.
**LINK** mirrors edits to both. **Morph** crossfades A into B, so one preset
can be two sounds blended by a knob (or automated from your DAW).

---

## Use cases

### 1. Make a bass guitar sound bigger without more mud

1. Load **Sub Foundation** (Factory → Bass) on a DI bass track.
2. Set **Crossover** just below the lowest note you play (~35–40 Hz for
   low E).
3. Use **Ghost** in *Combine* around 40–60% so the finger noise and pick
   attack survive.
4. Add H2/H3 on the wheel for warmth before reaching for more sub.

Why it works: the harmonics are generated from the *detected pitch* of the
low band, so they reinforce the note instead of smearing it.

### 2. Design a synth sub / 808 from any source

1. Set mode to **RESYN**, Crossover low (~80 Hz), Ghost to *Phantom Only*.
2. Pull H2–H8 down and push **H1** and **Sub** up.
3. Slow the tracking speed until the pitch stops wobbling on slides.

You now have a clean, phase-locked sub layer that follows the input.

### 3. Turn a sustained source into a pad or drone

1. Use a long note (synth, guitar, voice, sample).
2. Set **RESYN**, raise Crossover so more of the signal is rebuilt.
3. Push **Envelope Attack** to 200–800 ms and **Release** to 800–1500 ms.
4. Pick an airy recipe (H2 + H4 + H6), widen stereo, add reverb.

Start from **Warm Poly Pad** or **Cathedral Drone**.

### 4. Add weight to a kick or low percussion

1. Crossover ~60–90 Hz, *Combine* mode with modest Ghost.
2. Short envelope attack, fast release.
3. Try **Low Rider** or **Dub Weight** and trim **Out** so peaks don't clip.

### 5. Sound design / texture generation

- **Ghost Whistle**: a high gate and almost no harmonics leave only the
  strongest wavesets passing → whistling artifacts.
- **Bit Rot**: square shaping, skipping and a narrow duty cycle destroy the
  input in a musical way.
- **Stutter Study**: 30% wavelet length + gate chops the signal into
  rhythmic fragments.
- Automate **Morph** between a clean and a destroyed engine for builds.

### 6. Use the sampler as a MIDI instrument

1. Load a one-shot or loop in the sampler strip.
2. Set **Input Source** to *Sampler*.
3. Play MIDI: slicing, reverse, loop crossfade, complex warp, quantize and
   fixed velocity are all in the strip.
4. The harmonic engine processes the sampler, so you can play a sample
   *through* Phantom's resynthesis.

### 7. Perform with two engines

Build a clean bass on **A**, switch to **B** and make an aggressive version,
then ride **Morph** (the morphed slot at the bottom) or automate it. Bind
macros to parameters in the **MATRIX** for hands-on control.

### 8. Organise a preset library

Factory presets ship inside the plugin. Anything you save goes to the
**User** pack; any folder dropped into the presets directory becomes a pack.
Favorites, search, pack covers and descriptions are all in the browser
(`|||` in the top bar).

---

## Quick start

1. Insert Phantom on a bass track.
2. Open the preset browser and load **Sub Foundation**.
3. Play; watch the pitch display under the wheel.
4. Set the Crossover just below your note.
5. Drag one wheel spoke, then lower **Ghost**.

Full walkthrough: [`docs/TUTORIAL.md`](docs/TUTORIAL.md).

---

## The interface at a glance

| Region | What's there |
|---|---|
| Top bar | Preset library, A/B/LINK tabs, EFFECT/RESYN, bypass, help (`?`), settings, advanced chevron |
| Recipe wheel | H2–H8 spokes, six built-in recipes, three Custom slots, pitch/preset OLED |
| Ghost card | Amount, Ghost mode, Crossover, Strength |
| Filter card | LPF / HPF on the synth band, link, slope (−6/−12/−24 dB) |
| Harmonic Engine | Saturation, Shape, Skip |
| Levels | Input gain (+ Auto), Reverb send + source, Output gain, meters |
| Advanced card | Wavelet length, gate, H1, sub, min/max waveset, tracking, punch, boost, envelope, binaural, **RESET** |
| Visualizers | Spectrum (input/output/synth), oscilloscope, pitch, level readouts |
| Sampler strip | Sample load, waveform, start/end, slices, reverse, warp, quantize, ADSR |
| Modulation panel | Macros 1–4, Morph slot, SLOTS/MATRIX views |

The **?** button in the top bar replays the guided tour at any time.

---

## Presets and packs

- **Factory** (read-only, ships inside the binary, 54 presets),
  **User** (your saves), and any folder you add under the presets directory.
- A preset stores the whole plugin state, plus name/type/designer/description.
- Favorites persist in a separate index so they work even for read-only packs.
- Location: `%APPDATA%\Kaigen\KaigenPhantom\Presets\`.

Browse the shipped library in [`docs/PRESET_LIBRARY.md`](docs/PRESET_LIBRARY.md).

---

## Modulation

- **Macros 1–4** are drag-to-set sources (host-automatable).
- Open **MATRIX** to route any macro to any parameter with a depth.
- The **Morph** slot crossfades engine A into B.
- LFO and Random slots are placeholders for a future update.

---

## Tips and troubleshooting

| Symptom | First fix |
|---|---|
| Thin / hollow | Raise H1, then H2/H3 |
| Stuttering on soft notes | Lower Gate |
| Crackle on attacks | Lower Boost Amount, raise Boost Threshold |
| Gritty on transients | Lower Tracking Speed |
| Pitch drifts on low notes | Raise Crossover |
| Choppy silences | Raise Wavelet Length |
| Muddy low end | Lower Sub and Crossover |
| No sampler sound | Set Input Source to Sampler and load a sample |

Deeper guidance: [`docs/sound-design-guide.md`](docs/sound-design-guide.md).

---

## Install (Windows)

Download the installer from the
[Releases page](https://github.com/kaislate/kaigen-phantom/releases) and run
`KaigenPhantom-<version>-Windows-x64-Setup.exe` with your DAW closed. It
installs the VST3 into `C:\Program Files\Common Files\VST3`, with optional
standalone app and documentation. Portable zips are on the same release.

Pre-release installers are unsigned, so SmartScreen may warn
("More info" → "Run anyway"). The plugin binaries are Authenticode-signed
with Kaigen's certificate, which Windows does not trust yet.

---

## Build

Requirements: CMake ≥ 3.22, a C++20 compiler and Git (JUCE and Catch2 are
fetched automatically; `third_party/signalsmith-stretch` is a submodule).

```powershell
git submodule update --init --recursive
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Designer builds with pack-authoring tools: add `-DDEVELOPER_MODE=ON`.

macOS must be built on macOS (JUCE cannot cross-compile to it). The
`Build macOS installer` GitHub Actions workflow does it on a macOS runner and
packages a `.pkg`; locally, `installer/macos/build_macos_pkg.sh` does the
same. Windows packaging uses `installer/windows/KaigenPhantom.iss`
(Inno Setup).

### Release signing

Signing is wired through CMake but off by default. Point it at a certificate
as a PFX or by thumbprint of a store certificate:

```powershell
$env:KAIGEN_SIGN_PASSWORD = "..."   # optional; prefer an unprotected PFX or a store cert
cmake -S . -B build -DKAIGEN_SIGN_CERT=C:/secrets/kaigen.pfx
# or: -DKAIGEN_SIGN_THUMBPRINT=<sha1-thumbprint>
cmake --build build --config Release
```

While signing is enabled the post-build copy into the VST3 folder is
disabled, so an unsigned copy can never leak in; the signed bundle stays
under `build/KaigenPhantom_artefacts/Release/VST3`.

### Update checking

The in-app updater (Settings → UPDATES) is user-initiated and verifies an
HTTPS manifest, the download's SHA-256, and (when configured) a CMS signature
from Kaigen's pinned certificate. Configure with
`-DKAIGEN_UPDATE_MANIFEST_URL=...` and
`-DKAIGEN_UPDATE_SIGNER_THUMBPRINT=...`. See
[`docs/UPDATE_SYSTEM.md`](docs/UPDATE_SYSTEM.md).

---

## Docs

| Document | Contents |
|---|---|
| [docs/TUTORIAL.md](docs/TUTORIAL.md) | Hands-on walkthrough and control reference |
| [docs/PRESET_LIBRARY.md](docs/PRESET_LIBRARY.md) | Every factory preset, explained |
| [docs/sound-design-guide.md](docs/sound-design-guide.md) | Getting clean, musical results |
| [docs/PRESET_SYSTEM.md](docs/PRESET_SYSTEM.md) | Saving, browsing and organizing presets |
| [docs/UPDATE_SYSTEM.md](docs/UPDATE_SYSTEM.md) | Update manifest, signing and release steps |
| [docs/CODEBASE_ANALYSIS.md](docs/CODEBASE_ANALYSIS.md) | Architecture review and roadmap |
| [CHANGELOG.md](CHANGELOG.md) | Release notes |

---

## Repository layout

```
Source/
  PluginProcessor.*      audio processor, APVTS, state save/load
  UI/                    editor: panels, widgets, visualizers, tutorial
  Engines/               per-engine DSP (split, detect, synthesize, shape)
  DSP/                   reverb, sampler, MIDI preprocessing
  Modulation/            macros, routing table, modulation engine
  Pack/                  .kaipack import/export
  Update/                update manifest check + verified download
  FactoryPacks/          embedded factory preset packs
installer/               Windows (Inno Setup) and macOS packaging
tests/                   Catch2 suites
tools/                   developer scripts (preset generator, manifest signing)
docs/                    guides and design notes
third_party/             signalsmith-stretch submodule
```
