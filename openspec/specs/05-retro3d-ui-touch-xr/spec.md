# Low-Res Realistic Retro 3D, M&M UI, Mobile Touch & WebXR Specification

## Purpose
Defines the low-resolution realistic retro-3D visual presentation, the classic Might & Magic IV/V frame interface, and cross-platform Desktop, Mobile Web touch, and Stereo WebXR controls.

## Requirements

### Requirement: Low-Resolution Realistic 3D Rendering with Meshes, Voxels, and Sprites
The renderer SHALL activate `lowres_realism` (`eng.render.set_retro`) combining 3D meshes, greedy-meshed voxel dungeons/structures, and billboard/directional sprites with dynamic shadows, SSAO, volumetric fog and Mie sun scatter, bloom, Gerstner water, Planck blackbody fire, curl smoke particles, and `eng.sim.*` systemic fire/water/smoke/electricity hazards.

#### Scenario: Combat spells and torches interact with systemic simulation
- **WHEN** a fire spell or torch ignites oil or wood inside a low-res realistic dungeon pocket
- **THEN** dynamic point lighting, blackbody flame particles, and `eng.sim` smoke/heat propagation update inside the scene

### Requirement: Classic Might & Magic IV/V Frame HUD and Management Modals
The interface (`band_ui`) SHALL present the low-res 3D viewport framed by the 6-slot active emotion portrait bar (reacting live to all 27 emotions, animated variants, HP/SP, and conditions), compass/minimap, combat action bar, speech/thought log, infinite-roster Camp/Tavern modal, Character Creator, and AI Provider Settings modal.

#### Scenario: Live portrait reaction during combat and banter
- **WHEN** an active companion speaks, casts a spell, or falls unconscious
- **THEN** their HUD portrait cell switches to the matching emotion or condition overlay and highlights the active speaker

### Requirement: Cross-Platform Desktop, Auto-Touch Web, and Stereo WebXR
The application SHALL build and run on Windows, Linux, macOS, Emscripten Web (automatically switching to responsive touch controls for movement, turns, combat actions, and modal overlays on mobile/touch viewports), and Stereo WebXR (`immersive-vr`).

#### Scenario: Mobile viewport activates touch controls automatically
- **WHEN** the Web build opens on a touch-capable or narrow mobile viewport
- **THEN** the Web shell exposes on-screen tile-step D-pad, turn arrows, and tap-to-act combat controls while keeping the 6-portrait strip readable
