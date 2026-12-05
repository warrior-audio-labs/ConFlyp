# ConFlyp Design Spec

## Summary
ConFlyp is a separate VCV Rack module for live performance **MIDI context switching**.

It lets one MIDI controller (or controllers) control different sets of VCV Rack parameters depending on the active context. Only one context is active at a time.

Name: **ConFlyp**.  
Brand: **Warrior Audio Labs**.

## Core concept
- Module has **context slots** (like map23 has mapping slots).
- Each slot is a **context** (a performance page/bank).
- Each context contains its own set of MIDI-to-parameter mappings.
- User assigns mappings to a context, confirms them, then can switch contexts live.
- Switching context makes that context’s mappings active; other contexts remain stored but inactive.

## Confirmed decisions
- Separate module/plugin (not part of map23).
- One active context at a time; inactive contexts stored for later recall.
- Cross-machine compatibility: patch JSON save/load + export/import JSON.
- RackAccess-first: standard widgets/params/menus, clear names, contiguous grouping, no hidden gestures.
- MIDI device/channel setup happens first (like map23).
- Context switch is MIDI-learned (e.g. button) via explicit context-switch mapping.
- v1 should switch mappings only (no surprise value reset/morph unless added later).

## User workflow (v1)

### Setup
1. Add ConFlyp module.
2. Select MIDI device in module menu (and channel/filter settings as needed).
3. Select a context slot.

### Assign mappings to a context
1. Select context slot (e.g. Context 1).
2. Open module menu and choose **Assign to context**.
3. Touch a VCV target control.
4. Move a MIDI control.
5. ConFlyp stages that mapping in memory (not saved yet) and auto-advances to the next mapping slot in that context.
6. Repeat target -> MIDI for up to 4 mappings per context.
7. Choose **Confirm assignments** to save staged mappings into the selected context.
8. Choose **Cancel assignments** to discard staged mappings.

This is similar to map23 group learn, but mappings belong to the selected context.

### Name context
- User can rename the selected context (e.g. “Intro”, “FX”, “Mixer”).
- Rename uses a standard text/menu interaction (accessible), not hidden gesture.

### Switch contexts live
1. User maps a MIDI control to context switching (menu action: **Learn context switch** for selected context, or a dedicated context-switch learn flow).
2. During performance, pressing that MIDI control activates that context.
3. Status shows active context clearly (e.g. `Active context: 2 - FX`).

### Move between mappings within a context
- Context menu option to assign MIDI controls (encoder or buttons) to move/select mapping slots within the active context (e.g. next/previous mapping). User can choose either two buttons (prev/next) or an encoder/CC.
- This lets the user navigate the 4 mappings in a context from the MIDI controller.

## Suggested controls/UI (RackAccess-friendly)
### Main params
- `Context` (slot selector)
- `Active context` (display/select/readout as appropriate)
- `Status` (readable status param)
- `Assign to context` (button/menu action equivalent)
- `Confirm assignments` (button/menu action equivalent)
- `Cancel assignments` (button/menu action equivalent)

### Context menu actions
- MIDI setup (device/channel)
- `Assign to context`
- `Confirm assignments`
- `Cancel assignments`
- `Rename selected context...`
- `Learn context switch for selected context`
- `Clear context switch for selected context`
- `Learn mapping navigation control` (encoder/buttons to move between mappings in a context)
- `Clear mapping navigation control`
- `Clear selected context mappings`
- `Copy selected context`
- `Paste selected context`
- `Export contexts/config (JSON)...`
- `Import contexts/config (JSON)...`

(Exact final names can change, but must stay clear.)

## Context data model (conceptual)
Each context stores:
- Context name
- Enabled flag
- Context-switch MIDI trigger (type/channel/number/value rule)
- 4 mappings per context in v1 (each mapping: target param + MIDI controller/device + MIDI message + min/max/slew/etc.)
- Optional metadata (color not required)

Only mappings in the active context are applied to MIDI input.

## Behavior rules
- One active context at a time.
- Context switch is explicit and debounced (avoid accidental double-switch).
- If a context has no mappings, it can still exist and be switched to.
- Missing targets are reported but do not crash.
- Normal MIDI mapping behavior reuses safe patterns from map23 (clear status, no focus traps, standard controls).

## MIDI binding
- All MIDI-learned assignments are bound to a specific MIDI controller/device as well as channel and message details.
- This includes: mapping controls, context-switch triggers, and mapping-navigation controls.
- JSON stores per-binding: `deviceName`, `driverId`, `deviceId` (last-known), `channel`, `type`, `number`.
- Cross-machine fallback strategy (v1): match by device name when available; if not found, keep binding stored and allow rebind (do not crash). Exact runtime matching rules will be finalized during implementation.

## Cross-machine portability
- Save all contexts in patch JSON.
- Export/import JSON menu actions.
- Versioned JSON format (`conflyp-contexts` or similar, formatVersion 1).
- Validate/clamp on import; ignore unknown fields.

## Confirmed v1 numbers
- **16 contexts**
- **4 mappings per context**

## Confirmed v1 decisions
- Context switch triggers can be learned from **MIDI notes/buttons, CC, and Program Change**.
- Mapping navigation within a context supports **either/or**: two MIDI buttons (previous/next) or an encoder/CC-style control (user chooses).
- Each mapping stores map23-style settings: target + MIDI controller/device binding + MIDI message type/channel/number + min/max/slew/enabled.

## Open design details to confirm later
- Whether switching can also send a “default value” on entry (default: no).
