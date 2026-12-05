# ConFlyp Implementation Plan (v1, code-complete target)

This plan is for building `ConFlyp` as a separate VCV Rack plugin (Warrior Audio Labs).
Tasks are code-complete when implemented and verified by build/static checks; user runtime testing happens at end of full build cycle.

## Phase 0 - Scaffold
- [ ] Create plugin skeleton (`plugin.json`, `Makefile`, `src/plugin.hpp`, `src/plugin.cpp`, `src/ConFlyp.cpp`, `res/ConFlyp.svg`, `.gitignore`)
- [ ] Set metadata: brand Warrior Audio Labs, plugin/module `ConFlyp` (working name), version `2.0.0` (Rack 2 ABI), license GPL-3.0-or-later
- [ ] Confirm build with `RACK_DIR=$HOME/Rack-SDK make -j4`

## Phase 1 - Data model (stable IDs/order)
- [ ] Define constants: 16 contexts, 4 mappings per context
- [ ] Context data: name, enabled, switch trigger (device binding + type/channel/number), 4 mappings
- [ ] Mapping data (map23-style): enabled, hasTarget, target module/param IDs+names, MIDI device binding, message type, channel, number, min/max/slew, runtime state
- [ ] Global/module state: active context, selected context, selected mapping, MIDI input settings, status
- [ ] Params/controls grouped contiguously (context selection/navigation, assignment actions, status, per-mapping settings)

## Phase 2 - Core behavior
- [ ] One active context at a time; only active context mappings respond to MIDI
- [ ] Context selection vs active context handled clearly (separate concepts)
- [ ] Assignment flow (staged): Assign to context -> touch target -> move MIDI -> stage mapping -> repeat up to 4 -> Confirm assignments / Cancel assignments
- [ ] Auto-advance mapping slot within context during assignment
- [ ] Learn context switch for selected context (MIDI note/CC/program change)
- [ ] Next/previous context MIDI actions (MIDI-learnable)
- [ ] Mapping navigation controls (MIDI-learnable): either two buttons (prev/next) or encoder/CC selection
- [ ] Missing target handling and safe no-crash behavior

## Phase 3 - MIDI binding and portability
- [ ] Bind all MIDI-learned assignments to MIDI controller/device + channel/message details
- [ ] Define cross-machine fallback strategy when bound device is unavailable (safe default behavior, no crash)
- [ ] JSON save/load (`dataToJson`/`dataFromJson`) for all contexts/mappings/settings
- [ ] Export/import JSON menu actions (versioned format, clamped/validated import)

## Phase 4 - UI / accessibility
- [ ] Standard Rack widgets only; no hidden gestures
- [ ] Clear labels for every param/menu item (context/mapping numbers, active context, switch/nav actions)
- [ ] Status param/text feedback for learn/assign/switch actions
- [ ] No focus-stealing traps; preserve keyboard navigation
- [ ] Context menu actions for assign/confirm/cancel/rename/learn switch/clear/copy/paste/export/import

## Phase 5 - Quality pass
- [ ] Build + dist pass
- [ ] NaN/Inf safety for mapped values
- [ ] Undo/history for menu edits and assignment commits
- [ ] No-op undo prevention
- [ ] Memory/docs updated

## Risks to watch
- Device-binding portability across machines (names/IDs differ)
- Confusing “selected context” vs “active context”
- Accidental context switches (need debounce/clear trigger rules)
- Group-assignment complexity (keep staged flow explicit)
