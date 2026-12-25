# Windows Build Instructions

## Prerequisites

- Windows 10 or 11, x64
- Visual Studio 2022 with Desktop development with C++
- CMake 3.24 or newer
- Git
- Internet access for the initial pinned JUCE checkout

## Configure

Open a Developer PowerShell for Visual Studio 2022:

```powershell
cmake -S . -B build -A x64 -DCMAKE_BUILD_TYPE=Release
```

## Build

```powershell
cmake --build build --config Release --target MM1_VST3 --parallel 2
```

## Output

```text
build/MM1_artefacts/Release/VST3/
```

Copy the generated VST3 bundle to a VST3 scan location or use the DAW's plug-in manager to add its parent folder. Rescan in FL Studio.

## First host smoke test

1. Insert MM1 on a mono or stereo mixer track.
2. Confirm audio passes through at 0 dB output gain.
3. Switch between Mixing and Mastering.
4. Confirm each mode's output gain is independent.
5. Automate each output gain from the host.
6. Save and reopen the DAW project.
7. Confirm mode and both gain values are restored.
8. Test at more than one sample rate and buffer size.

A successful CI build proves compilation and bundle creation; it does not replace DAW host testing.
