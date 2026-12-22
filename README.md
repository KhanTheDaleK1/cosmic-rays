# Cosmic Rays

**Official Website:** [beechem.dev/cosmic-rays](https://beechem.dev/cosmic-rays) | **Gumroad:** [Cosmic-Rays Beta](https://verygoodideas.gumroad.com/l/Cosmic-Rays) | **Repo:** [KhanTheDaleK1/cosmic-rays](https://github.com/KhanTheDaleK1/cosmic-rays)

Cosmic Rays is a professional-grade granular audio processor for macOS, Linux, and Windows, inspired by boutique hardware granular synthesis. It combines physics-modeled kinematic grain motion with a dedicated global modulation engine (MDL) to create lush, nostalgic, evolving sonic textures.

<img width="659" height="498" alt="Cosmic Rays UI screenshot" src="https://github.com/user-attachments/assets/e0a3e3ea-77ff-4fbf-99bf-ddbc8a8994b7" />

## Plugin formats & platforms

Defined in `CMakeLists.txt` (`juce_add_plugin`, JUCE 8.0.6):

| Format | macOS | Windows | Linux |
|---|---|---|---|
| AU (Audio Unit) | Yes | — | — |
| VST3 | Yes | Yes | Yes |
| LV2 | Yes | Yes | Yes |

- **Company / bundle:** Very Good (`VGYI`), plugin code `COSR`, bundle ID `com.verygood.cosmicrays`, LV2 URI `https://beechem.dev/cosmic-rays`.
- **Rendering:** Metal on macOS (`JUCE_METAL=1`), Direct2D/DirectWrite on Windows (`JUCE_DIRECT2D=1`), X11/XRender on Linux (`JUCE_USE_XSHM` / `JUCE_USE_XRENDER`).

> Domain note: **beechem.dev** is the current official domain everywhere in this repo. The old `beechem.site` domain appears only inside archived historical artifacts (`Legacy/[LEGACY]_Cosmic Rays.jucer`, `releases/Release_*` installers from March 2026) and is not used by current code, docs, or site links.

## Features

### Granular engine (`source/GranularEngine.h` / `.cpp`, `source/helpers/Helpers.h`)

- **256-voice grain pool** (`MAX_GRAINS = 256`) managed lock-free via a pre-allocated index stack in `Helpers` — no heap allocation on the audio thread.
- **11 algorithms** (APVTS `ALGO` choice in `source/PluginProcessor.cpp`): Mosaic, Seq, Glide, Haze, Tunnel, Strum, Blocks, Interrupt, Arp, Pattern, Warp.
- **Kinematic grain motion:** grains follow ballistic pitch trajectories (`velocity` / `acceleration` integrator) for liquid-smooth glissandos; pitch offsets use exponential semitone scaling ($2^{n/12}$).
- **Hybrid saturation normalization:** linear density normalization plus a `tanh` safety stage, with a limiter at the end of the FX chain.
- **Phrase looper** (30 s loop buffer, quantize/reverse/window-type controls) and a frozen hold buffer for sustain/freeze.

### Parameter smoothing (Phase 3)

Zipper-noise-free automation via `juce::LinearSmoothedValue<float>`:

- `prepare()` **snaps** every smoother to its current APVTS value with `setCurrentAndTargetValue()`, so playback starts at the preset/editor value instead of ramping up from 0.0 after a preset load, sample-rate, or layout change.
- `processBlock()` refreshes targets once per block from the raw atomic APVTS values (`setTargetValue()`), then consumes `getNextValue()` **per sample** for activity, time, shape, repeats, mix, gain, master wet volume, spray, spread, pitch jitter, reverse probability, mod rate, and mod depth. The block-tail filter cutoff and reverb space use the smoothed `filter` / `space` values.
- Smoothed snapshots are exposed for the editor/tests via `getSmoothedActivity()`, `getSmoothedMix()`, and `getSmoothedGain()`.

### Hardened grain pool (Phase 3)

- `Helpers::reset()` restores the pool to its fully-free state and `Helpers::availableCount()` reports free slots; `GranularEngine::prepare()` calls `helpers.reset()` so re-preparing (sample-rate/layout change) never strands in-flight grain indices.
- `Helpers::releaseGrain()` ignores out-of-range indices and **double-release** of an index already in the free list, preventing two live grains from aliasing one pool slot.
- `scheduleGrains()` fully resets the grain on spawn (`g = Grain{}`, plus speeds/brightness/filter resonance/target pitch defaults) so stale state from the previous tenant cannot leak into a new grain.

### Global Modulation Engine (MDL)

- Stereo `juce::dsp::DelayLine` pair (linear interpolation) driven by three prime-ratio LFOs plus a "broken capstan" asymmetric curve for organic tape drift.
- Post-granular FX chain: `LadderFilter` (12 dB/oct, mode set in `prepare()`) → `Reverb` → `Chorus`, followed by a `Limiter`; four diffusion delay lines add depth.

## Build from source

Prerequisites: **CMake 3.27+**, a C++20 compiler (Clang 15+, GCC 12+, or MSVC 2022+), and **Ninja** (recommended; used in CI). Dependencies (JUCE 8.0.6) are fetched automatically via CPM (`cmake/CPM.cmake`); no manual JUCE install is needed.

```bash
git clone https://github.com/KhanTheDaleK1/cosmic-rays.git
cd cosmic-rays

# Configure (single-config generators such as Ninja)
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release

# Build plugin formats + test executable
cmake --build build
```

For multi-config generators (e.g. Visual Studio/Xcode), add `--config Release` to the build command: `cmake --build build --config Release`.

Quick setup alternatives (install pre-built release if present, otherwise build from source and copy artefacts into the plugin folders):

- **macOS/Linux:** `./install.sh`
- **Windows:** `install.bat`

Build artefacts land under `build/CosmicRays_artefacts/…` (e.g. `Release/AU`, `Release/VST3`, `Release/LV2`). Packaging uses CPack component installers (`.pkg` / `.exe` Inno Setup / `.deb`), see `CMakeLists.txt`.

## Tests

Unit tests live in `source/GranularEngineTests.cpp` and are wired into CTest in `CMakeLists.txt` (`add_test(NAME GranularEngineTests …)`). The suite covers 7 checks:

1. Engine `prepare()` / initial state.
2. `processBlock()` executes on dummy audio.
3. Smoothed parameter interpolation under high activity.
4. `prepare()` snaps smoothers to APVTS targets (not from 0.0).
5. Parameter changes ramp smoothly and converge (no zipper jumps).
6. Grain pool exhaustion, double-release/out-of-range guard, and `reset()`.
7. Re-prepare after spawning grains recovers a stable pool.

Run them with either:

```bash
./build/GranularEngineTests
ctest --test-dir build --output-on-failure
```

## CI/CD (`.github/workflows/main.yml`)

- **Version setup job** generates the timestamp version (`dd.mm.yyyy-tttt`) once and hands it to downstream jobs via job **outputs** (`needs.setup.outputs.project_version`) — artifact storage quota is exhausted on this repo, so no `upload-artifact` is used for the hand-off.
- **Build & package job** is gated to `v*` tags or manual `workflow_dispatch` (plain pushes to `main` run setup only). It builds on:
  - **macOS:** the self-hosted **`homelab-mac`** runner (ARM64) — macOS builds must run there because GitHub-hosted macOS runners are not used for this project. The homelab runner has no x64 Python available to `actions/setup-python` (fails with *"The version '3.11' with architecture 'x64' was not found"*), so the version job relies on the runner's system `python3`.
  - **Windows:** `windows-latest` (MSVC + Inno Setup).
  - **Linux:** self-hosted Linux runner (apt deps + `xvfb-run` build).
- **Publish job** recreates the rolling `latest` GitHub prerelease (`CosmicRays-Windows.exe`, `CosmicRays-Darwin.pkg`, `CosmicRays-Linux.deb`) and a versioned `v<version>` release.
- **Gumroad sync job** links the `latest` release assets to the Gumroad product page when `vars.GUMROAD_PRODUCT_ID` is set.

## Versioning

Timestamp-based versioning (`dd.mm.yyyy-tttt`) is generated by `cmake/generate_version.py` and synced across `version.txt`, `source/Version.h`, and the badge in `docs/index.html`. CI generates the master version once and forces all builds to use it. Do not hand-edit these files, and revert incidental auto-generated churn in them unless a version bump is intentional:

```bash
python3 cmake/generate_version.py            # new timestamp version
python3 cmake/generate_version.py source/Version.h "<fixed-version>"  # forced version (CI)
```

## Project layout

| Path | Contents |
|---|---|
| `source/PluginProcessor.h` / `.cpp` | `AudioProcessor`, APVTS parameter layout, state save/restore |
| `source/PluginEditor.h` / `.cpp` | Plugin UI |
| `source/GranularEngine.h` / `.cpp` | Granular DSP engine, MDL, FX chain, smoothing |
| `source/helpers/Helpers.h` | `Grain` struct + hardened 256-slot grain pool |
| `source/dsp/BufferReaders.h` | Buffer read helpers |
| `source/GranularEngineTests.cpp` | 7-check unit-test executable |
| `CMakeLists.txt` | JUCE 8 plugin target (AU/VST3/LV2), tests, CPack packaging |
| `docs/index.html` | Project website (badge auto-updated by version script) |
| `backend/` | Cloudflare Worker + D1 email-capture backend |
| `.github/workflows/main.yml` | Self-hosted CI/CD pipeline |

## Backend & secrets

`backend/wrangler.toml` contains **no real secrets** — `ADMIN_API_KEY` and `DISCORD_WEBHOOK_URL` exist only as commented-out `REDACTED` / placeholder lines. Real values are injected at deploy time with `wrangler secret put …`. Never commit `.env` files, keys, certificates, or tokens (see `.gitignore`).

## Development & contribution

Please review **[CONTRIBUTING.md](CONTRIBUTING.md)**, **[SECURITY.md](SECURITY.md)**, and **[CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md)** before submitting pull requests. Report security issues to **evan.t.beechem@gmail.com**. Use the issue templates for bug reports, feature requests, and DSP artifacts.

## License

GPL-3.0 — see [LICENSE.txt](LICENSE.txt).
