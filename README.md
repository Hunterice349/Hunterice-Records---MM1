# HUNTERICE RECORDS — MM1

**MASTERING / MIXING STUDIO** is a Windows-first VST3 audio processor built with C++20, JUCE and CMake.

## Approved product architecture

- Two independent processing chains: **Mixing** and **Mastering**.
- Selectable active chain; each chain retains its own parameters and state.
- Flexible, reorderable module routing is planned for the routing milestone.
- Balanced processing quality, with optional oversampling for suitable nonlinear modules.
- No AI, cloud services, network dependency at runtime, or external model files.
- Hardware-inspired interface.
- FL Studio is the primary validation host; other VST3 hosts are compatibility targets.

## Current implementation — BUILD 01 foundation

This first foundation build intentionally provides a stable, transparent audio path:
- VST3 plug-in target.
- Mono/stereo processing.
- Mixing/Mastering mode selection.
- Independent output-gain parameters for both modes.
- Host automation and plug-in state persistence through JUCE APVTS.
- Minimal functional editor.
- Windows GitHub Actions build.

The DSP modules and flexible routing are added in later milestones. They are not represented as implemented until their code and tests exist.

## Build locally

Requirements:
- Windows 10/11 x64
- Visual Studio 2022 with Desktop development with C++
- CMake 3.24+
- Git
- Internet access for the initial JUCE FetchContent download

```powershell
cmake -S . -B build -A x64 -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target MM1_VST3 --parallel 2
```

The VST3 bundle is generated under `build/MM1_artefacts/Release/VST3`.

JUCE is pinned in CMake to avoid unreviewed dependency drift. The first configure requires downloading that pinned source; the plug-in itself has no runtime network requirement.

## Current status

**BUILD 01 — foundation in progress.** A successful GitHub Actions build and a host smoke test are required before calling this milestone complete.

See [TECHNICAL_SPECIFICATION.md](Documentation/TECHNICAL_SPECIFICATION.md) for the implementation contract.
