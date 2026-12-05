# ConFlyp Implementation Plan (revised for clarified structure)

## Status
Current scaffold exists but is **out of date** for the clarified structure.
Current code supports only 1 module MIDI device and 1 assignment per mapping slot. It must be reworked.

## Target structure (confirmed)
- 16 contexts
- 4 mappings per context
- Each mapping supports up to 4 MIDI controllers
- Each mapping supports up to 92 physical control assignments

## Phase 1 - Design lock
- [ ] Confirm remaining structure decisions:
  - 4 MIDI controllers represented as 4 MIDI device selectors/inputs
  - 92 physical control assignments per mapping (one MIDI control -> one VCV target each)
  - Focused control-slot editor (map23-style) for accessibility
  - Mapping navigation behavior (selected mapping vs active mapping) defined clearly
- [ ] Define stable IDs and JSON schema for contexts/mappings/controllers/control-assignments
- [ ] Define RackAccess tab/order groups

## Phase 2 - Core data model + UI skeleton
- [ ] Replace scaffold data model with confirmed structure
- [ ] Add focused selectors: Context, Active context, Mapping, Control slot
- [ ] Add 4 controller selectors/bindings for the active mapping
- [ ] Add control-assignment editor params (enabled, type, channel, number, min, max, slew, target display/status)
- [ ] Build/compile skeleton

## Phase 3 - MIDI learn/assignment
- [ ] Assignment flow for selected control slot: target learn -> MIDI learn -> stage/confirm
- [ ] Support controller source identification (which of 4 controllers)
- [ ] Support 92 control assignments per mapping
- [ ] Confirm/cancel staged assignments
- [ ] Status feedback for every step

## Phase 4 - Context/mapping switching
- [ ] Active-context switching (specific context + next/previous)
- [ ] Mapping navigation (prev/next or encoder/CC, user choice)
- [ ] One active context at a time; only active context responds
- [ ] Debounce/duplicate-trigger protection

## Phase 5 - Persistence and portability
- [ ] Patch JSON save/load (versioned)
- [ ] Export/import JSON
- [ ] Cross-machine device matching fallback by device name; safe rebind when missing
- [ ] Copy/paste mapping/context

## Phase 6 - Quality
- [ ] Build + dist
- [ ] Undo/history for commits/edits
- [ ] No-op undo prevention
- [ ] NaN/Inf safety
- [ ] Docs/memory update

## Risks / complexity
- Data size (16*4*92 assignments) needs careful JSON/perf handling.
- 4-controller routing must be explicit and understandable for VoiceOver users.
- UI can become confusing unless focused-slot pattern is strict.
- Terminology must stay consistent in UI ("context", "mapping set", "control assignment").
