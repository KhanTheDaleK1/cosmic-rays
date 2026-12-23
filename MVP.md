# MVP Descriptor: Cosmic Rays

> **Scope Guardrail for Autonomous Agents (Grace / Eddi / A.R.T.H.U.R.):** Stay strictly within this MVP. Do not invent out-of-scope features or bloat.

## Core MVP
C++ / JUCE 8.0.6 cross-platform granular audio processor plugin (AU, VST3, LV2) with kinematic grain physics and global modulation engine.

## In-Scope
Real-time lock-free DSP audio processing, JUCE UI/editor, CMake cross-platform builds, and DSP unit tests.

## Out-of-Scope / Guardrails
Allocating/blocking on the audio thread, network telemetry/DRM, non-JUCE UI rewrites, or inventing third-party domains (official domain is `beechem.dev` / `https://beechem.dev/cosmic-rays`).

## Primary Verification
`cmake --build build && ctest --test-dir build`
