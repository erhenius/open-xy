# Choosing capabilities

Use `"sdk": "^2.0"` or `"sdk": ">=2.0 <3"` for a v2 machine. The manifest
schema stays at 1. A definition can use schema 2 independently. Legacy
machines can share an image with these machines during the transition.
Consult the [migration guide](migration/v1-to-v2.md) before switching.

Stable capabilities follow semantic versioning. A minor release can append
fields while retaining existing behavior. A deprecated feature remains usable
until the announced removal boundary. Experimental interfaces can change
without a major release. A new feature starts experimental unless it already
has a confirmed machine user. See the [feature registry](../tooling/machines/features.py).

## Experimental opt-in

Put `"experimental": ["romFloat"]` in `machine.json` if the machine uses
the ROM math resource. Keep the resource declaration too. The list
acknowledges the experimental contract. It does not allocate resources.
Use distinct names and include only features the code actually needs.

| Name | Use |
| --- | --- |
| `romFloat` | Device ROM floating-point math |
| `hidePages` | Hide selected stock pages |
| `step` | Timed step callback |
| `instrumentScreen` | [Offer a registered AUX display on instrument pages](machines/track-control.md#instrument-screen-offers) |
| `instrumentInput` | [Claim keys and encoder turns on the selected instrument display](machines/track-control.md#instrument-panel-ownership) |
| `instrumentMapping` | [Read the M1 layout and switch banks on an owned click](machines/track-control.md#m1-parameter-mapping) |
| `guardedEdits` | [Confirm a stored parameter change and conditionally restore it](machines/track-control.md#guarded-parameter-edits) |
| `presetStorage` | [Save user presets and match project selections](machines/track-control.md#user-preset-storage) |
| `performanceSources` | [Read AUX movement and submit physical edits for recording](machines/track-control.md#performance-sources-and-recording) |
| `globalState` | Player storage shared across projects |
| `ampEnvelope` | Drum kit amplitude envelope resource |
| `settled` | Voice idle detection callback |
| `usbHost` | USB host driver in `extension.json` only |

Player lifecycle, per-project state, pattern loops and encoder turns are
stable. For kit control edits use `modelEdit`. A feature that has no SDK
declaration yet can be tested as a [local platform extension](extensions.md#local-platform-extensions).
