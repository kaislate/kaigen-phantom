# Kaigen Phantom

A dual-engine wavelet resynthesis effect for bass and low-end material,
with a MIDI-playable sampler, macro modulation matrix, and preset/pack library.
Built with JUCE 8 (C++20), shipping as VST3 and Standalone on Windows.

Phantom splits the input at a **Crossover**, detects the pitch of the low band,
and rebuilds it from harmonics you shape on the recipe wheel (H1–H8). The high
band passes through untouched. Two complete engines (A/B) can be blended with
the **Morph** crossfader, and every control is available to the macro
modulation matrix.

Current release line: **0.9.0 RC1** (Windows VST3 + standalone). 54 explained
factory presets are built in, and a guided tour runs on first open.

## Install (Windows)

Download the latest installer from the
[Releases page](https://github.com/kaislate/kaigen-phantom/releases) and run
`KaigenPhantom-<version>-Windows-x64-Setup.exe` (close your DAW first). It
installs the VST3 into `C:\Program Files\Common Files\VST3`, with optional
standalone app and documentation. Portable VST3 / standalone zips are attached
to the same release.

Pre-release installers are unsigned, so SmartScreen may warn
("More info" → "Run anyway"). The plugin binaries themselves are
Authenticode-signed with Kaigen's certificate, which Windows does not trust
yet.

## Build

Requirements: CMake ≥ 3.22, a C++20 compiler, and Git (JUCE and Catch2 are
fetched automatically; `third_party/signalsmith-stretch` is a submodule).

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

macOS builds must run on macOS (JUCE cannot cross-compile to it). The
`Build macOS installer` GitHub Actions workflow does it on a macOS runner and
packages a `.pkg`; locally, `installer/macos/build_macos_pkg.sh` does the same.
Windows packaging uses `installer/windows/KaigenPhantom.iss` (Inno Setup).

## Release signing

Windows code signing is wired through CMake but off by default. Point it at a
certificate either as a PFX or by thumbprint of a certificate in the Windows
store:

```powershell
$env:KAIGEN_SIGN_PASSWORD = "..."   # optional; prefer an unprotected PFX or a store cert
cmake -S . -B build -DKAIGEN_SIGN_CERT=C:/secrets/kaigen.pfx
# or:
cmake -S . -B build -DKAIGEN_SIGN_THUMBPRINT=<sha1-thumbprint>
cmake --build build --config Release
```

When signing is enabled, `signtool` signs the VST3 binary and the standalone
executable after each build, the post-build copy into the VST3 folder is
disabled (so an unsigned copy can never leak in), and the signed bundle stays
under `build/KaigenPhantom_artefacts/Release/VST3` for the installer.
`KAIGEN_SIGN_TIMESTAMP_URL` selects the timestamp server. A self-signed
certificate signs correctly but does not establish trust; use a CA-issued
(ideally EV) certificate for distribution.

## Docs

| Document | Contents |
|---|---|
| [docs/TUTORIAL.md](docs/TUTORIAL.md) | Hands-on walkthrough and control reference |
| [docs/PRESET_LIBRARY.md](docs/PRESET_LIBRARY.md) | Every factory preset, explained |
| [docs/sound-design-guide.md](docs/sound-design-guide.md) | Getting clean, musical results |
| [docs/PRESET_SYSTEM.md](docs/PRESET_SYSTEM.md) | Saving, browsing and organizing presets |
| [docs/CODEBASE_ANALYSIS.md](docs/CODEBASE_ANALYSIS.md) | Architecture review and roadmap |
| [docs/UPDATE_SYSTEM.md](docs/UPDATE_SYSTEM.md) | In-app update check/download, manifest format, signing model |
| [CHANGELOG.md](CHANGELOG.md) | Release notes |

## Repository layout

```
Source/
  PluginProcessor.*      audio processor, APVTS, state save/load
  UI/                    editor: panels, widgets, visualizers, tutorial
  Engines/               per-engine DSP (split, detect, synthesize, shape)
  DSP/                   reverb, sampler, MIDI preprocessing
  Modulation/            macros, routing table, modulation engine
  Pack/                  .kaipack import/export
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
