# MM1 Sequencer and DAW Export — Implementation Plan

## Product intent

MM1 remains an audio-effect VST3. The sequencer is an internal, tempo-aware modulation/event editor for processing incoming audio. It must not pretend that an audio effect can freely create Playlist clips in every DAW.

## Sequencer v1: audio modulation

- Add a dedicated Sequencer view inside the existing Creative Dynamics area; do not remove EQ, Compressor, Limiter, or the current Dynamics controls.
- 16 steps initially, with selectable 8/16/32-step length.
- Each step stores independent Volume and Pan values plus an enabled/rest flag.
- Step values are edited by click/drag; mouse wheel adjusts the selected value. Clear, duplicate, shift-left/right, and randomize-with-bounds operations are available.
- Playback is synchronized to host transport PPQ position and tempo when valid. If the host does not provide valid tempo/position, use a clearly indicated free-running clock.
- Support musical divisions (1/4, 1/8, 1/16, 1/32 and triplet/dotted variants), swing, step smoothing, and pattern length.
- Volume is applied as a smoothed gain multiplier; pan uses constant-power stereo panning. Mono input remains mono-compatible.
- Sequencer is disabled by default and has a 20 ms enable/disable crossfade. No allocations, locks, file I/O, or UI calls in processBlock.
- Pattern data is stored in the processor state and survives DAW save/reopen. Parameter/state changes must be safe across audio/UI threads.

## Note sequence mode

- Chromatic note order is C, C#/Db, D, D#/Eb, E, F, F#/Gb, G, G#/Ab, A, A#/Bb, B.
- Each step stores MIDI note number (0–127), velocity, gate length, and enabled/rest state; wheel edits semitone, with octave shown explicitly.
- Pitch mode changes the pitch of incoming audio only through a dedicated high-quality pitch-shifting algorithm. It must not use playback-rate changes as a shortcut because that changes duration and timbre.
- Note mode is a separate mode from Volume/Pan modulation. It is not described as MIDI output until host compatibility is implemented and tested.
- Optional MIDI-file export is a separate deliverable and does not imply automatic insertion into a DAW Playlist.

## DAW transfer / Playlist requirement

- A normal VST3 plug-in has no portable API to create arbitrary Playlist/Arrangement clips in the host. A plug-in cannot promise direct Playlist insertion in FL Studio and all other DAWs through the generic VST3 interface.
- Define two honest export paths:
  1. MIDI file export for note patterns, for import into a DAW's MIDI/pattern workflow.
  2. Processed-audio export for a captured incoming performance, written by a background worker from a bounded preallocated capture buffer; file I/O must never run in the audio callback.
- Investigate a FL Studio-specific integration only as an optional adapter after the generic VST3 export is stable. It must be separately tested and must not compromise VST3 compatibility or FL Studio stability.
- UI label should describe the actual operation (e.g. EXPORT MIDI / EXPORT AUDIO). Use SEND TO PLAYLIST only if a verified FL Studio adapter really inserts the clip.

## UI consistency

- Establish one rotary-control diameter and shared label/value-box metrics for all sections.
- Align control centers to a consistent grid; keep readable labels and existing wide 16:9 layout.
- Keep the current dark/green palette and black/green compressor meter.
- Avoid major redesigns and preserve existing parameter IDs/state compatibility.

## Delivery sequence

1. Preserve the current known-good baseline and confirm the latest Windows x64 VST3 CI run.
2. Implement and test Volume/Pan step sequencing, host sync, smoothing, state persistence, and UI.
3. Add MIDI note pattern editing and MIDI-file export.
4. Design and validate high-quality input-audio pitch shifting as an independent DSP milestone.
5. Implement safe captured-audio export and evaluate a separate FL Studio adapter for Playlist insertion.
6. Normalize rotary sizes/layout and run regression builds.

## Acceptance criteria

- Existing projects load without losing parameter values or crashing.
- Sequencer off is bit-for-bit neutral relative to the existing processing path wherever practical.
- Tempo changes, stop/start, loop wrap, missing host PPQ, mono/stereo, variable block sizes, and sample-rate changes are handled.
- Audio callback performs no allocation, blocking, disk I/O, or UI work.
- CI success is treated as compile/package validation only; actual sound and host behavior still require DAW testing.
