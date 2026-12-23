# B.A.U — TAPE LIBRARY Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build a JUCE VST3 effect plugin (Windows x64) whose UI is a cassette collection: effects box, cassette deck, presets box, with real DSP for 8 effects plus a simple EQ.

**Architecture:** Each of up to 4 chain slots holds an effect type plus 4 normalized parameters (`p1..p4`), all in one APVTS. Engines implement one `Effect` interface and are tested offline against JUCE's DSP modules on Linux. The UI is drawn entirely with `juce::Graphics` (procedural materials) and animated with `juce::Timer`. A GitHub Actions workflow builds the Windows VST3.

**Tech Stack:** C++17, JUCE 8 (CMake FetchContent), `juce::dsp`, CMake 3.22+, GitHub Actions (`windows-latest`, MSVC).

**Spec:** `/home/claude/BAU-TapeLibrary/docs/superpowers/specs/2026-12-21-tape-library-design.md` (brief: `/mnt/user-data/uploads/attachment.txt`)

## Global Constraints

- Plugin name `B.A.U — TAPE LIBRARY`; brand `B.A.U`; product `TAPE LIBRARY`; format VST3 only; Windows 10/11 x64.
- C++17 or newer; JUCE; resizable editor; host automation; persistent state; stereo processing; correct at any sample rate.
- No allocations, locks or blocking calls in `processBlock`; animations run on the UI thread only.
- Effects: REVERB 01, DELAY 02, CHORUS 03, SATURATION 04, TAPE WOW 05, RADIO FILTER 06, PHASER 07, FLANGER 08 (plus EQ 09, preset-only).
- Presets: MIDNIGHT (Reverb+Delay), OLD RADIO (Saturation+EQ), DREAM (Chorus+Reverb), DARK VOCAL (Delay+Saturation), LOST MEMORY (Tape Wow+Reverb), BLUE HOUR (Chorus+Delay), EMPTY ROOM (Reverb+Radio Filter), BROKEN SIGNAL (Saturation+Radio Filter).
- Control labels: Reverb SIZE/DECAY/MIX/DAMPING; Delay TIME/FEEDBACK/MIX/FILTER; Chorus RATE/DEPTH/MIX; Saturation DRIVE/TONE/MIX; Tape Wow RATE/DEPTH/MIX.
- Palette: metallic silver, dark graphite, electric blue, violet, transparent plastic, muted orange accents. No flat/minimal UI, no oversized generic knobs, no excess neon.
- Source layout: `Source/{PluginProcessor,PluginEditor}.{h,cpp}`, `Source/DSP/*.h`, `Source/UI/{CassetteBox,Cassette,TapePlayer,LCDDisplay,EffectControls}.h`, `Source/Presets/PresetManager.h`.
- Never claim UI or host behavior was tested; only the offline DSP tests and the compile are verifiable here.

## Review Focus

- Sample rate changes between `prepareToPlay` calls (44.1/48/96 kHz): engines stay finite and re-prepare cleanly → Task 3 and 4 tests.
- Mono bus (1 channel) and blocks of 1 sample or larger than the prepared maximum: no crash, no NaN → Task 2 test.
- Feedback and resonance at 100% (delay, flanger, phaser, reverb size/decay): output stays bounded → Tasks 2–5 tests.
- Corrupt, empty or older saved state: loads defaults, never crashes → Task 6 test.
- Dropping the same cassette twice, a fifth effect, or EJECT on an empty chain: never rejected or crashing → Task 6 and 8 tests.

---

### Task 1: Project scaffold, JUCE fetch, test target

**Files:**
- Create: `CMakeLists.txt`, `tests/CMakeLists.txt`, `tests/main.cpp`, `.gitignore`
- Create: `Source/PluginProcessor.{h,cpp}`, `Source/PluginEditor.{h,cpp}` (minimal pass-through plugin that compiles)

**Interfaces:**
- Produces: CMake targets `BAU_TapeLibrary` (VST3 plugin) and `dsp_tests` (console app linking `juce_core juce_audio_basics juce_dsp`, running a tiny test registry: `TEST(name) { ... }` macro and `CHECK(cond)`), include path `Source/`.

- [ ] **Step 1:** `git init` in `/home/claude/BAU-TapeLibrary`; verify JUCE is reachable: `git ls-remote https://github.com/juce-framework/JUCE.git refs/tags/8.0.6`. Expected: a hash. If blocked, stop and report to the user that FetchContent can't run here.
- [ ] **Step 2:** Write `CMakeLists.txt` (FetchContent JUCE tag `8.0.6`, `juce_add_plugin` with `FORMATS VST3`, `PLUGIN_MANUFACTURER_CODE Bau0`, `PLUGIN_CODE Tape`, `PRODUCT_NAME "BAU TAPE LIBRARY"`, `IS_SYNTH FALSE`, `NEEDS_MIDI_INPUT FALSE`), plus `tests/` subdirectory with the `dsp_tests` target.
- [ ] **Step 3:** Failing test: in `tests/main.cpp`, `TEST(registry_runs) { CHECK(1 + 1 == 2); }`; build and run `dsp_tests`. Expected after wiring: prints `1 passed, 0 failed`.
- [ ] **Step 4:** Run `cmake -S . -B build -DBAU_BUILD_PLUGIN=OFF && cmake --build build --target dsp_tests -j && ./build/tests/dsp_tests`. Expected: PASS. (Option `BAU_BUILD_PLUGIN` defaults ON on Windows and OFF elsewhere, so the Linux build only compiles the tests.)
- [ ] **Step 5:** Commit `scaffold project and DSP test target`.

### Task 2: Effect interface, delay line, Delay engine

**Files:**
- Create: `Source/DSP/EffectTypes.h`, `Source/DSP/DelayEngine.h`
- Test: `tests/test_delay.cpp`

**Interfaces:**
- Produces in `EffectTypes.h`: `enum class EffectType { None, Reverb, Delay, Chorus, Saturation, TapeWow, RadioFilter, Phaser, Flanger, EQ }`; `struct EffectParams { float p[4]; }` (each 0..1); `class Effect { virtual void prepare(double sampleRate, int maxBlock, int numChannels) = 0; virtual void reset() = 0; virtual void setParams(const EffectParams&) = 0; virtual void process(juce::AudioBuffer<float>&) = 0; virtual ~Effect() = default; }`; `std::unique_ptr<Effect> makeEffect(EffectType)` (declared; each later task adds its case); `const char* paramLabel(EffectType, int index)` returning the labels from Global Constraints (empty string for unused indices); `const char* effectName(EffectType)`.
- Produces: `class DelayEngine : public Effect` (p0 TIME 20 ms–1000 ms, p1 FEEDBACK 0–0.95 max, p2 MIX, p3 FILTER low-pass 500 Hz–12 kHz in the feedback path).

- [ ] **Step 1:** Tests: `delay_mix_zero_is_passthrough` (mix 0: output equals input within 1e-6), `delay_impulse_echo_at_time` (impulse at 48 kHz, TIME 0.25 → peak echo near sample `0.25-scaled ms * 48`, ±2 samples), `delay_max_feedback_bounded` (10 s of noise at FEEDBACK 1.0, peak < 4.0, all finite), `delay_mono_and_tiny_blocks` (1 channel; blocks of 1 sample and of `maxBlock*4`; finite).
- [ ] **Step 2:** Run; expected FAIL (header missing).
- [ ] **Step 3:** Implement `EffectTypes.h` and `DelayEngine.h`. Delay line allocated in `prepare` for 1.2 s per channel; parameters smoothed with `juce::SmoothedValue` (20 ms); linear-interpolated read.
- [ ] **Step 4:** Run; expected PASS.
- [ ] **Step 5:** Commit `add effect interface and delay engine`.

### Task 3: Modulated-delay engines (Chorus, Flanger, Tape Wow)

**Files:**
- Create: `Source/DSP/ChorusEngine.h`, `FlangerEngine.h`, `TapeWowEngine.h`, shared `Source/DSP/ModDelay.h`
- Test: `tests/test_moddelay.cpp`

**Interfaces:**
- Consumes: `Effect`, `EffectParams` (Task 2).
- Produces: `ModDelay` (fractional delay with sine LFO, `prepare/reset/process`), and engines `ChorusEngine` (p0 RATE 0.1–5 Hz, p1 DEPTH, p2 MIX), `FlangerEngine` (p0 RATE 0.05–2 Hz, p1 DEPTH, p2 FEEDBACK max 0.9, p3 MIX), `TapeWowEngine` (p0 RATE 0.2–6 Hz, p1 DEPTH up to ±8 ms, p2 MIX). Add their `makeEffect` cases.

- [ ] **Step 1:** Tests for each engine at 44.1, 48 and 96 kHz: `mix_zero_is_passthrough`, `output_finite_and_bounded` (white noise, all params at 1.0, peak < 4.0), `modulation_changes_signal` (1 kHz sine, MIX 1: output not identical to input and RMS within 0.5–1.5× of input), `reprepare_different_rate_is_finite`.
- [ ] **Step 2:** Run; expected FAIL.
- [ ] **Step 3:** Implement. Max delay 40 ms (chorus/flanger/wow all derive from it); LFO phase offset per channel (stereo width).
- [ ] **Step 4:** Run; expected PASS.
- [ ] **Step 5:** Commit `add chorus, flanger and tape wow engines`.

### Task 4: Tone engines (Saturation, Radio Filter, Phaser, EQ)

**Files:**
- Create: `Source/DSP/SaturationEngine.h`, `RadioFilterEngine.h`, `PhaserEngine.h`, `EQEngine.h`
- Test: `tests/test_tone.cpp`

**Interfaces:**
- Consumes: `Effect`, `EffectParams`.
- Produces: `SaturationEngine` (p0 DRIVE 0–24 dB into tanh, p1 TONE low-pass 1–16 kHz post-shaper, p2 MIX; output level-compensated), `RadioFilterEngine` (p0 CENTER 300–3000 Hz, p1 WIDTH Q 0.4–4, p2 MIX), `PhaserEngine` (p0 RATE 0.05–3 Hz, p1 DEPTH, p2 FEEDBACK max 0.85, p3 MIX; 6 all-pass stages), `EQEngine` (p0 LOW shelf ±12 dB @ 200 Hz, p1 MID peak ±12 dB @ 1 kHz, p2 HIGH shelf ±12 dB @ 4 kHz; 0.5 = flat). Add `makeEffect` cases.

- [ ] **Step 1:** Tests: `saturation_adds_harmonics_and_bounds` (sine at DRIVE 1.0: peak ≤ 1.5, output differs from input), `saturation_mix_zero_passthrough`, `radio_attenuates_out_of_band` (CENTER 1 kHz: 100 Hz sine at least 12 dB quieter than 1 kHz sine), `phaser_feedback_max_bounded` (noise 10 s, peak < 4.0), `eq_flat_is_transparent` (all 0.5: output within 1e-3 of input after settling), `all_finite_at_96k_and_mono`.
- [ ] **Step 2:** Run; expected FAIL.
- [ ] **Step 3:** Implement with `juce::dsp::IIR` and `StateVariableTPTFilter`/`FirstOrderTPT` as fits; smooth all parameters.
- [ ] **Step 4:** Run; expected PASS.
- [ ] **Step 5:** Commit `add saturation, radio filter, phaser and eq engines`.

### Task 5: Reverb engine

**Files:**
- Create: `Source/DSP/ReverbEngine.h`
- Test: `tests/test_reverb.cpp`

**Interfaces:**
- Produces: `ReverbEngine : Effect` wrapping `juce::dsp::Reverb` (p0 SIZE → pre-delay 0–60 ms on the wet path plus `width` 0.2–1.0, p1 DECAY → `roomSize` 0.2–0.98, p2 MIX → `wetLevel`/`dryLevel` equal-power crossfade, p3 DAMPING → `damping`; `freezeMode` stays 0). Add `makeEffect` case.

- [ ] **Step 1:** Tests: `reverb_has_tail` (impulse, MIX 1: energy after 0.5 s above 1e-6), `reverb_mix_zero_passthrough`, `reverb_max_settings_bounded` (noise, SIZE/DECAY 1.0, peak < 4.0, finite), `reverb_reprepare_rates`.
- [ ] **Step 2:** Run; expected FAIL.
- [ ] **Step 3:** Implement; the parameter mapping must be the decision recorded in the comment so UI labels match.
- [ ] **Step 4:** Run; expected PASS.
- [ ] **Step 5:** Commit `add reverb engine`.

### Task 6: Effect chain, APVTS and processor

**Files:**
- Create: `Source/DSP/EffectChain.h`
- Modify: `Source/PluginProcessor.{h,cpp}`
- Test: `tests/test_chain.cpp` (chain only; the processor is covered by compile)

**Interfaces:**
- Consumes: `Effect`, `makeEffect`, `EffectType` (Tasks 2–5).
- Produces: `class EffectChain { static constexpr int kSlots = 4; void prepare(double sr, int maxBlock, int ch); void setSlot(int slot, EffectType, const EffectParams&); void process(juce::AudioBuffer<float>&); }`. `setSlot` is called only from the audio thread; the processor reads atomics in `processBlock` and swaps engines when a slot type changes (engines pre-created in `prepare` for each type per slot to avoid allocation). APVTS IDs: `slot1_type..slot4_type` (choice index = `EffectType`), `slot{n}_p1..p4` (float 0..1), `play` (bool, default true). Processor also exposes `juce::AudioProcessorValueTreeState apvts` and a ~20 ms crossfade between dry and chain when `play` toggles.

- [ ] **Step 1:** Tests: `empty_chain_is_passthrough`, `chain_order_is_slot_order` (Delay then Saturation differs from Saturation then Delay), `type_swap_is_finite_and_click_bounded` (swap type every block during noise; no sample jump above 2.0), `fifth_effect_never_crashes` (chain API rejects slot 5 by index check without crash).
- [ ] **Step 2:** Run; expected FAIL.
- [ ] **Step 3:** Implement `EffectChain`, then the processor: `processBlock` reads atomics from `apvts`, applies the chain, crossfades on `play`; `getStateInformation`/`setStateInformation` use `apvts.copyState()` XML and fall back to defaults on empty or invalid data.
- [ ] **Step 4:** Add a test `state_restore_garbage_uses_defaults` using the processor's state-parsing helper `bool restoreState(const void*, int)` (returns false on junk); run; expected PASS. Build the plugin target if on Windows/CI; on Linux verify it compiles with `-DBAU_BUILD_PLUGIN=ON` only if JUCE's Linux deps are present, otherwise note this as unverified.
- [ ] **Step 5:** Commit `add effect chain, parameters and processor`.

### Task 7: PresetManager

**Files:**
- Create: `Source/Presets/PresetManager.h`
- Test: `tests/test_presets.cpp`

**Interfaces:**
- Consumes: `EffectType`, `EffectParams`.
- Produces: `struct Preset { const char* name; int numSlots; EffectType types[4]; EffectParams params[4]; }`; `const std::array<Preset, 8>& presets()`; `void applyPreset(juce::AudioProcessorValueTreeState&, const Preset&)` (sets every `slot{n}_*` parameter via `setValueNotifyingHost`, empty slots to `None`).

- [ ] **Step 1:** Tests: `eight_presets_with_spec_names_and_chains` (names and effect order exactly as in Global Constraints; OLD RADIO contains `EQ`, EMPTY ROOM contains `RadioFilter`), `apply_preset_sets_apvts_and_clears_rest` (apply MIDNIGHT then DREAM: slots 3–4 are `None`).
- [ ] **Step 2:** Run; expected FAIL.
- [ ] **Step 3:** Implement with concrete parameter values per preset (builder's choice, musical).
- [ ] **Step 4:** Run; expected PASS.
- [ ] **Step 5:** Commit `add preset manager`.

### Task 8: UI materials, Cassette and LCD

**Files:**
- Create: `Source/UI/Materials.h`, `Source/UI/Cassette.h`, `Source/UI/LCDDisplay.h`
- Test: `tests/test_ui_headless.cpp` (hit-testing and layout maths only; no rendering)

**Interfaces:**
- Produces: `Materials` helpers (`drawBrushedMetal`, `drawTranslucentPlastic`, `drawScrew`, `drawDropShadow`, all taking `juce::Graphics&` and a rectangle); `class Cassette : public juce::Component` (constructor `Cassette(EffectType, int number)` or `Cassette(const Preset&)`; paints shell, window with reels, printed label with number, name and colour per effect; `float hover` animated by timer; `setReelsSpinning(bool)`; `std::function<void(Cassette&)> onDragStart`; `juce::var getDragDescription()` returning `"effect:<type>"` or `"preset:<index>"`); `class LCDDisplay : public juce::Component` (`setText(juce::String name, juce::String status, int counter)`, cross-fade on change).

- [ ] **Step 1:** Test (headless, no display): `drag_description_roundtrip` (effect and preset cassettes parse back to the same type/index), `lcd_counter_format` (formats `00:00` style counter).
- [ ] **Step 2:** Run; expected FAIL.
- [ ] **Step 3:** Implement. Reels spin with `Timer` at 30 Hz; hover scale 1.0→1.06 eased; keep every paint routine free of allocations in loops where easy.
- [ ] **Step 4:** Run; expected PASS (UI headless tests link JUCE `juce_gui_basics` only if the platform supports it; otherwise the tests cover pure helper functions extracted to `Source/UI/DragDescription.h` and `LcdFormat.h`).
- [ ] **Step 5:** Commit `add cassette and LCD components`.

### Task 9: Boxes, deck, controls, editor

**Files:**
- Create: `Source/UI/CassetteBox.h`, `TapePlayer.h`, `EffectControls.h`
- Modify: `Source/PluginEditor.{h,cpp}`
- Test: `tests/test_deck_logic.cpp` (pure logic in `Source/UI/DeckModel.h`)

**Interfaces:**
- Consumes: `Cassette`, `LCDDisplay`, `Materials`, `Preset`, APVTS IDs (Tasks 6–8).
- Produces: `struct DeckModel { int selected = 0; EffectType slots[4]; void dropEffect(EffectType, int targetBay /* -1 = main bay */); void eject(); void dropPreset(const Preset&); }` with the rules of the spec ("Decisiones añadidas"); `CassetteBox(const juce::String& title, std::vector<std::unique_ptr<Cassette>>)` with `open()/close()` lid animation (ease ~350 ms); `TapePlayer : juce::Component, juce::DragAndDropTarget` with 4 bays, PLAY/STOP/EJECT buttons (APVTS `play` attachment), insertion/ejection slide animation; `EffectControls` showing the selected slot's controls from `paramLabel` with small panel-style knobs bound via `SliderAttachment`; `PluginEditor` laying out box | deck | box, resizable with fixed aspect (min 900×540) and scaled drawing.

- [ ] **Step 1:** Tests: `drop_on_main_fills_first_free`, `drop_on_full_replaces_selected`, `drop_on_bay_replaces_that_slot`, `drop_same_twice_is_allowed`, `eject_compacts_and_clamps_selected`, `eject_on_empty_is_noop`, `preset_replaces_chain_and_selects_first`.
- [ ] **Step 2:** Run; expected FAIL.
- [ ] **Step 3:** Implement `DeckModel`, then the components and editor; editor writes to APVTS through the model on drop; LCD shows active name and `ACTIVE`/`BYPASS`.
- [ ] **Step 4:** Run `dsp_tests`; expected PASS. Compile the plugin target in CI (Task 10) as the check for the UI code.
- [ ] **Step 5:** Commit `add deck, boxes, controls and editor`.

### Task 10: Windows build, README and handoff

**Files:**
- Create: `.github/workflows/windows-vst3.yml`, `README.md`

**Interfaces:**
- Consumes: CMake targets from Task 1.

- [ ] **Step 1:** Workflow: on push and manual dispatch, `windows-latest`, configure `cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DBAU_BUILD_PLUGIN=ON`, build `Release`, run `dsp_tests`, zip `BAU TAPE LIBRARY.vst3` as an artifact.
- [ ] **Step 2:** README: Windows install (copy to `C:\Program Files\Common Files\VST3`, rescan in FL Studio / Ableton), how to build locally with Visual Studio, JUCE licensing note, and a "what has not been tested" list (UI on screen, drag-and-drop, host loading).
- [ ] **Step 3:** Run the full Linux verification: `cmake --build build --target dsp_tests && ./build/tests/dsp_tests` and confirm `0 failed`.
- [ ] **Step 4:** Zip the project (excluding `build/`) into `BAU-TapeLibrary.zip` and send it to the user with a short note: what was verified, what wasn't, and how to run the workflow.
- [ ] **Step 5:** Commit `add windows workflow and readme`.
