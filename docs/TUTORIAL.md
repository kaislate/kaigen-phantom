# Kaigen Phantom — Tutorial

A hands-on walkthrough of the plugin, from first insert to advanced sound
design. The in-editor tour (the **?** button in the top bar) covers the same
material interactively; this document goes deeper and is meant to be kept
open beside your DAW.

---

## 1. Quick start (5 minutes)

1. Insert **Kaigen Phantom** on a bass track (or any low-frequency source).
2. Open the preset browser (`|||` in the top bar) and load
   **Sub Foundation** from the Factory pack.
3. Play a sustained note. Watch the pitch OLED under the recipe wheel: it
   shows the detected fundamental.
4. Turn **Crossover** until it sits just below the note you are playing
   (e.g. ~40 Hz for a low E on bass). Everything below it is rebuilt; the
   rest passes through untouched.
5. Turn **Ghost** down to blend the original band back in.
6. Move one wheel spoke. The sound changes immediately, and the recipe
   indicator switches to **Custom**.

That is the whole plugin in one loop: **detect → rebuild → blend**.

---

## 2. The mental model

Phantom is not a distortion or a filter. It is a **resynthesizer**:

```
low band ─► pitch detector ─► harmonic oscillator (H1…H8) ─► envelope ─► filters
high band ────────────────────────────────────────────────────► pass-through
low band (dry) ─────────────────┐
                                ├─► Ghost mix ─► output
harmonic oscillator ────────────┘
```

- **Crossover** decides which part of the signal is analysed and rebuilt.
- **Recipe** (H2–H8, plus H1 in RESYN) decides what the rebuilt band is made
  of.
- **Ghost** decides how much of the rebuilt band replaces, adds to, or
  replaces entirely the dry band.
- **Envelope** makes the rebuild follow the input's dynamics.
- **Filters** shape only the synthesized harmonics, never the dry signal.
- **Two engines + Morph** let you build two versions and crossfade.

If a preset sounds wrong on your source, it is almost always the
**Crossover** (too low → detector confused by subsonic content; too high →
too much of your midrange is being rebuilt) or **Ghost** (too wet → attack
lost).

---

## 3. The interface, region by region

### Top bar

| Control | What it does |
|---|---|
| `|||` | Opens the full preset browser (search, packs, favorites, previews). |
| Preset pill | Opens the quick preset picker. The heart favorites the current preset; `*` means unsaved changes. |
| `▲ ▼` | Previous / next preset. |
| Save glyph | Saves the current state as a User preset (name, type, description). |
| `A / B / LINK` | Which engine the editor shows. LINK mirrors edits to both engines. |
| `EFFECT / RESYN` | The active engine's synthesis mode. |
| Bypass | Passes audio through untouched. |
| `?` | Opens the guided tour (also shown on first run). |
| Gear | Settings: binaural mode/width, envelope source, MIDI trigger/gate, pack animations. |
| Chevron | Opens the advanced controls card. |

### Left panel

- **Recipe wheel** — the seven spokes are H2…H8. Drag a spoke, or click a
  name (Warm / Aggr / Hollow / Dense / Stable / Weird) to load a recipe.
  The three **Custom** slots store your own recipes; the pills under the
  wheel save, load and clear them.
- **Ghost card** — Amount, mode (Replace / Combine / Phantom Only),
  Crossover, Strength.
- **Filter card** — LPF and HPF for the synth output, a link button to move
  both together, and the slope selector (−6 / −12 / −24 dB/oct).

### Right panel

- **Harmonic Engine** — Saturation (post-synthesis drive), Shape (sine →
  square waveshaping), Skip (use every Nth waveset).
- **Stereo** — Width of the synthesized signal.
- **Levels** — In gain (and Auto), Reverb send + source, Out gain, and
  IN/OUT meters.
- **Advanced card** (chevron) — Wavelet Length, Gate, H1, Sub, Min/Max
  Waveset, Tracking Speed, Punch, Boost, Envelope attack/release, Binaural.
  The card's **RESET** pill restores this engine's advanced defaults; it
  needs two clicks ("SURE?") so it can't fire by accident.
- **Visualizers** — Spectrum (input / output / synth-only overlay), the
  sampler strip, pitch display, oscilloscope and level readouts.

### Bottom panel

- **MODULATIONS / MATRIX** toggle the modulation views.
- **Macros 1–4** are drag-to-set sources; **Morph** crossfades A→B.
- In MATRIX view, route any macro to any parameter and set a depth.

---

## 4. Guided walkthroughs

### A. Bass guitar that keeps its attack

Goal: thicker low end without losing finger/pick detail.

1. Load **Finger Round** (Factory → Bass).
2. Set Crossover just under the open string you play most (~35–40 Hz for low E).
3. Lower **Ghost** to taste (30–50%). You should hear the attack return.
4. Raise **H1** in the advanced card if the fundamental feels weak; raise
   **H2/H3** for warmth.
5. If soft notes crackle, lower **Gate**; if the sound stutters, lower
   **Tracking Speed** a little.

### B. Synth bass that needs grit

1. Load **Pick Growl**.
2. Sweep **Shape** up until the tone starts to buzz, then back off.
3. Raise the LPF to keep the bite; drop it to make it darker.
4. Optional: open the advanced card and add a little **Boost Amount** for
   transient emphasis.

### C. A pad from any sustained source

1. Set mode to **RESYN**.
2. Set Crossover high (200–400 Hz) so a wider band is rebuilt.
3. Push **Envelope Attack** to 200–800 ms and **Release** to 800–1500 ms.
4. Choose a sparse, airy recipe (H2 + H4 + H6), add **Sub** if it feels thin.
5. Add reverb (Levels card) and widen **Stereo** / set Binaural to Spread.
6. Try **Warm Poly Pad** or **Wide Strings** as starting points.

### D. Sampler as an instrument

1. In the sampler strip, load a one-shot or loop.
2. Set **Input Source** (sampler strip) to **Sampler**.
3. Play MIDI. Root note, loop, start/end, reverse, warp and quantize are in
   the strip; slices are detected automatically (toggle Auto-Slice for
   manual work).
4. The harmonic engine now processes the sampler, so you can play a sample
   *through* the resynthesis.

### E. Two sounds in one: morphing

1. On tab **A**, dial a clean, round bass.
2. Switch to **B** and dial an aggressive, filtered version (or load a
   different preset while on B... note that loading a preset replaces the
   whole state, so build B by editing instead).
3. Set **Morph** to taste, or automate it from your DAW.
4. LINK is for making both engines identical; Morph is for making them
   different.

---

## 5. Control reference (short form)

### Source / detection

| Control | Effect |
|---|---|
| Crossover | Frequency split between rebuilt and passed-through bands. |
| Tracking Speed | How fast the pitch estimate follows the input. Slow = stable, fast = responsive but gritty on transients. |
| Min/Max Waveset | Period bounds in samples; limits the detectable pitch range. |
| Gate | RESYN only: minimum wavelet energy before synthesis. Just above the noise floor. |

### Recipe / synthesis

| Control | Effect |
|---|---|
| H2…H8 | Harmonic amplitudes of the rebuilt band. |
| H1 | RESYN only: the fundamental reconstruction. Your anchor for fullness. |
| Sub | One octave below the fundamental. |
| Shape (Step) | Sine → square waveshaping. |
| Saturation | Post-synthesis harmonic drive. |
| Skip | Uses every (N+1)-th waveset; grittier, more rhythmic. |
| Wavelet Length | How much of each cycle plays before the next; shorter = more rhythmic/choppy. |
| Duty / Push | Pulse width of the shaped waveform. |

### Blend / dynamics

| Control | Effect |
|---|---|
| Ghost | Amount of rebuilt band mixed in. |
| Ghost Mode | Replace (wet replaces dry), Combine (dry + wet), Phantom Only (dry muted). |
| Strength | Scales the synthesized harmonics. |
| Punch / Boost | Transient emphasis and upward expansion. |
| Env Attack/Release | How the rebuilt amplitude follows the input. |

### Output / space

| Control | Effect |
|---|---|
| LPF / HPF | Filters on the synth band only. |
| Slope | Filter steepness. |
| Stereo Width | Widens the synth signal. |
| Binaural | Spread (M/S-style width) or Voice-Split (eight decorrelated voices panned across the field, works on mono sources too). |
| Reverb | Global send; source Post or Phantom-only. |
| In / Out gain | Level trims. Auto input gain targets −12 dBFS for detection. |

---

## 6. Presets, packs and favorites

- **Packs**: `Factory` (read-only, ships with the plugin), `User` (your
  saves), plus any folder you drop into the presets directory.
- **Favorites** live in `favorites.index` and work even for read-only packs.
- **Saving**: the save dialog stores name, type, designer and a description.
  Write the description as a note to your future self ("E string, crossover
  38, ghost 40").
- **Sharing**: packs can be exported as `.kaipack` archives (designer builds)
  and imported from the browser.

Factory library: 54 presets with explanations in
[`docs/PRESET_LIBRARY.md`](PRESET_LIBRARY.md).

---

## 7. Troubleshooting

| Symptom | First fix |
|---|---|
| Thin / hollow | Raise H1, then H2/H3. |
| Stuttering on soft notes | Lower Gate. |
| Crackle on attacks | Lower Boost Amount, raise Boost Threshold. |
| Gritty on transients | Lower Tracking Speed. |
| Pitch drifts on low notes | Raise Crossover. |
| Choppy silences | Raise Wavelet Length toward 100%. |
| Muddy low end | Lower Sub and Crossover. |
| No sampler sound | Set Input Source to Sampler and load a sample. |
| Preset sounds nothing like its name | Check Crossover vs your source's pitch, and Ghost mode. |

More in [`docs/sound-design-guide.md`](sound-design-guide.md).

---

## 8. Where to go next

- [`docs/sound-design-guide.md`](sound-design-guide.md) — clean-sound
  deep dive.
- [`docs/PRESET_LIBRARY.md`](PRESET_LIBRARY.md) — every factory preset,
  explained.
- [`docs/CODEBASE_ANALYSIS.md`](CODEBASE_ANALYSIS.md) — architecture and
  roadmap notes for contributors.
