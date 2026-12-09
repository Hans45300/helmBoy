# helmBoy

**helmBoy** is a free, cross-platform polyphonic software synthesizer derived from Helm. Built on a double-precision modular `mopo` DSP engine and JUCE, it runs on **Windows, Linux, and macOS** as a standalone application and as a **VST3, AU, and LV2** audio plug-in.

## Key Features

- **Oscillators & Modulation:** Dual oscillators with Wavefolding, Bending, cross-modulation, sub-oscillator, noise generator (with resonance, drive, and density), envelopes, step sequencer, arpeggiator, and LFOs with Wavefolding/Bending.
- **Stereo Effects Rack:** 9 distortion modes, 4 reverb algorithms (including Dattorro), 3 stutter modes, stereo chorus, Haas stereo widener, delay, formant filter, and limiter.
- **Visual Interface & Preset Library:** Multi-mode stereo oscilloscope, interactive waveform viewer (phase offset and stretch), linear sliders with modulation gradients, and a preset browser with favorites, tags, and comments.

## Documentation

- [User manual](docs/helmBoy%20online%20manual/index.md)
- [Software architecture](docs/Source%20Documentation/developer/architecture.md)
- [Parameters and state](docs/Source%20Documentation/developer/state-and-parameters.md)
- [Preset tags, comments and favorites](docs/helmBoy%20online%20manual/pages/preset-library.md)
- [MIDI and UMP](docs/Source%20Documentation/developer/midi.md)
- [GUI and threads](docs/Source%20Documentation/developer/gui-and-threads.md)
- [Development and targeted tests](docs/Source%20Documentation/developer/development-and-tests.md)
- [Generated Doxygen API reference](docs/Source%20Documentation/README.md)

## Building and Compiling helmBoy

### Under Windows

- Clone this repository.
- Open an administrative PowerShell session and navigate to the cloned repository folder.
- Run the following scripts from the root folder:
  ```powershell
  ./utilities/Start-CodingSession.ps1
  ./utilities/buildAndCompile.ps1 -BuildMode All -Config Release
  ```

### Under Linux

- Clone this repository.
- Open a terminal session and navigate to the cloned repository folder.
- Run the following scripts from the root folder (use `sudo` if required by your distribution for system dependencies):
  ```bash
  ./utilities/Start-CodingSession.sh
  ./utilities/buildAndCompile.sh -BuildMode All -Config Release
  ```

### Under macOS

- Clone this repository.
- Open a Terminal session (with Xcode Command Line Tools installed) and navigate to the cloned repository folder.
- Initialize submodules and build with CMake:
  ```bash
  git submodule update --init --recursive
  cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
  cmake --build build --config Release -j\$(sysctl -n hw.ncpu)
  ```
