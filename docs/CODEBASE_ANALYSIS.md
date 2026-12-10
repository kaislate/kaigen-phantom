# Kaigen Phantom — Codebase Analysis (2026-12)

A whole-repo review of `kaigen-phantom`: what it is, what is strong, what is
fragile, and what to do next. Findings are grouped by impact. File references
are relative to the repo root.

---

## 1. What the product is

Kaigen Phantom is a **dual-engine, low-band wavelet resynthesis effect** for
bass and low-frequency material, built on JUCE 8 (C++20). It also contains a
MIDI-playable sampler, a macro modulation matrix, a preset/pack library, and a
single-knob reverb.

Core signal path (`Source/PluginProcessor.cpp`, `Source/DualEngineHost.cpp`):

```
input ──► engine-input switch (Input / Sidechain / Sampler)
      ──► Engine A ─┐
      ──► Engine B ─┤─► morph crossfade ─► reverb send ─► output
                      │
Each engine: LR4 bass/high split ─► zero-crossing pitch detect ─►
             harmonic synth (H1–H8) ─► envelope ─► filters ─►
             ghost mix ─► binaural/stereo width
```

- Two complete engines (A/B) with independent parameter sets (`a_*` / `b_*`)
  and a morph crossfader.
- Two synthesis modes per engine: **Effect** (continuous-phase harmonic
  shaper, H2–H8) and **RESYN** (per-waveset resynthesis with H1, sub, gate,
  upward expansion, punch).
- Sampler source with slicing, reverse, crossfade looping, quantize, fixed
  velocity, and Signalsmith Stretch warp.
- Presets are XML ValueTrees (`.fxp`) containing the full APVTS state plus a
  `<Metadata>` child; packs are folders (or embedded binary packs), with
  favorites in a separate `favorites.index`.

Size: ~21k lines of C++ across 147 first-party source/test files (the
WebView editor was removed for the 0.9.0 release line; native is the only
UI). A build was verified from a clean tree during this review.

---

## 2. Architecture assessment

**Strong points**

- The APVTS is the single source of parameter truth, and the audio thread
  reads pre-cached `std::atomic<float>*` pointers for most hot parameters.
- The DSP split between `PhantomEngine` (one engine) and `DualEngineHost`
  (two engines + morph) is clean and testable without a host.
- The modulation routing table uses copy-on-write snapshots, which is the
  right shape for message-thread mutation + audio-thread reads.
- The preset format is self-describing and migratable (`PresetMigration`),
  and the pack system degrades gracefully (Factory/User always exist).
- Tests are real: Catch2 suites cover the engines, migration, morph,
  modulation, sampler and pack archive.

**Structural risks**

- **One UI now.** The WebView editor (`Source/WebUI` + `PhantomEditor`) was
  removed for 0.9.0; the native editor is canonical. Historically the
  duplication was the largest maintenance liability, and the dead path had
  already drifted (no tutorial, no sampler UI, unwired controls). Keeping
  the shared logic in the processor is what made the deletion safe.
- **No CI configuration** in the repo; the build matrix lives outside.

---

## 3. Correctness bugs (ranked)

> Snapshot from the review. Several items were fixed on the
> `fix/pre-release-hardening` branch (0.9.0): the preset-load clobber, the
> fixture root type, pack-import traversal, stuck sampler notes, stale ADSR
> rate, stale filter state on slope switch, the binaural Voice-Split stub,
> the active-engine mismatch, duplicate routings and the release-build
> `findCached` null dereference. Items without a fix (choice-parameter
> modulation, reverb decorrelation, oversized-block warp allocation) remain
> backlog. See §11.

### Preset / state

1. **Preset load clobbered authored harmonics (fixed in this pass).**
   `replaceState()` replays every parameter; `recipe_preset` fired
   `applyRecipePreset`, overwriting the preset's stored H2–H8 with a built-in
   table or a user Custom slot. Fixed by guarding recipe listeners during
   load and centralising the path in `PhantomProcessor::loadPreset()`
   (`Source/PluginProcessor.cpp`), used by every UI call site.
2. **Factory preset fixture used the wrong root type** (`KaigenPhantomState`
   vs the production `PHANTOM_STATE`), so the embedded-pack load test only
   proved that a fixture loads into an APVTS configured to match the fixture.
   Fixed in this pass (`tests/fixtures/FactoryPacksTest/TestPack/Empty.fxp`
   and the two tests).
3. **Pack import path traversal** (`Source/Pack/PackArchive.cpp:55-83`): the
   pack name comes from the archive's first path segment without validation.
   An archive containing `./pack.json` yields pack name `.` and, with
   overwrite enabled, `deleteRecursively()` can wipe the whole presets root;
   `../x` can delete outside it. Extraction also unzips every entry rather
   than only the pack's, and there are no size limits (zip-bomb risk), no
   staging (a corrupt archive destroys the old pack), and the exported zip is
   collected into itself if it lives inside the pack folder.
4. **Embedded factory packs are re-parsed on every rescan**
   (`Source/PresetManager.cpp:335`), and each preset file is parsed twice at
   scan time (metadata + preview, `PresetManager.cpp:140/296`). Cheap now,
   wasteful with a large library.

### Audio engine

5. **Skip count is off by one and contradicts its documentation**
   (`Source/Engines/ZeroCrossingSynth.cpp:175`, `WaveletSynth.cpp:243`):
   the period spans `skip+1` crossings; the APVTS range is 0–8 with default 0,
   while headers claim "Skip=1 (default)" and "0 = muted".
6. **Anti-alias fade uses the unclamped period**
   (`WaveletSynth.cpp:353`, `ZeroCrossingSynth.cpp:232`), so with skip > 1
   harmonics that actually alias are not attenuated.
7. **Stuck MIDI notes in the sampler preprocessor**
   (`Source/DSP/SamplerMidiPreprocessor.cpp:37-48`): note-ons drained from the
   previous block are not registered in `placedThisBlock`, so a same-block
   note-off can overtake them.
8. **Sampler ADSR sample rate is stale** (`PhantomSampler.cpp:75`): set only
   in `startNote`, never in `prepareToPlay`, so envelope times are wrong after
   a sample-rate change without a new note.
9. **Audio-thread allocation in the warp path** (`PhantomSampler.cpp:128-135`)
   when the host sends a block larger than the prepared maximum.
10. **Filter-slope switching keeps stale IIR state**
    (`Source/Engines/PhantomEngine.cpp:155-166`) → clicks on 24→12→24.
11. **Binaural Voice-Split is a stub** (`BinauralStage.cpp:27`); the
    `voicePans` API is dead. The "Spread" mode is a plain M/S widener that
    duplicates the stereo-width stage right next to it.
12. **Single-knob reverb**: early diffusion is duplicated rather than
    decorrelated between L/R (identical coefficients, `SingleKnobReverb.cpp:271-297`),
    input is mono-summed despite the stereo claim (`:256`), and the loop tap
    is one sample long (`:226` vs `:368`).

### Modulation / host

13. **`DualEngineHost::getActiveEngine()` is hard-wired to engine A**
    (`DualEngineHost.h:41`) although the UI has A/B tabs. Pitch display,
    oscilloscope synth trace and the recipe display disagree about which
    engine is "active" (`PluginProcessor.cpp:633`, `Oscilloscope.cpp:73`,
    `PitchDisplay.cpp:97`).
14. **Modulating choice/integer parameters is undefined behavior-ish**
    (`ModulationEngine.cpp:97-111`): depth is added in raw value units,
    ignoring skew and interval; fractional indices are truncated downstream.
15. **Duplicate routings** are accepted (`ModulationEngine.cpp:24-34`) but
    only the first match can be edited (`:51-68`).
16. **Null dereference in release builds**: `findCached()` returns an empty
    entry after `jassertfalse` (`DualEngineHost.cpp:84`), then
    `baseAtom` is dereferenced (`:183`).

### UI

17. **Advanced toggle desync**: the top-bar chevron is bound to
    `advanced_open`, but `RightPanel`'s Advanced section ignores that parameter
    (`RightPanel.cpp:92`), so the chevron does nothing.
18. **Engine B retarget gaps**: `RecipeWheel` and `RecipeSlotPills` stay on
    `a_*` (`LeftPanel.cpp:21-26`); the settings MIDI toggles stay on `a_*`
    (`SettingsOverlay.cpp:72`).
19. **Preset dropdown does not scroll** (`PresetDropdown.cpp:275`), so rows
    past the 320 px card are unreachable.
20. **`HeaderButton` acts on mouse-down** (`HeaderButton.cpp:207`) with no
    drag-off cancellation → accidental bypass/settings toggles.
21. **No accessibility or keyboard support** in the native UI: custom
    controls never expose an accessibility handler or accept focus.

---

## 4. Real-time safety findings

| Where | Issue |
|---|---|
| `ModulationEngine.h/.cpp` | `std::atomic<std::shared_ptr<...>>` is **not lock-free on MSVC** (spin lock). The audio thread loads it per routing and can free the retired vector. |
| `DualEngineHost.cpp:244-248` | Five string-keyed APVTS lookups per block (heap-allocating `juce::String`) despite the "zero lookups" cache design. |
| `DualEngineHost.cpp:270-294` | Scratch buffers and the phantom-only mix are resized on the audio thread if the host block exceeds the prepared size; the same buffers are also read by UI accessors (unsynchronised). |
| `PhantomEngine.cpp:338` | `phantomOnlyBuf.setSize(..., avoidReallocating=false)` every block. |
| `PhantomEngine.cpp:360` | Sidechain is indexed up to `n` without checking its length. |
| `SamplerMidiPreprocessor.cpp:73/97/118` | `push_back` / `MidiBuffer::addEvent` can grow past reserved capacity. |
| `PhantomSampler` | `loadSample/clearSample` lock the Synthesiser from the message thread while the audio thread locks too (priority inversion, bounded). |
| `PluginProcessor::setEngineFocus` | `noexcept` but calls `MessageManager::callAsync` (allocates). |

The wait-free sampler slice-table handoff and the allocation-free reverb
`process()` are good counterexamples and worth keeping as patterns.

---

## 5. Performance opportunities

Audio thread:

- One routing-snapshot load per engine per block + a routing-count fast path
  (currently ~76 shared-pointer loads/block); resolve `Modulator*` at snapshot
  build time instead of a linear search + string compare per routing.
- Cache `morph_amount/curve/levels/bypass` raw pointers at construction
  (`DualEngineHost.cpp:244`).
- Replace `findCached()`'s 40-entry linear pointer scan with an index
  (`DualEngineHost.cpp:76`).
- Process engine A in place in `buffer` and crossfade against `bScratch` to
  drop a full-buffer copy.
- `SingleKnobReverb`: eight `std::sin` per sample (`:313`) → quadrature
  oscillator; `%` → conditional subtract (`:265,288,295,370`).
- `BassExtractor::setCrossoverHz` recomputes coefficients every block
  (`DualEngineHost.cpp:187` → `BassExtractor.cpp:22`): add a last-value
  early-out as the LPF/HPF setters already do.
- Hoist per-harmonic frequency/fade math out of the per-sample loop
  (`WaveletSynth.cpp:350-359`).
- Lazily allocate the eight Signalsmith stretchers (`PhantomSampler.cpp:461`).

Message thread / UI:

- The spectrum FFT is already on the audio thread (good); the native binding
  only marshals atomics.
- `PresetManager::getAllPresets()` returns a full copy on every call; the
  WebView binding JSON-serialises it on every browser refresh. A snapshot
  reference or a version counter would help with large libraries.
- Params set per block via APVTS listeners: fine, but the H-listener path
  runs 14 string comparisons per change; an index lookup would be cheaper.

---

## 6. Dead / duplicated code and cleanup

- **WebUI vs native UI**: pick one. If the WebView stays as a reference
  implementation, move it to `docs/` or a `legacy/` folder and stop compiling
  it into the product; if it is coming back, restore the `createEditor`
  branch and keep both tested. Today neither is true.
- `Waveshaper` (`Source/Engines/Waveshaper.h/.cpp`) is unused.
- `Theme::paintInsetCard` is unused (only the notch variant is called);
  several Theme aliases have no call sites while a comment claims they do.
- Six near-identical `AudioProcessor` stubs and repeated helpers across the
  test suite belong in `tests/TestHelpers.h`.
- `knob.js` and `knob-mini.js` duplicate arc geometry and drag state.
- `drawSectionHeader` is copied between `LeftPanel.cpp` and `RightPanel.cpp`.
- Modulator id/label tables appear three times (`ModulationPanel.cpp`,
  `MatrixView.cpp` twice).
- `RecipeWheel` in the native UI has no engine retargeting, and the WebUI
  duplicates the DSP's phase/waveform math in JS.
- Build identity is inconsistent: `DSP-11` badge (WebUI), `MORPH-9` tag
  (WebUI), `DSP-11` native pill. One value should come from CMake.

---

## 7. Preset system and factory library

Current state after this pass:

- 54 factory presets ship in `Source/FactoryPacks/Factory/` (embedded as a
  read-only pack at build time; see `docs/PRESET_LIBRARY.md`).
- A generator (`tools/generate_factory_presets.py`) owns the spec so the
  library stays consistent when parameters change; the description of every
  preset is stored in its `<Metadata>` and mirrored in the doc.
- `tests/FactoryPresetLibraryTests.cpp` now validates every shipped preset
  against the real parameter layout: complete parameter set, no unknown ids,
  values inside their ranges, and an APVTS round-trip.

Remaining preset-system work:

- Embedded packs are merged with the on-disk scan (disk presets win on name
  collisions; the writable on-disk `PackInfo` survives in designer builds).
  This used to overwrite the disk entries, contradicting the nearby comment
  and making the on-disk Factory folder read-only in designer builds.
- The recipe-load guard is fixed, but the underlying coupling (H values vs
  `recipe_preset` vs Custom slots) is still subtle; a dedicated test of the
  guard would need the processor compiled into the test target.
- `PresetManager` tests still write to the real user APPDATA directory. Make
  the presets root injectable and use a temp tree per test.
- Tags, import/export of individual presets, and a scrollable browser list
  are the natural next features.

---

## 8. User use cases and product cleanup

**Who uses this, and how** (from the parameters, docs and UI affordances):

1. **Bass player / producer** processing a DI bass: wants the fundamental
   reinforced, harmonics added, and the top end untouched. Core workflow:
   pick a Bass preset → Crossover below the fundamental → Ghost blend →
   watch the pitch OLED.
2. **Sound designer** after a texture: RESYN + long envelopes + filters +
   reverb, often with the sampler as the source. Core workflow: wheel →
   advanced wavelet controls → morph between A/B.
3. **Beatmaker** using the sampler as a MIDI instrument (slice, reverse,
   warp, quantize) fed through the harmonic engine.
4. **Preset collector** browsing packs, favoriting, saving their own.

**Use-case friction to clean up:**

- Two UIs with different feature sets (native lacks a morph slider and a
  scrollable preset list; WebUI lacks the tutorial and several native
  features). A user who finds the shift-click path gets a different product.
- The `advanced_open` chevron, filter-link button (`index.html` WebUI only;
  native has `LinkButton`), and several toggles disagree between the two UIs.
- First-run experience was an empty Factory pack + no guidance. Now addressed
  by the 54 factory presets and the in-editor tour (`docs/TUTORIAL.md`).
- The dev shift-click toggles should be compiled out of release builds.
- The sampler and the core effect share one editor; a first-time user has no
  hint that Input Source must be set to Sampler before MIDI plays the sample.

---

## 9. Feature roadmap (proposed)

Near term (high leverage, low risk):

- README + a one-page quick start (the tutorial doc covers this).
- Scrollable preset list/dropdown; tag metadata; import/export single presets.
- Fix the advanced-toggle desync and engine-B retarget gaps.
- Make the PackArchive importer safe (validate names, stage extraction, cap
  sizes) and add adversarial tests.
- Finish keyboard/accessibility basics in the native UI.

Medium term:

- A/B compare (two snapshots + copy A→B) on top of the existing preset infra.
- LFO and Random modulators (the UI slots and matrix are already designed for
  them).
- ~~Real binaural Voice-Split~~ (done: eight decorrelated allpass voices
  with adjustable pans).
- Sampler: waveform drag-editing of start/end/slices, drag-and-drop load.
- Undo/redo for parameter edits (APVTS makes this tractable via state
  snapshots).

Longer term:

- Shared Kaigen UI/preset libraries across the plugin family.
- Pack marketplace / download flow.
- Preset preview that renders audio (offline engine render at low quality).
- Resizable editor with a layout scale factor (currently fixed 1300 px).

---

## 10. Testing gaps

- No tests for `PluginProcessor` state round-trip, `PresetManager`
  save/load/delete/favorites/rescan, `SingleKnobReverb`, or any UI code.
- `ZeroCrossingSynth` has one incidental test; `Waveshaper` has a suite but
  the class is unused.
- Concurrency, oversized blocks, duplicate routings and the active-engine
  mismatch are untested.
- Catch2 is fetched from a movable tag; pin a commit for reproducible builds.
- A clean-tree build of `KaigenPhantomTests` alone fails because it needs the
  `JuceHeader.h` generated by the plugin target; building the default target
  works. Either generate the header for tests or document the constraint.

---

## 11. What this review pass changed

On the `fix/pre-release-hardening` branch (0.9.0 release line):

- Fixed preset-load/host-restore recipe clobbering
  (`PhantomProcessor::loadPreset`, used by every UI call site).
- Added a native guided tour (`Source/UI/panels/TutorialOverlay.*`, a `?`
  button in the top bar, persisted `tutorialCompleted` in `EditorViewState`)
  plus `docs/TUTORIAL.md`; cards spotlight individual sections and explain
  what each control changes, when to use it, and an example.
- Added 54 explained factory presets and the generator
  (`tools/generate_factory_presets.py`, `docs/PRESET_LIBRARY.md`).
- Added `tests/FactoryPresetLibraryTests.cpp` validating the library against
  the real parameter layout and the full `PresetManager` load path.
- Hardened `.kaipack` import (validated names/paths, staging, budgets,
  rollback) with adversarial tests.
- Removed `atomic<shared_ptr>` routing snapshots from the audio thread
  (reader-counted immutable snapshots, reclamation on the message thread),
  rejected duplicate routings, cached per-block APVTS pointers, fixed the
  oversized-block scratch overflow and the release-build null dereference.
- Fixed the active-engine mismatch (A/B tab now drives pitch/oscilloscope),
  stuck sampler MIDI notes, stale sampler ADSR rate, anti-alias period clamp,
  filter-state reset on slope switch, Punch peak semantics and crossfader
  sample-count clamping.
- Implemented Binaural Voice-Split (eight decorrelated allpass voices with
  adjustable pans) and exposed it in Settings; added a two-step RESET for the
  advanced card and an advanced-card toggle in Settings.
- Removed the WebView editor; native is the only UI. Bumped to 0.9.0, RC1
  build stamp, fixed `build_release.bat`, added optional Authenticode signing.
- Standardised the test fixture root type on `PHANTOM_STATE`, isolated
  `PresetManager` tests from APPDATA, fixed ctest discovery and non-ASCII test
  names, and resolved the product/test `KaigenFactoryPacks` target collision.

## 12. Suggested priority order

1. ~~Decide the UI question~~ (resolved: native only).
2. ~~Harden `PackArchive` import~~ (done).
3. ~~Fix the DSP correctness items~~ (done; choice-parameter modulation and
   reverb decorrelation remain backlog).
4. ~~Remove `atomic<shared_ptr>` from the audio thread~~ (done).
5. ~~Cache every per-block APVTS lookup; finish the RT-safety sweep~~ (done
   for the hot paths).
6. ~~Isolate preset tests from APPDATA; add processor round-trip tests~~
   (partially: preset isolation done, processor round-trip still needs the
   processor compiled into the test target).
7. ~~Add README~~; CI and a single source of truth for build identity remain.
