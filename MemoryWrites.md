# Memory Writes - ConFlyp

Persistent project memory for the agent across sessions. Update this file when decisions are made, builds are made, issues are found, or important context changes.

## 2026-12-05 - Initial concept/spec

### Project
- Working name: `ConFlyp` (may change)
- Brand: Warrior Audio Labs
- Separate VCV Rack plugin/module (not map23)
- Purpose: live performance MIDI context-switching module

### Confirmed by user
- One active context at a time; other contexts stored for later recall.
- Setup MIDI controllers/channels first.
- Select context slot, open context menu, click assign/start assignment.
- Assign controls by touching VCV target then moving MIDI control (group-learn style), staged in memory.
- Confirm assignments to save; cancel to discard.
- Rename context option.
- Context switch MIDI learn (map a MIDI button/control to switch to context).
- Cross-machine compatibility via patch JSON + export/import JSON.
- User agreed with recommendations: only active context responds; switching mappings only (no surprise value resets in v1).

### Files created
- `AGENTS.md`
- `ConFlyp_Design_Spec.md`
- `MemoryWrites.md`

### Next step
- Refine v1 details (slot counts, context-switch MIDI types, mapping capacity, exact menu names/workflow).

## 2026-12-05 - v1 size decision
- User confirmed v1 trial size: **16 contexts, 1 mapping per context** (initial).
- Updated decision: **16 contexts, 4 mappings per context**.


## 2026-12-05 - Name change and navigation feature
- Module/project name changed to **ConFlyp** (Warrior Audio Labs). Project folder renamed to `/Users/studiomac/Documents/open code projects/ConFlyp/`.
- Confirmed feature: context menu option to assign MIDI encoder/buttons to move/select between mappings within a context.


## 2026-12-05 - v1 behavior decisions
- Context switch triggers: MIDI notes/buttons, CC, and Program Change allowed.
- Next/previous context actions included in v1 (MIDI-learnable).
- Mapping navigation: user can choose either two MIDI buttons (prev/next) or encoder/CC to move between mappings within a context.
- Each mapping stores map23-style settings (target + MIDI type/channel/number + min/max/slew/enabled).
- Mappings must also be bound to MIDI controller/device (as well as channel and other message info), with cross-machine portability considerations.

## 2026-12-05 - Implementation plan
- Added `ConFlyp_Implementation_Plan.md` (scaffold, data model, core behavior, MIDI binding/portability, UI/accessibility, quality pass).


## 2026-12-05 - Scaffold
- Created plugin skeleton (plugin.json, Makefile, src, res, .gitignore).
- Minimal ConFlyp module compiles (basic param IDs, 16 contexts / 4 mappings data model skeleton).
- Git repo initialized and initial commit created: `a9cdaf9` "Initial ConFlyp scaffold and design docs".
- Next: lock JSON schema/device-binding data format, then implement behavior phases.

## 2026-12-05 - JSON schema locked (v1 skeleton)
- Added JSON save/load skeleton for contexts/mappings/MIDI bindings (`formatVersion` 1).
- MIDI binding fields stored: deviceName, driverId, deviceId, channel, type, number.
- Cross-machine fallback noted: match by device name when available; keep binding if unavailable.
- Build passes.

## 2026-12-05 - Major scope clarification (from user)
- User clarified terminology: "mapping" = a set of different MIDI controls.
- New required structure: each context has **4 mappings**.
- Each mapping must support **up to 4 MIDI controllers** and **up to 92 physical controls**.
- This is much larger than the current scaffold (which assumed 4 mappings per context but 1 control assignment per mapping and 1 module MIDI device).
- Needs architecture/UI redesign before implementation (data model, MIDI routing per controller, assignment flow, storage, RackAccess navigation).

## 2026-12-05 - Docs rewritten for clarified structure
- Rewrote `ConFlyp_Design_Spec.md` and `ConFlyp_Implementation_Plan.md` to match clarified model.
- Clarified terminology: context = performance slot; mapping = set of MIDI controls; control assignment = one MIDI control -> one VCV target.
- Current scaffold/build is outdated against this structure and needs rework.

## 2026-12-05 - Design decisions confirmed (batch)
- 92 physical controls = 92 control assignments per mapping (1 MIDI control -> 1 VCV target each).
- 4 MIDI controller device selectors (Controller 1-4). If only one MIDI controller is present, default to that one.
- Assignment flow: select context/mapping, do assigning, controls are placed in slots automatically (auto-next free slot). Status must remain readable.
- 4 controller selectors will live in the context menu (Controller 1-4 MIDI device), with clear labels.\n- Two modes: Edit mode and Live play mode. In Edit mode mapping navigation changes selected mapping for editing only; in Live play mode it changes active mapping for performance only.\n- Mode will be a single panel switch/param: Edit / Live play (recommended and confirmed).\n- Controller learn/source identification: auto-detect from Controller 1-4 selections; if only one controller is set up/present, default to Controller 1.\n- Design decisions now sufficient to start redesign/build pass.\n
## 2026-12-05 - Rebuild started (foundation)
- Replaced scaffold with new data model: 16 contexts x 4 mappings x 92 control assignments.
- Added 4 MIDI controller inputs/selectors (context menu Controller 1-4 MIDI device).
- Added Mode switch (Edit/Live play), selected/active context+mapping params, status, assign/confirm/cancel.
- Auto-assign flow in Edit mode: touch target -> move MIDI -> staged to next free slot; confirm saves, cancel discards.
- MIDI learn auto-detects controller source (which of 4 inputs).
- Context switch + next/prev context + mapping nav (next/prev/encoder) MIDI learn.
- Live mode applies active context+active mapping only.
- JSON save/load + export/import (formatVersion 2).
- Build/dist passes. Not copied to Desktop test builds.
- Gaps still to do: copy/paste, rename, per-slot review/edit UI, debounce, undo/history, clearer default-controller behavior, more status/readouts.

## 2026-12-05 - Finish pass
- Control-agnostic mapping: MIDI values map linearly to target param range (buttons can control sliders, continuous can control buttons). Note off supported for mappings.
- Added copy/paste mapping and context, clear context/mapping/navigation actions, mapping status count action.
- Added export/import menu actions.
- Build/dist passes: `ConFlyp-2.0.0-mac-arm64.vcvplugin`.
- Remaining limits: no rename-context text UI (use JSON export/import), no per-slot manual editor screen (auto-assign + clear/copy/paste workflow), no undo history/debounce polish yet.

## 2026-12-05 - Unfinished items implemented (pass)
- Added focused control-slot editor params: Control slot, Slot enabled, Slot controller, Slot MIDI type/channel/number, min/max/slew, Learn slot MIDI, Clear slot.
- Added auto-sync of selected slot params and slot MIDI learn.
- Added context rename text field in context menu (type + Enter).
- Added basic undo/history for confirm/import/clear/paste/rename.
- Added simple debounce for context/mapping trigger actions.
- Control-agnostic mapping retained.
- Build/dist passes: `dist/ConFlyp-2.0.0-mac-arm64.vcvplugin`.

## 2026-12-05 - Recommendations implemented
- Context next/previous now follows mode: Edit mode changes selected context, Live mode changes active context.
- Added "Set active context = selected context" and "Set active mapping = selected mapping" menu actions.
- Added per-slot target learn (button + armed touch capture).
- Added selected slot details status action and richer slot-selection status (target + controller/type/channel/number).
- Added mapping rename menu text field.
- Build/dist passes.

## 2026-12-05 - Sweep pass (bugs/accessibility/stability/cleanup/refinements)
- Fixed NaN/Inf guards in applyAssignment.
- Removed dead statusDirty field and fixed stale binding-match comment.
- Slot param edits now apply only in Edit mode.
- Learn/assign armed states are disarmed/canceled safely when switching to Live mode.
- Added "Cancel learn/assign actions" menu item.
- Added learn-slot-target/midi edit-mode guards.
- Kept trigger debounce and controller-source matching strict by controller input index.
- Verified build + dist pass.
