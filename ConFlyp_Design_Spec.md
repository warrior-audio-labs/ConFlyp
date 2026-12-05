# ConFlyp Design Spec

## Summary
ConFlyp is a separate VCV Rack module (Warrior Audio Labs) for live performance **MIDI context switching**.

It lets one setup control different sets of VCV Rack parameters depending on the active context. Only one context is active at a time.

Name: **ConFlyp**.

## Terms (important)
- **Context**: a performance slot (like a page/bank). ConFlyp has 16 contexts.
- **Mapping**: a set of MIDI controls inside a context. Each context has 4 mappings.
- **Physical control / control assignment**: one MIDI control bound to one VCV target parameter (with settings).

This avoids confusion with older wording.

## Confirmed v1 structure
- **16 contexts**
- **4 mappings per context**
- **Up to 4 MIDI controllers per mapping**
- **Up to 92 physical control assignments per mapping**

## Core behavior
- One **active context** at a time.
- Inactive contexts are stored but do not respond to MIDI.
- Within the active context, the user can select/move between the 4 mappings.
- A mapping contains up to 92 physical control assignments.
- Context switching changes which context is active (mappings only; no surprise value reset on entry in v1).

## MIDI binding requirements
- All MIDI-learned assignments are bound to MIDI controller/device **and** channel/message details.
- This includes:
  - physical control assignments
  - context-switch triggers
  - next/previous context triggers
  - mapping-navigation controls
- Each mapping supports up to 4 MIDI controllers total.
- Cross-machine portability: store device name plus IDs/channel/type/number in JSON. If a device name is unavailable on another machine, keep the binding stored and allow rebind (no crash).

## User workflow (intended)
### Setup
1. Add ConFlyp.
2. Configure MIDI controllers/devices (up to 4 per mapping, as designed).
3. Select a context.

### Assign controls in a mapping
1. Select context and mapping.
2. Choose **Assign to context/mapping**.
3. Touch a VCV target control.
4. Move a physical MIDI control.
5. ConFlyp stages that control assignment (target + MIDI controller/device + channel/type/number + settings).
6. Repeat up to 92 controls.
7. Choose **Confirm assignments** to save staged assignments.
8. Choose **Cancel assignments** to discard staged assignments.

### Switch contexts live
- Learn MIDI triggers for specific contexts and/or next/previous context.
- Trigger types allowed: **Note, CC, Program Change**.
- Status clearly shows active context (name/number).

### Move between mappings within a context
- User can assign MIDI controls to move/select mapping slots within the active context.
- Either/or (user choice): two buttons (previous/next) or encoder/CC selection.

## Control/settings per physical control assignment
Map23-style fields (per assignment):
- enabled
- VCV target (module/param)
- MIDI controller/device binding
- MIDI message type
- MIDI channel
- MIDI number
- min
- max
- slew

## RackAccess/UI requirements
- Standard Rack widgets/params/menus only; no hidden gestures.
- Clear, specific names.
- Contiguous functional groups in panel layout and RackAccess tab order.
- Focused/indexed controls for: selected context, active context, selected mapping, selected control slot, status.
- Status text/Status param feedback for learn/assign/switch/navigation actions.
- No focus-stealing during learn/capture.

## Context menu actions (planned)
- MIDI setup (controller/device selections)
- Assign to mapping
- Confirm assignments
- Cancel assignments
- Learn context switch for selected context
- Clear context switch for selected context
- Learn next context trigger
- Learn previous context trigger
- Learn mapping navigation controls (prev/next buttons or encoder/CC)
- Clear mapping navigation controls
- Clear selected mapping
- Copy/paste mapping
- Copy/paste context
- Export config JSON
- Import config JSON
- Rename selected context (accessible method to be decided; JSON export/import fallback is acceptable interim)

## JSON/persistence
- Save/load all data in patch JSON.
- Export/import JSON menu actions.
- Versioned format (`conflyp-config`, formatVersion 1+ as needed).
- Validate/clamp on import; ignore unknown fields.
- Must store enough device info for cross-machine rebind.

## Confirmed design decisions (2026-12-05)
- **92 physical controls = 92 control assignments per mapping** (each assignment = 1 MIDI control mapped to 1 VCV target).
- **4 MIDI controller device selectors** (Controller 1-4). If only one MIDI controller is present, default to that one.
- **Assignment flow:** user selects a context/mapping, does assigning, and controls are placed into slots automatically (auto-next free slot). No manual slot picking required for normal assignment.
- Slot placement/status must still be visible/readable for accessibility (clear status like “Assigned to slot 12”).

## Confirmed design decisions (2026-12-05)
- **92 physical controls = 92 control assignments per mapping** (each assignment = 1 MIDI control mapped to 1 VCV target).
- **4 MIDI controller device selectors** (Controller 1-4) in the **context menu** (clear labels). If only one MIDI controller is present, default to that one.
- **Assignment flow:** user selects a context/mapping, does assigning, and controls are placed into slots automatically (auto-next free slot). No manual slot picking required for normal assignment.
- Slot placement/status must still be visible/readable for accessibility (clear status like “Assigned to slot 12”).

## Confirmed design decisions (2026-12-05)
- **92 physical controls = 92 control assignments per mapping** (each assignment = 1 MIDI control mapped to 1 VCV target).
- **4 MIDI controller device selectors** (Controller 1-4) in the **context menu** (clear labels). If only one MIDI controller is present, default to that one.
- **Assignment flow:** user selects a context/mapping, does assigning, and controls are placed into slots automatically (auto-next free slot). No manual slot picking required for normal assignment.
- Slot placement/status must still be visible/readable for accessibility (clear status like “Assigned to slot 12”).
- **Two modes:** Edit mode and Live play mode.
  - In **Edit mode**, mapping navigation changes the **selected mapping for editing** only.
  - In **Live play mode**, mapping navigation changes the **active mapping for performance** only (does not change edit selection).
- **Mode control:** one panel switch/param labeled Mode (Edit / Live play).

- **Controller identification during learn:** auto-detect which controller the MIDI came from by matching incoming message to Controller 1-4 selections. If only one controller is set up/present, default to Controller 1.

## Open design decisions
- None currently blocking the first redesign pass.

