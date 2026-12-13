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

## 2026-12-06 - Note toggle, MIDI Macro, and sweep fixes
- MIDI note behavior changed to **toggle** by default (note press toggles target on/off; note release ignored for toggle). CC/Pitch Bend/Program Change unchanged.
- Added **MIDI Macro** action (button + menu item: "MIDI Macro (one MIDI control to many targets)").
  - Flow: capture MIDI first -> touch multiple target parameters -> Confirm assignments (or Cancel).
  - Each target is staged as a separate normal slot in the selected mapping.
  - New slots copy the same MIDI binding and use current slot Min/Max/Slew defaults.
  - Includes status messages, no-free-slots warning, and duplicate staged target prevention.
- Sweep fixes:
  - Fixed MIDI Macro target capture in widget (`ASSIGN_MACRO_TARGETS` was not included in touch-capture condition).
  - Locked assign/MIDI Macro to starting context/mapping so selection changes mid-assign do not save to wrong mapping.
  - Added `onReset()` cleanup for note toggle/assignment state.
- Built successfully. Test build packaged/copied only when user explicitly requested.
- Deferred possible task (2026-12-10, do not implement without explicit future user go-ahead): opt-in spoken MIDI-move feedback without moving focus, via macOS accessibility announcement from a throttled worker thread (default Off, appended param). User declined for now: any crash risk is unacceptable in a live environment. Full risk/design note recorded in the main workspace MemoryWrites.md (2026-12-10 entry on deferred ConFlyp/Map23 spoken MIDI feedback). The existing Status-parameter bump alone is not reliable enough and focus-stealing is explicitly unwanted.

## 2026-12-11 - Rename dialogue (matches Quant8 flow)

- Owner requested ConFlyp renaming to follow the Quant8 flow while keeping ConFlyp's select-first-on-panel behaviour.
- Removed the inline context-menu text fields ("Rename selected context/mapping (type then Enter)" labels + fields).
- Context menu now has "Rename selected context..." and "Rename selected mapping..." items. Activating one closes the menu and opens a centred rename dialogue (`ConFlypRenameDialog` overlay): heading, text field pre-filled with the selected context/mapping name and focused on open (Tab chains to OK), hint line, OK and Cancel buttons. Enter in the field or OK commits; Escape, Cancel, or clicking outside cancels. Selection indices are captured when the dialogue opens.
- Commit semantics preserved exactly: non-empty text only; undo via existing `pushUndo` with dataToJson snapshots ("rename ConFlyp context"/"rename ConFlyp mapping"); status announcements unchanged ("Context renamed to %s." / "Mapping renamed to %s.").
- Built clean (`-Wall -Wextra`), packaged plain-named `ConFlyp-mac-arm64.vcvplugin` to `/Users/studiomac/Desktop/test builds/mac/vcv rack plugins/ConFlyp/`, clean-installed in Rack. Installed `plugin.dylib` SHA-256 `308d0eee4099f0b3dfc40f0d403012ac352668f4cd94dfa11c0b13809a99138c`, verified identical to dist. Restart Rack to pick up. Owner runtime testing of dialogue focus/button activation pending.

## 2026-12-11 (later) - Rename flow reverted to inline menu fields (RackAccess native prompt)

- Owner re-test in Quant8 showed the custom dialogue overlay never appears under RackAccess: RackAccess captures plugin menus into its own native macOS menus, tracks keyboard focus internally (never sets Rack's selected widget during tab navigation), and its supported text-entry path is converting menu TextFields into "Edit ..." items opening its own native prompt dialog with OK/Cancel (platformPromptValue).
- ConFlyp renaming reverted from the custom dialogue overlay to the original inline context-menu fields ("Rename selected context/mapping (type then Enter):" + pre-filled fields), restoring exact prior behaviour including pushUndo dataToJson snapshots, non-empty-only commits, and status announcements. Under RackAccess each field now presents as the native Edit dialogue; with a mouse it is the classic type+Enter menu field.
- Same revert applied across Quant8, FD16, FD16 Expander, Crossfire, Crossfire Expander, Librarian Legend in the same pass. Rebuilt clean, packaged plain-named, clean-installed. Installed plugin.dylib SHA-256 6aa10abe57a91dc96c80b1134d07ae879455714adc77b3e60e771b7c43d42430, verified identical to dist. Restart Rack to pick up. Owner re-test pending.

## 2026-12-11 (later) - Rename labels removed (dimmed-label trap)

- Same fix as the other suite modules: the "Rename selected context/mapping (type then Enter):" MenuLabels render in RackAccess menus as dimmed non-selectable lines and were mistaken for the rename options themselves. RackAccess derives its converted "Edit ..." item label from the text field's placeholder (textFieldLabel()), not from preceding labels.
- Removed both MenuLabels; fields now carry placeholders "Rename selected context" / "Rename selected mapping" (also shown as grey placeholder text for mouse users). The converted menu now has a single enabled Edit item per field opening the native dialogue. Commit/undo/status behaviour unchanged from the restored inline-field version.
- Rebuilt clean, packaged plain-named, clean-installed. Installed plugin.dylib SHA-256 a612942ce797246f59e01d9bbcf0e44694741c703b40e699e2e41920120cae9c, verified identical to dist. Restart Rack to pick up. Owner re-test pending.

## 2026-12-11 (later) - Rename commits deferred for RackAccess native prompt path

- Owner re-test in Quant8 showed the same failure mode in the restored inline fields: RackAccess's native Edit dialogue applies text via TextField::setText() (ChangeEvent/onChange), never synthesising Enter, so onSelectKey-only commits were silently dropped while appearing to succeed.
- Fix: ConFlyp context/mapping rename fields now record pending renames on onChange (kind + captured context/mapping indices + text, WeakPtr to field); module widget step() commits via the new commitPendingRename() once the field is destroyed. Enter in the field still commits immediately (and clears pending); Escape clears pending. Commit semantics preserved exactly (non-empty only, pushUndo dataToJson snapshots, same status strings) — logic centralised in module commitRename(kind, ctx, map, text).
- Same pattern applied to Quant8, Librarian Legend, FD16, FD16 Expander, Crossfire, Crossfire Expander. Rebuilt clean, packaged plain-named, clean-installed. Installed plugin.dylib SHA-256 425a81d7bf0e5d805ce3349617ea58dfa31a19f75d7728fdc24dce39e66a9a57, verified identical to dist. Restart Rack to pick up. Owner re-test pending.

## 2026-12-12 - ConFlyp explained document

- Owner requested a plain-English document explaining what ConFlyp does, its current limitations, and its proposed role in the live set.
- Created `ConFlyp_Explained.md` in this project folder from the current source (`src/ConFlyp.cpp`, post-panel-redesign build) cross-checked against `ConFlyp_Design_Spec.md`: contexts/mappings/slots, Edit vs Live play, assign flow, MIDI Macro, slot editor, navigation triggers, renaming, copy/paste/export; panel layout after Chunk 9; honest limitations including silent live moves (spoken feedback deferred for crash safety, owner decision 2026-12-10), no MIDI-out/hardware follow-back and knob jump, slew stored but not applied in `applyAssignment`, fixed ceilings (16x4x92, 4 controllers), learnable message types only, controller-slot (not device-name) matching, module-ID target fragility, duplicate-assignment behaviour, navigation-consumes-message, trigger debounce, touch-capture via Rack (RackAccess keyboard-focus capture untested), non-undoable slot learn/clear, and the unenforced per-context Enabled flag. One accuracy fix in-pass: direct context-switch triggers always set the active context even in Edit mode, unlike next/prev and mapping triggers.
- Proposed live role documented: Session Mod runs internal scene/sequence logic, ConFlyp is the tactile performance surface, VoiceOver/RackAccess runs setup; contexts as songs/sections, mappings as layers, macros as gestures, note toggles for mutes; pre-gig build/rehearse/export workflow and by-ear test-first list.
- Documentation only: no code, IDs, plugin.json, or installed build changed. No repackage needed. Owner runtime testing items listed in the document remain pending.
- Correction (owner instruction, 2026-12-12): `ConFlyp_Explained.md` moved from this project folder to the main workspace folder `/Users/studiomac/Documents/open code projects/VCV Rack accessible modules/ConFlyp_Explained.md` (SHA-256 e0a0c6c925b2647f2a3ce5256081f583169d0b357ff08768b43de877087476ee, verified identical before/after the move; no content change, no self-path references inside the document). The entry above recording its creation in this folder is superseded by this move.
