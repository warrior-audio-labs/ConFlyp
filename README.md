# ConFlyp

This is ConFlyp. A VCV rack plugin, and I believe it adds something very special to VCV rack. I am a blind user, and I wanted to control VCV rack with a MIDI control that I have in my studio. I wanted a way to assign different buttons to different parts of the controller and move through them at the press of a button. This plugin uses something called contexts. A context is the state of a particular set of controls, for example, mixer or effects. You map different controls to different contexts and move through these contexts at the press of a button. This was designed for blind people to use VCV rack in a more accessible way, as well as for my own personal use. It is completely compatible with the rack access plugin and should be 100% usable by those blind users using screen readers. It was vibe coded with AI, open code specifically. I am not a software developer and I do not claim to be. If you are a user then feel free to enjoy this plugin and report any bugs or errors that you find. And if you are a developer and feel that you can contribute to this project meaningfully and make meaningful improvements to the plugin, then I look forward to your contributions.

An accessible live-performance MIDI context-switching module for VCV Rack,
built RackAccess-first. ConFlyp lets one MIDI setup control different sets of
Rack parameters depending on the active context — 16 contexts, each with 4
mappings of up to 92 physical control assignments (up to 4 MIDI controllers
per mapping) — with staged assign/confirm/cancel, per-assignment min/max/slew,
MIDI macro, and context/mapping switch triggers, all spoken clearly under
VoiceOver. No audio or CV ports: ConFlyp is a MIDI control layer.

## Using ConFlyp with VoiceOver and RackAccess

**Modes:** **Mode** switches between Edit and Live play. In Live play, MIDI
controls drive their assigned Rack parameters; in Edit, you build mappings.

**Contexts and mappings:** **Context** selects the context you are editing;
**Active context** is the one currently responding to MIDI (only one context
is active at a time; inactive contexts are stored but silent). **Mapping**
selects the mapping within the context; **Active mapping** is the live one.
**Status** speaks learn, assign, switch, and navigation results.

**Assigning controls:** press **Assign controls**, touch the Rack parameter
you want to control, then move the physical MIDI control — ConFlyp stages
the assignment (target + controller/device + channel/type/number + settings).
Repeat up to 92 times, then **Confirm assignments** saves or **Cancel
assignments** discards. **MIDI Macro** sends a learned macro message.

**Per-assignment settings (focused control-slot editor):** **Control slot**
chooses the assignment being edited; **Slot enabled**, **Slot controller**,
**Slot MIDI type** (CC / Note / Pitch Bend / Program Change),
**Slot MIDI channel**, **Slot MIDI number**, **Slot min** and **Slot max**
(percent), **Slot slew** (milliseconds), plus **Learn slot MIDI**,
**Clear slot**, and **Learn slot target** buttons.

**Switching live:** MIDI triggers (Note, CC, or Program Change) can be
learned for each context and for next/previous context, and mapping
navigation (previous/next buttons or an encoder/CC) moves between the four
mappings inside the active context. Switching contexts changes which
controls respond; it does not unexpectedly reset parameter values.

Bindings store device name plus IDs/channel/type/number in JSON, so setups
travel between machines; if a device name is unavailable on another machine,
the binding is kept and can be rebound. Context-menu actions include MIDI
device setup, learn/clear context and navigation triggers, clear/copy/paste
mapping and context, and export/import config JSON.

## Controls reference

| Control | Range | Default | Spoken value |
|---|---|---|---|
| Mode | Edit / Live play | Edit | label |
| Context / Active context | 1–16 | 1 | context name/number |
| Mapping / Active mapping | 1–4 | 1 | mapping name/number |
| Control slot | 1–92 class | 1 | slot number |
| Slot MIDI channel | Omni + 1–16 class | Omni class | channel |
| Slot MIDI number | 0–127 | 0 | number |
| Slot min / max | 0–100% | 0% / 100% | percent |
| Slot slew | 0–1000 ms display | 0 ms | milliseconds |
| Status | read-only | — | current learn/switch state |

## Ports

ConFlyp has no audio or CV ports. It communicates entirely over MIDI
(controllers selected in its context menu) and Rack’s parameter system.

## Building from source

Requirements: [VCV Rack](https://vcvrack.com/) 2.x and the
[Rack SDK](https://vcvrack.com/downloads/) for your platform, plus GNU Make and a
C++11 compiler. This plugin has no extra dependencies.

```
export RACK_DIR=/path/to/Rack-SDK
make            # build plugin.dylib / plugin.dll / plugin.so
make dist       # create dist/ConFlyp-<version>-<os>-<cpu>.vcvplugin
make install    # build and install into your Rack user plugins folder
```

On Windows, build inside MSYS2 (mingw64 shell) with the Windows Rack SDK.
GitHub Actions builds all four packages (macOS x64 and ARM64, Windows x64,
Linux x64) on every push; pushing a tag such as `v2.0.0` publishes them as a
GitHub Release (the tag must match the version in `plugin.json`).

Design notes live in `ConFlyp_Design_Spec.md` with its companion plan.

## Installation

Manual install: unzip the `.vcvplugin` package into Rack’s user plugins folder
(`Documents/Rack2/plugins-mac-arm64/` on macOS ARM64, `plugins-win-x64/` on
Windows, `plugins-lin-x64/` on Linux), then restart Rack. Or use `make install`
when building from source.

## Licence

ConFlyp is free software under the **GNU General Public License v3.0 or
later** (see the `LICENSE` file). Original implementation; no third-party code
or content is included.
