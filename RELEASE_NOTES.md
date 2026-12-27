# Cosmic Rays v1.0.0 Release Notes

**Release Date:** December 26, 2026  
**Manufacturer:** Very Good (`VGYI`)  
**Format:** C++23 / JUCE 8.0.6 Cross-Platform Granular Audio Processor (AU, VST3, LV2, Standalone)

---

## What's New in v1.0.0

### 1. 15+ Factory Presets & Advanced Preset Browser
- **Factory Preset Library:** Added 15 meticulously crafted production presets ranging from *Ambient Nebulae*, *Cosmic Dust*, and *Stellar Wash* to *Glitch Radar* and *Deep Space Drone*.
- **Preset Browser / Loader:** Integrated instant preset loading, category filtering, and direct preset management right from the plugin header.

### 2. Non-Intrusive Gumroad / Tip-Jar Support
- Added a clean, supportive tip-jar / Gumroad link inside the **Help (?)** modal for users wishing to support ongoing development of Cosmic Rays and future Very Good audio tools.

### 3. Kinematic Granular DSP & Lock-Free Architecture
- **Kinematic Grain Physics:** Real-time lock-free multi-grain engine with dynamic jitter, pitch cloud dispersion, phrase looping, and stereo spray.
- **Parametric Smoothing:** Decoupled `GranularEngine` from on-the-fly APVTS lookups via a robust `CosmicEngineParams` snapshot struct, eliminating audio thread mutex contention and dropouts.

### 4. UI Polish & Visual QA
- **1970s Hardware Aesthetic:** Dymo embossed label strips, backlit gunmetal `DensityMeter`, skirted brushed-chrome rotary pots, and enhanced contrast on small knob readouts.
- **Rigorous Verification:** Fully verified via `GranularEngineTests`, CMake builds across VST3/AU/Standalone, and automated Mac installation scripts (`arthur_mac_install.py`).

---
*Built with precision by Very Good.*
