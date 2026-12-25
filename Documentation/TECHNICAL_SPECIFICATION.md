# MM1 — Technical Specification

## Product

Hunterice Records MASTERING / MIXING STUDIO (MM1), a Windows-first VST3 processor for mixing and mastering.

## Approved decisions

- Two independent chains: Mixing and Mastering.
- User-selectable active chain.
- Each chain retains independent parameter values and processing order.
- Flexible linear module ordering is the first routing implementation.
- Balanced DSP quality; oversampling is selective and configurable for nonlinear processors.
- No AI, cloud processing, runtime network dependency, or external model downloads.
- Hardware-inspired interface.
- C++20, JUCE, CMake, Windows x64, VST3.
- FL Studio is the primary host for validation.

## Host and audio requirements

- Mono and stereo main input/output.
- Matching input and output channel layouts.
- Sample rates: 44.1, 48, 88.2, 96, 176.4 and 192 kHz, subject to host support.
- Floating-point audio processing.
- No blocking calls, disk I/O, network I/O, or dynamic memory allocation in the real-time audio callback.
- Parameter changes must be smoothed where discontinuities could create clicks.
- Report processing latency accurately whenever a module introduces latency.
- Preserve host automation and plug-in state across project reloads.

## Chain model

Mixing and Mastering are independent processing-chain instances. Switching the active mode selects which chain processes the current plug-in input. It does not expose other DAW mixer channels; users instantiate MM1 on the required track or bus.

Each chain owns its module instances, parameter state, enable/bypass state and ordering. Chain switching must not reset the inactive chain.

The initial routing milestone is a validated linear list with drag-and-drop ordering. Parallel branches and arbitrary graph routing are explicitly deferred until the linear engine is stable.

## Module roadmap

1. Input
2. Precision EQ
3. Dynamic EQ
4. Compressor
5. Multiband Dynamics
6. Transient Shaper
7. De-Esser
8. Saturation
9. Clipper
10. Stereo Image / Mid-Side
11. Reverb
12. Delay
13. True Peak Limiter
14. Loudness Control and metering
15. Analyzer suite

A module is not considered implemented until its DSP, parameter mapping, state behavior and tests are present.

## Parameter and state rules

- Every automatable parameter has a stable, unique ID.
- IDs are versioned and must not be renamed casually.
- Mixing and Mastering parameters are stored independently.
- State changes must be validated before replacing live state.
- Future state schema changes require migration logic.
- GUI controls attach to the parameter system; they do not directly mutate DSP internals.

## Quality and verification

Test frequency response, gain accuracy, clipping behavior, denormal handling, silence behavior, parameter changes, state restoration, CPU use and long-duration stability.

The limiter must be tested for inter-sample peaks; a sample-peak ceiling alone is not sufficient for a True Peak claim. Loudness readings must follow a documented measurement standard.

## BUILD 01 scope

- CMake/JUCE VST3 project.
- Mono/stereo support.
- Mixing/Mastering mode selector.
- Separate output gain parameters.
- Host automation and state persistence through APVTS.
- Minimal resizable editor.
- Windows Actions build.

BUILD 01 is a foundation, not a finished mastering processor. Release readiness requires successful CI and real host testing.
