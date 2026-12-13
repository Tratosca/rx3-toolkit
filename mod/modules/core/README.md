<!-- SPDX-License-Identifier: MPL-2.0 -->
# Shared runtime core

The application selects this dependency when a module needs shared in-process services. It builds one `librx3_core.so`, preloaded into rbp. Modules use the public service contract; the core owns shared mechanisms and firmware integration. Separate compilation does not isolate a module crash from the player.

## Source layout

| Directory | Responsibility |
| --- | --- |
| `api/` | Public module and service contracts, opaque handle types, DSP kernels and ARM ABI declarations. Modules include nothing else from the core. |
| `runtime/` | Module composition, startup, shutdown and lifecycle dispatch. |
| `services/` | Hook ownership, logging, notification queue, mix observations, reusable DSP, and the shared input, audio, image, memory and loading services. |
| `firmware/` | ARM code patching, the RX3 TOOLKIT section of Utility and the adapter to rbp's native caution messages. |
| `ui/` | Panel layout, atlas, widgets and translated notice text. |
| `diagnostics/` | Render probe record format. |

`rx3_core_hook.c` keeps the native hooks and the render path. What it shares with the units above is declared in `rx3_core.h`, which no module includes.
| `assets/` | Shared glyph atlases and native neutral STATUS frame only. Module-specific artwork belongs to the module; `build_labels.py` builds the shared atlases. |

`rx3_core_hook.c` is the performance entry point: the constructor and destructor, the PcmReader::load deck-identity adapter, the native draw, touch and tab adapters, the private image tables and the panel painter. It names no feature and includes no module file; every feature is a separate module unit that reaches it through `api/`.

The build derives the packaged inputs and the compilation units from the directories: every `.c` one level down here, and every `.c` at the top of a feature module, in load order (`hook_units()` in `app/runtime/build.py`). Both the Makefile and application builder use it. Header rebuild dependencies and firmware-address inspection recurse into the service directories. `module.sh` owns the shell-side installation and launch contract.

## Native messages

rbp already renders notices such as EMERGENCY LOOP through `ui::Caution`. The adapter in `firmware/rx3_message.c` uses `ui::Caution::set` and the player's B051 caution object for toolkit messages. It does not overwrite the Emergency Loop message or introduce a separate text renderer.

`services/rx3_notice.c` only arbitrates toolkit requests: copied text, ownership, queue order, priority, duration and cancellation. Native placement and rendering stay with rbp, and calls run on its render thread. Toolkit queue priority does not override the player's own caution priority. The adapter's hardware behaviour is still awaiting acceptance on the RX3.

New modules call `rx3_framework->notices->post(...)`, which keeps an explicit owner, handle the returned queue status and check service availability first. An accepted request does not prove the notice was displayed. The translated startup notice uses the same queue through a local adapter. `RX3_MESSAGES=0` or `/tmp/rx3-messages.off` disables toolkit notifications. This switch does not disable rbp's own warnings.

## Building and extending

Run `make hook test preflight PYTHON=.venv/bin/python`. The symbol test rejects imports outside the known player set; the framework tests compile modules without the performance implementation and rebuild from packaged manifest inputs.

New runtime modules include `api/rx3_module_api.h` and declare themselves with `RX3_MODULE(...)`. The core starts them in their manifest `order`. It fills the module's `rx3_framework` before `start(void)`, so a module stores no service pointer. A module registers through flat functions such as `rx3_on_key()`, `rx3_register_row()` or `rx3_hook()`. Each registration belongs to the module that is starting, the core undoes it when that module stops, and a missing service answers 0.

`tests/test_module_boundaries.py` rejects any include outside `api/` from a module and any module include from the core, with no exception. `tests/test_extracted_modules.py` links every module unit alone and checks it imports libc names only.
