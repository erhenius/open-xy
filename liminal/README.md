# Liminal Operator for SDK 2

Choose any combination of Morph, Bar Controls and AUX Mod. This branch is a development SDK for source builds. Each tool stays in its own repository. The shared code takes no track slot. [Source revisions and file hashes](sources.json) identify exactly what the workspace downloads.

| Selection | Provides | Remaining hardware work |
| --- | --- | --- |
| [morph](https://github.com/erhenius/OP-XY-MORPH/tree/2b6971e9e458ccc5c17613b4327a19c5df70f332/sdk2) | R31 controller with Hocket, Print Player and Mic Triggers. Keeps engine 68 and page 228 for the example layout. | Retest the shared SDK build on hardware. R31 on its own remains the reference. |
| [bar](https://github.com/erhenius/OP-XY-Bar-Controls/tree/ee6b21a90e0340df4c6de0d77815afc6842f16a9/sdk2) | Immediate BAR chord adapter, queued release and guarded edit-page repair | Bind the immediate panel event and editor. The eight-bar editor still needs a platform connection. Storage accepts edits from a verified editor and retains dormant banks. |
| [aux](https://github.com/erhenius/OP-XY-AUX-Modulation/tree/5646e96a99ebe08f7b010dd82c8cbecaab2803b0/sdk2) | M4 picker, motion, three modulation lanes, project data and physical mic listener | Connect the menu, block transfer and enabled LFO callback. Standalone mic mode also needs a physical input feed. |

## Shared project storage

Every selection uses one SDK project reader and writer. To keep the project service alone, select `--extension liminal/projects --allow-local-platform-extensions` in this SDK. Ordinary SDK builds without any of these inputs keep their original behavior. A project consists of a matching `.xy` and `.oxy` pair, plus the SDK player part if present. Keep the originals together until hardware testing is complete.

| Data | Behavior |
| --- | --- |
| Morph | Save live controller bytes when available. Keep the loaded `morphcapture` record if Morph is absent or still waiting for its track. The active CV service manages its own controls. With no CV provider, the base retains the 16 pattern slots on track 11. |
| Bar Controls | Retain eight banks of extra notes. Read one-row hex version 1 and base64 version 2, up to 120 rows of 12 bytes per track. Track 4 has the unsuffixed key. The editor can save a replacement or explicitly empty one bank. Unchanged banks keep their original bytes and version. |
| AUX Mod | Store 48 mode IDs in CV, FX I, FX II order. The selected GUI receives a new project generation and can change the bank. An absent GUI leaves the loaded bank intact. |

The SDK checks length and CRC32 before importing any fields. A new project or a different load clears the previous data. The writer reserves room for retained sections and step locks before the stock save. If those cannot fit in 64 KiB, it reports `project data full` and stops before replacing either file. The SDK's existing policy for separate player parts and storage errors still applies.

The stored data survives a change in tool selection. The stock track assignment may still change when its machine is unavailable. Reinstalling a controller does not automatically reassign the track. Extra BAR notes have no independent pattern identity in the legacy format. The BAR adapter therefore requires a current editor and an explicit ownership check before exposing or replacing any rows. The SDK cannot infer the original pattern from the track number.

For a connected editor, bind the port after project load. Call `bar::openBank` with the current `bar::session()`, editor position and a verifier for the pattern. Reject any ambiguous match. Use `bar::storeBank` for validated edits before leaving the pattern. A different pattern, stale session, invalid row or unbound editor cannot replace a claimed bank. The shared writer keeps changes across panel closes. Project replacement detaches the port. The active BAR adapter uses 11,520 bytes of row storage plus metadata. A selection without BAR keeps only offsets in the SDK’s existing project buffer.

After fetching the three repositories, run these checks from the SDK root.

```sh
python3.12 -IB liminal/retention.py
python3.12 -IB liminal/controller.py
```

The first test uses the SDK writer, simulated file calls, copies of the published 958-note OCTET pair and synthetic fields. It checks all four BAR and AUX combinations, active, absent and delayed controllers, stale bank owners, CV release, mode edits, invalid data, resets and capacity refusal. The second runs the pinned Morph controller against this branch's project reader with simulated hardware services. Neither test opens user projects or writes to an instrument.

## Get started

Use Python 3.12, Git and a C++17 compiler. From the root of this branch, choose one command.

```sh
python3.12 -IB liminal/workspace.py --fetch bar
python3.12 -IB liminal/workspace.py --fetch aux
python3.12 -IB liminal/workspace.py --fetch morph
python3.12 -IB liminal/workspace.py --fetch --matrix --sanitize morph bar aux
```

The first run downloads only the named public repositories under `local/liminal/`. Later runs verify the existing copies. Omit `--fetch` to stay offline. A different or modified checkout stops the command. No OS, USB, installation or machine registration is needed for these checks.

To use your own checkouts, pass the repository roots directly.

```sh
python3.12 -IB liminal/check.py --bar ../bar --aux ../aux --morph ../morph --matrix
```

### Link a non-bootable development module

On a supported compiler host, fetch the SDK compiler once. Use a fresh output directory outside this checkout.

```sh
python3.12 -B sdk.py toolchain fetch
python3.12 -IB liminal/workspace.py --fetch --compile ../pair-dev bar aux
```

Remove either name for an individual module. For a selection that includes Morph the SDK must authenticate your own stock OP-XY 1.2.1 file locally. Keep that file outside all repositories. A module cannot be installed on an instrument.

```sh
python3.12 -IB liminal/workspace.py --fetch --compile ../three-dev --stock-os "$STOCK_OS" morph bar aux
```

The Morph example uses its **single-controller reference layout**. Keep the assignments from your own build for any real project. This tool cannot stage, write firmware or transfer files.

## Integration contract

- Bind [Bar.hpp](Bar.hpp) to a live editor on the GUI side. Send each immediate key down once. The existing extension sees the accepted release after stock handling. Never replay the editor's bank swap during a page repair. Detach before changing projects.
- Use `gui::currentProject()` from [AuxMod.hpp](AuxMod.hpp) for each GUI session. The shared reader changes generation on each project load. Only mark an actual change dirty. FX I and II work without Morph. The CV lane requires explicit ownership of that slot by Morph.
- Start a fresh frame for each publication. Copy it through the host's control-to-audio transport. The host calls `audio::attach()` once during serialized setup, `accept()` before mic capture, `render()` per enabled lane and `clear()` on teardown. Missing or stale data leaves stock output unchanged. The audio path retains no sample pointer.
- In the combined selection, Mic Triggers and AUX share the R31 physical mic service. Only a pinned passive AUX reader qualifies. The adapter does no envelope processing while all mic lanes are inactive. Without Morph the adapter accepts a borrowed internal block from the host. A missing input never enables monitoring.
- The [host checks](check.py) exercise each selection in all orders. They check controller identity, SDK object plans, provider conflicts, the 8 MiB boundary, and C++ adapters with simulated ports. The two-listener test uses the R31 dispatcher with a counting peer. It does not execute hardware calls or measure device performance.

## Branch provenance

The [unchanged R31 import](https://github.com/erhenius/open-xy/commit/3e6973d060ab4bdd485e0e66bd950af85495fe88) is stacked on [the SDK 2 revision used by R31](https://github.com/etcetc000/open-xy/commit/6a70c051a769662cd857a4bc16d0c1f31dafca32). Its tree matches the public Morph preparation script. This branch adds local selection, adapters, tests and the [later upstream image size check](https://github.com/etcetc000/open-xy/blob/87794526be0cb18f8de28b8b303408a2c9d74066/tooling/native/package.py). It does not include every later staging change. Run the original Morph checker against its own prepared SDK, since its source lock intentionally rejects changes to native tooling.

No SDK 1.46 source, bootloader or catalog change is required. Local platform extensions remain opt-in.
