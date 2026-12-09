# Kaigen Phantom

A dual-engine wavelet resynthesis effect for bass and low-end material,
with a MIDI-playable sampler, macro modulation matrix, and preset/pack library.
Built with JUCE 8 (C++20), shipping as VST3 and Standalone on Windows.

Phantom splits the input at a **Crossover**, detects the pitch of the low band,
and rebuilds it from harmonics you shape on the recipe wheel (H1–H8). The high
band passes through untouched. Two complete engines (A/B) can be blended with
the **Morph** crossfader, and every control is available to the macro
modulation matrix.

## Build

Requirements: CMake ≥ 3.22, a C++20 compiler, and Git (JUCE, Catch2 and the
WebView2 SDK are fetched automatically; `third_party/signalsmith-stretch` is a
submodule).

```powershell
git submodule update --init --recursive
cmake -S . -B build
cmake --build build --config Release
```

The VST3 is copied to `%LOCALAPPDATA%\Programs\Common\VST3` after build
(`COPY_PLUGIN_AFTER_BUILD`). The test suite builds with the project:

```powershell
ctest --test-dir build -C Release --output-on-failure
```

Designer builds with pack-authoring tools: add `-DDEVELOPER_MODE=ON` to the
configure step.

## Docs

| Document | Contents |
|---|---|
| [docs/TUTORIAL.md](docs/TUTORIAL.md) | Hands-on walkthrough and control reference |
| [docs/PRESET_LIBRARY.md](docs/PRESET_LIBRARY.md) | Every factory preset, explained |
| [docs/sound-design-guide.md](docs/sound-design-guide.md) | Getting clean, musical results |
| [docs/PRESET_SYSTEM.md](docs/PRESET_SYSTEM.md) | Saving, browsing and organizing presets |
| [docs/CODEBASE_ANALYSIS.md](docs/CODEBASE_ANALYSIS.md) | Architecture review and roadmap |
| [CHANGELOG.md](CHANGELOG.md) | Release notes |

## Repository layout

```
Source/
  PluginProcessor.*      audio processor, APVTS, state save/load
  PluginEditor.*         WebView editor (legacy reference UI)
  UI/                    native editor: panels, widgets, visualizers
  Engines/               per-engine DSP (split, detect, synthesize, shape)
  DSP/                   reverb, sampler, MIDI preprocessing
  Modulation/            macros, routing table, modulation engine
  Pack/                  .kaipack import/export
  WebUI/                 HTML/CSS/JS editor assets (legacy)
  FactoryPacks/          embedded factory preset packs
tests/                   Catch2 suites
tools/                   developer scripts (preset generator)
docs/                    guides and design notes
third_party/             signalsmith-stretch submodule
```

## Preset authoring

Factory presets live in `Source/FactoryPacks/Factory/` and are embedded into the
binary at build time. They are generated from a reviewable spec:

```powershell
python tools/generate_factory_presets.py
```

The script writes the `.fxp` files, `pack.json`, and updates
`docs/PRESET_LIBRARY.md`. User presets are saved from the plugin into
`%APPDATA%\Kaigen\KaigenPhantom\Presets\User`.
