# SPDX-License-Identifier: MPL-2.0
"""Shared build engine for the RX3 runtime CLI and desktop application."""

from __future__ import annotations

from app.localization import Message
from app.runtime.metadata import categories, category_metadata, localized

import errno
import hashlib
import importlib.util
import json
import os
import pathlib
import re
import shutil
import struct
import subprocess
import tempfile
import time
from dataclasses import dataclass
from typing import Callable, Iterable, Mapping, Sequence


ProgressCallback = Callable[[str], None]

# What was built, beside the thing that was built. Named like the stems job's
# own manifest, which sits in the same place for the same reason.
MANIFEST_NAME = "rx3-mod-manifest.json"


class Cancelled(Exception):
    """The operator stopped the build."""


class Cancellation:
    """A flag a caller sets and the work reads at its own safe points.

    The same shape as StemJob's, and safe here for the same reason: everything
    is staged in a temporary directory and installed in one move at the end, so
    stopping before that move leaves the drive exactly as it was. Nothing is
    signalled: the only subprocess a build runs is the cross-compiler, which is
    short, and killing a linker halfway writes a truncated object.
    """

    def __init__(self) -> None:
        self._stopped = False

    def stop(self) -> None:
        self._stopped = True

    @property
    def stopped(self) -> bool:
        return self._stopped

    def checkpoint(self) -> None:
        if self._stopped:
            raise Cancelled("Cancelled")


@dataclass(frozen=True)
class RuntimeFile:
    source: str
    target: str
    executable: bool = False


@dataclass(frozen=True)
class ArmHook:
    source: str
    target: str
    sources: tuple[str, ...] = ()


@dataclass(frozen=True)
class ModuleSetting:
    """One option a DJ can change in Utility: a closed list of choices.

    The orchestrator validates the drive's value against `choices`, falls back
    to `default`, and exports RX3_SETTING_<MODULE>__<KEY> for the core.
    """
    key: str
    label: str
    live: bool
    default: str
    choices: tuple[tuple[str, str], ...]


# Where a module sits in the app's module list, in the order the list shows
# them. It says what a DJ uses the module for and nothing about how it is built:
# the load order is `order`, not this.


@dataclass(frozen=True)
class PatchDefinition:
    patch_id: str
    name: str
    description: str
    firmwares: tuple[str, ...]
    default: bool
    selectable: bool
    order: int
    runtime_directory: str
    namespace: str
    requires: tuple[str, ...]
    conflicts: tuple[str, ...]
    files: tuple[RuntimeFile, ...]
    build_files: tuple[str, ...]
    arm_hook: ArmHook | None
    directory: pathlib.Path
    category: str | None = None
    category_ui: dict | None = None
    advanced: bool = False
    settings: tuple[ModuleSetting, ...] = ()


@dataclass(frozen=True)
class BuildResult:
    output: pathlib.Path
    size: int
    sha256: str
    patches: tuple[str, ...]


def repository_root() -> pathlib.Path:
    """Return source resources or the resources embedded by PyInstaller."""
    try:
        import sys

        bundle = pathlib.Path(sys._MEIPASS)  # type: ignore[attr-defined]
    except AttributeError:
        return pathlib.Path(__file__).resolve().parents[2]
    return bundle / "resources"


try:
    import fcntl
except ImportError:  # Windows carries neither the module nor the call.
    fcntl = None


def _flush(descriptor: int) -> None:
    """Push what has been written past the drive's own cache, where possible.

    On macOS `fsync` reaches the drive and stops: the data sits in the device
    cache, which a drive pulled out of the port does not keep. `F_FULLFSYNC` is
    the documented way to ask for the rest of the trip. It has no counterpart
    elsewhere because elsewhere `fsync` already means this.

    A filesystem that refuses the stronger call still gets the weaker one, and
    one that cannot sync this descriptor at all is let through. Any other
    failure is the drive refusing the data: it is raised, because the read-back
    that follows would come from memory and pass.
    """
    if fcntl is not None and hasattr(fcntl, "F_FULLFSYNC"):
        try:
            fcntl.fcntl(descriptor, fcntl.F_FULLFSYNC)
            return
        except OSError:
            pass
    try:
        os.fsync(descriptor)
    except OSError as error:
        if error.errno not in (errno.EINVAL, errno.ENOTSUP, errno.EOPNOTSUPP):
            raise


def _sha256(path: pathlib.Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def install_durably(temporary: pathlib.Path, final: pathlib.Path) -> str:
    """Rename a staged image into place and confirm it survived the trip.

    A drive is pulled, not unmounted. Everything written to it sits in the page
    cache until something forces it out, so a build that returned successfully
    can still reach the deck as a short file. The flush is the difference
    between a verified image and a verified copy of it in memory.

    The file is hashed before the rename and read back after it, because those
    answer different questions: the first says the image was built correctly,
    the second says that is what the drive now holds.

    Returns the digest as the medium reads it back.
    """
    expected = _sha256(temporary)
    with temporary.open("rb+") as handle:
        handle.flush()
        _flush(handle.fileno())
    os.replace(temporary, final)
    # A rename is a directory operation, and the directory entry has its own
    # trip to make: the file can be on the medium while the name pointing at it
    # is not. Windows has no file descriptor for a directory, so this is taken
    # where it is offered rather than required.
    try:
        descriptor = os.open(final.parent, os.O_RDONLY)
    except OSError:
        pass
    else:
        try:
            _flush(descriptor)
        finally:
            os.close(descriptor)
    written = _sha256(final)
    if written != expected:
        raise ValueError(
            f"{final.name} does not read back as it was written: "
            f"{written} is not {expected}. The drive should be rewritten before "
            f"it is used."
        )
    return written


def discover_patches(root: pathlib.Path | None = None, firmware: str | None = None) -> list[PatchDefinition]:
    """Discover and validate the modules built for one firmware version.

    A module says which versions it is built against, because that is a fact
    about the module and nothing else can be asked for it. Several versions
    share one module when the addresses it touches are the same in each: 1.19
    and 1.20 differ by three bytes of the player, none of them anywhere a module
    reads or writes, so every module carries both.
    """
    root = pathlib.Path(root or repository_root())
    patches = []
    seen = set()
    runtime_directories = set()
    category_definitions = categories(root)
    for manifest_path in sorted((root / "mod/modules").glob("**/manifest.json")):
        data = _read_manifest(manifest_path)
        if firmware is not None and firmware not in data["firmwares"]:
            continue
        identity = data["id"]
        if not re.fullmatch(r"[a-z0-9][a-z0-9-]*", data["id"]):
            raise ValueError(f"{manifest_path}: unsafe module id {data['id']!r}")
        if identity in seen:
            raise ValueError(f"duplicate patch id {data['id']!r}")
        seen.add(identity)
        _derive_manifest_fields(manifest_path, data)
        runtime_identity = data["runtime_directory"]
        if runtime_identity in runtime_directories:
            raise ValueError(f"duplicate runtime directory {data['runtime_directory']!r}")
        runtime_directories.add(runtime_identity)
        patch = _patch_definition(root, manifest_path, data, category_definitions)
        _validate_patch_files(patch)
        patches.append(patch)
    patches = sorted(patches, key=lambda patch: (patch.order, patch.name.lower()))
    _validate_module_graph(patches)
    return patches


def _read_manifest(manifest_path: pathlib.Path) -> dict:
    data = json.loads(manifest_path.read_text(encoding="utf-8"))
    required = {"id", "name", "description", "firmwares"}
    missing = required.difference(data)
    if missing:
        raise ValueError(f"{manifest_path}: missing {', '.join(sorted(missing))}")
    if manifest_path.parent.name != data["id"]:
        raise ValueError(f"{manifest_path}: directory and module id differ")
    firmwares = data["firmwares"]
    if not isinstance(firmwares, list) or not firmwares:
        raise ValueError(f"{manifest_path}: firmwares must be a non-empty list")
    return data


def _derive_manifest_fields(manifest_path: pathlib.Path, data: dict) -> None:
    """What the build can see on disk is not written in the manifest: the
    deck directory is the id, the shell namespace is the id in snake case, and
    the files are the module's own. A manifest still names them where it means
    something else (decoder-sleep's executable)."""
    identity = data["id"]
    data.setdefault("runtime_directory", identity)
    data.setdefault("namespace", identity.replace("-", "_"))
    data.setdefault("files", _module_files(manifest_path.parent))
    runtime_path = pathlib.PurePosixPath(data["runtime_directory"])
    if (
        runtime_path.is_absolute()
        or len(runtime_path.parts) != 1
        or ".." in runtime_path.parts
        or not re.fullmatch(r"[a-z0-9][a-z0-9-]*", data["runtime_directory"])
    ):
        raise ValueError(f"{manifest_path}: unsafe runtime directory")


def _patch_category(manifest_path: pathlib.Path, data: dict, category_definitions: dict):
    category = data.get("category")
    if category is not None and not isinstance(category, str):
        raise ValueError(f"{manifest_path}: category must be an identifier")
    if category is None and data.get("selectable", True):
        raise ValueError(f"{manifest_path}: selectable modules require a category")
    if category is not None and category_definitions and category not in category_definitions:
        raise ValueError(f"{manifest_path}: unknown category {category}")
    category_ui = (category_definitions.get(category) or category_metadata(category)) if category else None
    return category, category_ui


def _patch_definition(root: pathlib.Path, manifest_path: pathlib.Path, data: dict,
                      category_definitions: dict) -> PatchDefinition:
    if not re.fullmatch(r"[a-z][a-z0-9_]*", data["namespace"]):
        raise ValueError(f"{manifest_path}: unsafe shell namespace")
    files = tuple(
        RuntimeFile(item["source"], item["target"], bool(item.get("executable", False)))
        for item in data["files"]
    )
    hook_data = data.get("arm_hook")
    build_files = tuple(data["build_files"]) if "build_files" in data else _module_sources(
        manifest_path.parent, hook_data["source"] if hook_data else None)
    if not all(isinstance(item, str) for item in build_files):
        raise ValueError(f"{manifest_path}: build_files must be a list of paths")
    category, category_ui = _patch_category(manifest_path, data, category_definitions)
    if type(data.get("advanced", False)) is not bool:
        raise ValueError(f"{manifest_path}: advanced must be a boolean")
    hook = ArmHook(hook_data["source"], hook_data["target"],
                   tuple(hook_data["sources"]) if "sources" in hook_data else hook_units(root)) if hook_data else None
    patch = PatchDefinition(
        patch_id=data["id"],
        name=localized(data["name"], "name")["en"] if isinstance(data["name"], dict) else data["name"],
        description=localized(data["description"], "description")["en"] if isinstance(data["description"], dict) else data["description"],
        firmwares=tuple(data["firmwares"]),
        default=bool(data.get("default", False)),
        selectable=bool(data.get("selectable", True)),
        order=int(data.get("order", 100)),
        runtime_directory=data["runtime_directory"],
        namespace=data["namespace"],
        requires=_module_ids(manifest_path, data.get("requires", []), "requires"),
        conflicts=_module_ids(manifest_path, data.get("conflicts", []), "conflicts"),
        files=files,
        build_files=build_files,
        arm_hook=hook,
        directory=manifest_path.parent,
        category=category,
        category_ui=category_ui,
        advanced=data.get("advanced", False),
        settings=_module_settings(manifest_path, data.get("settings", [])),
    )
    if patch.default and not patch.selectable:
        raise ValueError(f"{patch.patch_id}: an internal module cannot be default")
    return patch


def _module_files(directory: pathlib.Path) -> list[dict]:
    """The module's deck files: its module.sh, then its assets under their own name."""
    files = [{"source": "module.sh", "target": "module.sh"}] if (directory / "module.sh").is_file() else []
    return files + [{"source": f"assets/{asset.name}", "target": asset.name}
                    for asset in sorted((directory / "assets").glob("*")) if asset.is_file()]


def _module_sources(directory: pathlib.Path, hook_source: str | None) -> tuple[str, ...]:
    """Every C source and header of the module, which the frozen app must carry."""
    return tuple(sorted(
        path.relative_to(directory).as_posix()
        for path in directory.rglob("*") if path.suffix in (".c", ".h") and path.is_file()
        and path.relative_to(directory).as_posix() != hook_source))


def hook_units(root: pathlib.Path | None = None) -> tuple[str, ...]:
    """The compilation units of the core's shared object, beside its entry point.

    The core's own units sit one directory down (services/, runtime/...); a
    feature module's are the .c files at its top level, in load order. Deeper
    sources are a module's experiments (stems/overcue) and are opted into by
    the Makefile, never compiled by default.
    """
    modules = pathlib.Path(root or repository_root()) / "mod/modules"
    units = sorted(path.relative_to(modules).as_posix() for path in (modules / "core").glob("*/*.c"))
    features = []
    for manifest in modules.glob("*/manifest.json"):
        if manifest.parent.name == "core":
            continue
        order = json.loads(manifest.read_text(encoding="utf-8")).get("order", 100)
        features.append((order, manifest.parent.name))
    for _, name in sorted(features):
        units += sorted(f"{name}/{path.name}" for path in (modules / name).glob("*.c"))
    return tuple(units)


# Utility text is printable ASCII drawn by the firmware, and the deck's shell
# splits these fields on "|", ";", "," and "=": none of them may appear inside.
_UTILITY_LABEL = r"[A-Z0-9().+-][A-Z0-9 ().+-]{0,22}"


def _module_settings(manifest_path: pathlib.Path, value: object) -> tuple[ModuleSetting, ...]:
    if not isinstance(value, list):
        raise ValueError(f"{manifest_path}: settings must be a list")
    settings = []
    for item in value:
        try:
            key, label, live, choices = item["key"], item["label"], item["live"], item["choices"]
        except (TypeError, KeyError) as error:
            raise ValueError(f"{manifest_path}: incomplete setting {item!r}") from error
        if "environment" in item:
            # The C module would read a variable nobody exports, and run on its default.
            raise ValueError(f"{manifest_path}: setting {key} names an environment; "
                             "the core reads it with services->settings->value()")
        if not (isinstance(key, str) and re.fullmatch(r"[a-z0-9][a-z0-9-]{0,23}", key)) or key == "enabled":
            raise ValueError(f"{manifest_path}: unsafe setting key {key!r}")
        if not (isinstance(label, str) and re.fullmatch(_UTILITY_LABEL, label)):
            raise ValueError(f"{manifest_path}: setting {key} label cannot be shown in Utility")
        if type(live) is not bool or not isinstance(choices, list) or not 2 <= len(choices) <= 12:
            raise ValueError(f"{manifest_path}: setting {key} needs live and 2 to 12 choices")
        pairs = []
        for choice in choices:
            if not (isinstance(choice, list) and len(choice) == 2
                    and all(isinstance(part, str) for part in choice)
                    and re.fullmatch(r"[A-Za-z0-9.+-]{1,15}", choice[0])
                    and re.fullmatch(_UTILITY_LABEL, choice[1])):
                raise ValueError(f"{manifest_path}: setting {key} has an unsafe choice {choice!r}")
            pairs.append((choice[0], choice[1]))
        if len({word for word, _ in pairs}) != len(pairs):
            raise ValueError(f"{manifest_path}: setting {key} repeats a choice")
        default = item.get("default", pairs[0][0])
        if default not in {word for word, _ in pairs}:
            raise ValueError(f"{manifest_path}: setting {key} default is not one of its choices")
        settings.append(ModuleSetting(key, label, live, default, tuple(pairs)))
    if len({setting.key for setting in settings}) != len(settings):
        raise ValueError(f"{manifest_path}: duplicate setting key")
    return tuple(settings)


def settings_index(patches: Iterable[PatchDefinition]) -> str:
    """modules/settings: MODULE|KEY|LABEL|LIVE|DEFAULT|WORD=TEXT,... per option,
    read by export_settings and the Utility rows in module-api.sh."""
    return "".join(
        f"{patch.patch_id}|{setting.key}|{setting.label}|{int(setting.live)}|{setting.default}|"
        f"{','.join(f'{word}={text}' for word, text in setting.choices)}\n"
        for patch in patches for setting in patch.settings)


def module_setting(module_id: str, key: str) -> ModuleSetting:
    """One option as its module's manifest declares it, for the app's own checks."""
    for patch in discover_patches():
        if patch.patch_id == module_id:
            return next(setting for setting in patch.settings if setting.key == key)
    raise KeyError(module_id)


def _module_ids(manifest_path: pathlib.Path, value: object, field: str) -> tuple[str, ...]:
    if not isinstance(value, list) or not all(isinstance(item, str) for item in value):
        raise ValueError(f"{manifest_path}: {field} must be a list of module ids")
    identifiers = tuple(dict.fromkeys(value))
    if len(identifiers) != len(value):
        raise ValueError(f"{manifest_path}: duplicate module id in {field}")
    for identifier in identifiers:
        if not re.fullmatch(r"[a-z0-9][a-z0-9-]*", identifier):
            raise ValueError(f"{manifest_path}: unsafe module id {identifier!r} in {field}")
    return identifiers


def _unsafe(path: str) -> bool:
    parts = pathlib.PurePosixPath(path)
    return parts.is_absolute() or ".." in parts.parts


def _validate_patch_files(patch: PatchDefinition) -> None:
    for build_file in patch.build_files:
        if _unsafe(build_file):
            raise ValueError(f"{patch.patch_id}: unsafe build file {build_file!r}")
        if not (patch.directory / build_file).is_file():
            raise ValueError(f"{patch.patch_id}: missing build file {build_file}")
    for runtime_file in patch.files:
        if _unsafe(runtime_file.source):
            raise ValueError(f"{patch.patch_id}: unsafe source {runtime_file.source!r}")
        if not (patch.directory / runtime_file.source).is_file():
            raise ValueError(f"{patch.patch_id}: missing {runtime_file.source}")
        if _unsafe(runtime_file.target):
            raise ValueError(f"{patch.patch_id}: unsafe target {runtime_file.target!r}")
    if patch.arm_hook:
        _validate_arm_hook(patch)
    _validate_module_script(patch)


def _validate_arm_hook(patch: PatchDefinition) -> None:
    for unit in patch.arm_hook.sources:
        if not isinstance(unit, str):
            raise ValueError(f"{patch.patch_id}: invalid compilation unit")
        if _unsafe(unit) or pathlib.PurePosixPath(unit).suffix != ".c":
            raise ValueError(f"{patch.patch_id}: unsafe compilation unit {unit!r}")
        if not (patch.directory.parent / unit).is_file():
            raise ValueError(f"{patch.patch_id}: missing compilation unit {unit}")
    if _unsafe(patch.arm_hook.source):
        raise ValueError(f"{patch.patch_id}: unsafe hook source {patch.arm_hook.source!r}")
    if _unsafe(patch.arm_hook.target):
        raise ValueError(f"{patch.patch_id}: unsafe hook target {patch.arm_hook.target!r}")
    if not (patch.directory / patch.arm_hook.source).is_file():
        raise ValueError(f"{patch.patch_id}: missing {patch.arm_hook.source}")


def _validate_module_script(patch: PatchDefinition) -> None:
    module_scripts = [item for item in patch.files if item.target == "module.sh"]
    if len(module_scripts) > 1:
        raise ValueError(f"{patch.patch_id}: more than one module.sh contract")
    if not module_scripts:
        # The deck declares a module without module.sh from its directory name.
        if (patch.runtime_directory, patch.namespace) != (patch.patch_id, patch.patch_id.replace("-", "_")):
            raise ValueError(f"{patch.patch_id}: a module without module.sh keeps its id as directory and namespace")
        return
    module_text = (patch.directory / module_scripts[0].source).read_text(encoding="utf-8")
    declaration = re.compile(
        rf"^module_begin[ \t]+{re.escape(patch.patch_id)}[ \t]+"
        rf"{re.escape(patch.namespace)}[ \t]*$",
        re.MULTILINE,
    )
    if not declaration.search(module_text):
        raise ValueError(
            f"{patch.patch_id}: module.sh must declare "
            f"module_begin {patch.patch_id} {patch.namespace}"
        )


def _validate_module_graph(patches: list[PatchDefinition]) -> None:
    """Reject invalid dependency graphs while the manifest path is still known."""
    definitions = {patch.patch_id: patch for patch in patches}
    namespaces: dict[str, str] = {}
    for patch in definitions.values():
        previous = namespaces.get(patch.namespace)
        if previous:
            raise ValueError(
                f"{patch.patch_id}: shell namespace also belongs to {previous}"
            )
        namespaces[patch.namespace] = patch.patch_id
        if patch.patch_id in patch.requires:
            raise ValueError(f"{patch.patch_id}: a module cannot require itself")
        if patch.patch_id in patch.conflicts:
            raise ValueError(f"{patch.patch_id}: a module cannot conflict with itself")
        unknown = sorted(set(patch.requires + patch.conflicts).difference(definitions))
        if unknown:
            raise ValueError(
                f"{patch.patch_id}: unknown module(s): "
                f"{', '.join(unknown)}"
            )
        contradictory = sorted(set(patch.requires).intersection(patch.conflicts))
        if contradictory:
            raise ValueError(
                f"{patch.patch_id}: both requires and conflicts with "
                f"{', '.join(contradictory)}"
            )
        for required in patch.requires:
            if definitions[required].order >= patch.order:
                raise ValueError(
                    f"{patch.patch_id}: dependency {required} must have a lower order"
                )

    visiting: list[str] = []
    visited: set[str] = set()

    def visit(identifier: str) -> None:
        if identifier in visiting:
            cycle = visiting[visiting.index(identifier):] + [identifier]
            raise ValueError(f"module dependency cycle: {' -> '.join(cycle)}")
        if identifier in visited:
            return
        visiting.append(identifier)
        for required in definitions[identifier].requires:
            visit(required)
        visiting.pop()
        visited.add(identifier)

    for identifier in definitions:
        visit(identifier)


def resolve_patches(
    definitions: Iterable[PatchDefinition], patch_ids: Iterable[str]
) -> list[PatchDefinition]:
    """Resolve a selection to a stable, dependency-first module load order."""
    definitions = sorted(
        definitions,
        key=lambda patch: (patch.order, patch.name.lower()),
    )
    by_id = {patch.patch_id: patch for patch in definitions}
    if len(by_id) != len(definitions):
        raise ValueError("duplicate module id in resolver input")
    requested = list(dict.fromkeys(patch_ids))
    _check_selection(by_id, requested)

    selected: set[str] = set()
    resolving: list[str] = []

    def include(identifier: str) -> None:
        if identifier in selected:
            return
        if identifier in resolving:
            cycle = resolving[resolving.index(identifier):] + [identifier]
            raise ValueError(f"module dependency cycle: {' -> '.join(cycle)}")
        resolving.append(identifier)
        for required in by_id[identifier].requires:
            include(required)
        resolving.pop()
        selected.add(identifier)

    for identifier in requested:
        include(identifier)
    _check_conflicts(by_id, selected)

    # discover_patches already validates acyclicity. Filtering its stable order
    # is dependency-first because every dependency must have a lower order; the
    # explicit assertion prevents a future manifest from quietly violating it.
    ordered = [patch for patch in definitions if patch.patch_id in selected]
    emitted: set[str] = set()
    for patch in ordered:
        missing = set(patch.requires).difference(emitted)
        if missing:
            raise ValueError(
                f"{patch.patch_id}: dependencies must have a lower manifest order: "
                f"{', '.join(sorted(missing))}"
            )
        emitted.add(patch.patch_id)
    return ordered


def _check_selection(by_id: dict, requested: list[str]) -> None:
    unknown = sorted(set(requested).difference(by_id))
    if unknown:
        raise ValueError(f"unknown patch selection: {', '.join(unknown)}")
    if not requested:
        raise ValueError("Select at least one patch")
    internal = sorted(identifier for identifier in requested if not by_id[identifier].selectable)
    if internal:
        raise ValueError(
            f"internal module cannot be selected directly: {', '.join(internal)}"
        )


def _check_conflicts(by_id: dict, selected: set[str]) -> None:
    conflicts = []
    for identifier in sorted(selected):
        for conflicting in by_id[identifier].conflicts:
            if conflicting in selected:
                conflicts.append(tuple(sorted((identifier, conflicting))))
    if conflicts:
        left, right = sorted(set(conflicts))[0]
        raise ValueError(f"incompatible modules selected: {left}, {right}")


def required_closure(
    definitions: Iterable[PatchDefinition], patch_ids: Iterable[str]
) -> set[str]:
    """Every module the given selection pulls in, transitively, plus itself.

    `resolve_patches` answers the same question but refuses an internal module
    and an empty selection, because it guards a build. A checkbox being ticked
    is not a build, so the interface needs the bare graph.
    """
    by_id = {patch.patch_id: patch for patch in definitions}
    closure: set[str] = set()
    pending = [identifier for identifier in patch_ids if identifier in by_id]
    while pending:
        identifier = pending.pop()
        if identifier in closure:
            continue
        closure.add(identifier)
        pending.extend(by_id[identifier].requires)
    return closure


def dependent_closure(
    definitions: Iterable[PatchDefinition], patch_ids: Iterable[str]
) -> set[str]:
    """Every module that would be left with a missing dependency, plus itself."""
    definitions = list(definitions)
    by_id = {patch.patch_id: patch for patch in definitions}
    closure: set[str] = set()
    pending = [identifier for identifier in patch_ids if identifier in by_id]
    while pending:
        identifier = pending.pop()
        if identifier in closure:
            continue
        closure.add(identifier)
        pending.extend(
            patch.patch_id for patch in definitions if identifier in patch.requires
        )
    return closure


def available_versions(root: pathlib.Path | None = None) -> list[str]:
    """Every firmware version some module is built for."""
    return sorted({
        version for patch in discover_patches(root) for version in patch.firmwares
    })


def validate_arm_hook(path: pathlib.Path) -> None:
    """Validate the architecture and EABI marker without a host `file` tool."""
    data = path.read_bytes()
    header = data[:52]
    if len(header) < 52 or header[:4] != b"\x7fELF":
        raise ValueError(f"{path}: compiled hook is not an ELF file")
    if header[4:6] != b"\x01\x01":
        raise ValueError(f"{path}: hook must be 32-bit little-endian ELF")
    machine = struct.unpack_from("<H", header, 18)[0]
    flags = struct.unpack_from("<I", header, 36)[0]
    if machine != 40 or (flags & 0xFF000000) != 0x05000000:
        raise ValueError(f"{path}: hook must target ARM EABI5")

    forbidden = {"bcmp", "__memcmp_chk"}
    imported = _undefined_elf32_symbols(data)
    rejected = sorted(imported & forbidden)
    if rejected:
        names = ", ".join(rejected)
        raise ValueError(f"{path}: hook imports unavailable symbol(s): {names}")


def _undefined_elf32_symbols(data: bytes) -> set[str]:
    """Return undefined dynamic symbols from a little-endian ELF32 image."""
    section_offset, = struct.unpack_from("<I", data, 0x20)
    section_size, section_count = struct.unpack_from("<HH", data, 0x2E)

    def section(index: int) -> tuple[int, int, int, int, int]:
        base = section_offset + index * section_size
        section_type, = struct.unpack_from("<I", data, base + 4)
        offset, size, link = struct.unpack_from("<III", data, base + 0x10)
        entry_size, = struct.unpack_from("<I", data, base + 0x24)
        return section_type, offset, size, link, entry_size

    names: set[str] = set()
    for index in range(section_count):
        section_type, offset, size, link, entry_size = section(index)
        if section_type != 11 or not entry_size:  # SHT_DYNSYM
            continue
        _, strings_offset, _, _, _ = section(link)
        for entry in range(size // entry_size):
            base = offset + entry * entry_size
            name_offset, _, _, _, _, defined = struct.unpack_from(
                "<IIIBBH", data, base
            )
            if defined != 0 or not name_offset:  # SHN_UNDEF only
                continue
            start = strings_offset + name_offset
            end = data.index(b"\0", start)
            names.add(data[start:end].decode("ascii"))
    return names


def compile_arm_hook(source: pathlib.Path, output: pathlib.Path, compiler: str | None = None,
                     sources: tuple[pathlib.Path, ...] = ()) -> None:
    compiler = compiler or os.environ.get("CC") or shutil.which("clang")
    if not compiler:
        raise ValueError("Clang is required to compile the performance core from source")
    command = [
        compiler,
        "--target=arm-linux-gnueabi",
        "-march=armv7-a",
        "-marm",
        "-mfloat-abi=softfp",
        "-mfpu=neon",
        "-fPIC",
        "-fno-stack-protector",
        "-fno-builtin-memcmp",
        "-fno-builtin-bcmp",
        "-fvisibility=hidden",
        "-O2",
        "-Wall",
        "-Wextra",
        "-Werror",
        "-fuse-ld=lld",
        "-shared",
        "-nostdlib",
        "-Wl,--hash-style=sysv",
        "-Wl,--build-id=none",
        "-o",
        str(output),
        str(source),
        *(str(unit) for unit in sources),
    ]
    try:
        subprocess.run(command, check=True, capture_output=True, text=True)
    except subprocess.CalledProcessError as error:
        detail = (error.stderr or error.stdout or str(error)).strip()
        raise ValueError(
            "The performance core could not be compiled. Install Clang and LLD, "
            f"or use a packaged desktop release.\n\n{detail}"
        ) from error
    validate_arm_hook(output)


def _load_firmware_module(root: pathlib.Path):
    path = root / "app/firmware/firmware_image.py"
    spec = importlib.util.spec_from_file_location("rx3_firmware_image", path)
    if not spec or not spec.loader:
        raise ValueError(f"cannot load firmware codec from {path}")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def write_manifest(
    drive: pathlib.Path,
    firmware: str,
    modules: Sequence[str],
    size: int,
    digest: str,
) -> pathlib.Path:
    """Record what was written, beside what was written.

    Without this, answering "what does this drive carry" means decrypting
    autoexec.bin, which needs the operator's key and tells them nothing they
    could have read off the drive. The stems job has kept its own manifest for
    the same reason.

    The digest is the one install_durably read back off the medium, so a file
    that was truncated on the way out does not match its own record.
    """
    manifest = pathlib.Path(drive) / MANIFEST_NAME
    manifest.write_text(json.dumps({
        "format": 1,
        "createdAt": time.strftime("%Y-%m-%dT%H:%M:%S%z"),
        "firmware": firmware,
        "modules": list(modules),
        "bytes": size,
        "sha256": digest,
    }, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    return manifest


def _validate_supplied_files(
    supplied: Mapping[str, Mapping[str, bytes]] | None,
    selected: Sequence[PatchDefinition],
) -> Mapping[str, Mapping[str, bytes]]:
    """Refuse anything that would land somewhere the module does not read.

    A name with a separator in it, or one that shadows a file the manifest
    already ships, is a silent substitution rather than an addition. The module
    would still work and would not be carrying what it appears to carry.
    """
    if not supplied:
        return {}
    by_id = {patch.patch_id: patch for patch in selected}
    for patch_id, files in supplied.items():
        patch = by_id.get(patch_id)
        if patch is None:
            raise ValueError(f"files supplied for a module that is not selected: {patch_id}")
        declared = {runtime_file.target for runtime_file in patch.files}
        if patch.arm_hook:
            declared.add(patch.arm_hook.target)
        for name in files:
            if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_.-]{0,63}", name):
                raise ValueError(f"supplied file name is not a plain name: {name}")
            if name in declared:
                raise ValueError(
                    f"{patch_id} already ships {name}; supplying it would replace it silently"
                )
    return supplied


def _utility_rows(selected) -> list[tuple[PatchDefinition, str]]:
    """One Utility row per selected module, by name: the release or commit
    shows once, on the VERSION row."""
    rows = []
    for patch in selected:
        if patch.patch_id in ("core", "compatibility"):
            continue  # VERSION already names the toolkit build itself
        label = patch.name.upper()
        if not re.fullmatch(r"[A-Z0-9][A-Z0-9 ().+-]{0,47}", label):
            raise ValueError(f"module name cannot be shown in Utility: {patch.name}")
        rows.append((patch, label))
    return rows


def build_runtime(
    firmware: str,
    patch_ids: Iterable[str],
    key_path: pathlib.Path,
    output_directory: pathlib.Path,
    *,
    root: pathlib.Path | None = None,
    prebuilt_hook: pathlib.Path | None = None,
    supplied_files: Mapping[str, Mapping[str, bytes]] | None = None,
    cancellation: Cancellation | None = None,
    progress: ProgressCallback | None = None,
) -> BuildResult:
    """Build an atomic `autoexec.bin` from selected versioned modules.

    `supplied_files` carries what an operator brings rather than what the source
    tree ships: a logo they chose, keyed by module id and then by the name the
    module reads. A module cannot declare these in its manifest because they do
    not exist until the operator picks them.
    """
    root = pathlib.Path(root or repository_root())
    key_path = pathlib.Path(key_path)
    output_directory = pathlib.Path(output_directory)
    notify = progress or (lambda _message: None)
    stop = cancellation or Cancellation()

    if not key_path.is_file():
        raise ValueError("Select an existing RX3 key file")
    if not output_directory.is_dir():
        raise ValueError("Select an existing output folder or mounted USB drive")

    firmware_module = _load_firmware_module(root)
    firmware_module.load_key(key_path)
    definitions = discover_patches(root, firmware)
    if not definitions:
        known = ", ".join(available_versions(root)) or "no firmware"
        raise ValueError(
            f"no module is built for firmware {firmware}; this tree knows {known}"
        )
    selected = resolve_patches(definitions, patch_ids)
    by_module = _validate_supplied_files(supplied_files, selected)

    compatibility = root / "mod/compatibility.sh"
    if not compatibility.is_file():
        raise ValueError("mod/compatibility.sh is missing")

    notify(Message("job.modules"))
    with tempfile.TemporaryDirectory(prefix="rx3-runtime-") as temporary:
        staging = pathlib.Path(temporary) / "runtime"
        modules = staging / "modules"
        modules.mkdir(parents=True)
        shutil.copy2(root / "mod/autoexec.sh", staging / "autoexec.sh")
        # A checkout has an exact tag or a reproducible tag-distance identity.
        # Release bundles without .git carry the version stamped by CI.
        version_file = root / "mod/toolkit-version"
        if (root / ".git").exists():
            described = subprocess.run(
                ["git", "-C", str(root), "describe", "--tags", "--always", "--dirty"],
                capture_output=True, text=True, check=True,
            ).stdout.strip()
            toolkit_version = described.removeprefix("v")
        else:
            if not version_file.is_file():
                raise ValueError("this Toolkit bundle has no stamped version")
            toolkit_version = version_file.read_text(encoding="ascii").strip()
        if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9.+-]{0,47}", toolkit_version):
            raise ValueError("invalid toolkit version for the RX3 display")
        (staging / "toolkit-version").write_text(toolkit_version + "\n", encoding="ascii", newline="")
        library = staging / "lib"
        library.mkdir()
        shutil.copy2(root / "mod/lib/module-api.sh", library / "module-api.sh")
        shutil.copy2(root / "mod/lib/safe-mode.sh", library / "safe-mode.sh")
        compatibility_target = modules / "compatibility/module.sh"
        compatibility_target.parent.mkdir(parents=True)
        shutil.copy2(compatibility, compatibility_target)

        for patch in selected:
            stop.checkpoint()
            destination = modules / patch.runtime_directory
            destination.mkdir(parents=True, exist_ok=True)
            for runtime_file in patch.files:
                written = destination / runtime_file.target
                written.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(patch.directory / runtime_file.source, written)
                written.chmod(0o755 if runtime_file.executable else 0o644)
            for name, content in by_module.get(patch.patch_id, {}).items():
                (destination / name).write_bytes(content)
                (destination / name).chmod(0o644)
            if patch.arm_hook:
                hook_path = destination / patch.arm_hook.target
                supplied = prebuilt_hook or root / f"prebuilt/{patch.arm_hook.target}"
                if supplied.is_file():
                    notify(Message("job.armCheck"))
                    shutil.copy2(supplied, hook_path)
                    validate_arm_hook(hook_path)
                else:
                    notify(Message("job.compile"))
                    compile_arm_hook(patch.directory / patch.arm_hook.source, hook_path,
                                     sources=tuple(patch.directory.parent / unit
                                                   for unit in patch.arm_hook.sources))
        module_index = ["compatibility"] + [patch.runtime_directory for patch in selected]
        # newline="" keeps Python from translating these \n to os.linesep. The
        # index is read by /bin/sh on the player, where a trailing CR is part of
        # the directory name and fails the module-name check on every line.
        (modules / "index").write_text(
            "".join(f"{item}\n" for item in module_index), encoding="ascii", newline="",
        )
        # A module that runs in the core is switched on and off by the
        # orchestrator (activate_modules) and gets an ON/OFF row in Utility;
        # the others keep a read-only row.
        (modules / "utility").write_text(
            "".join(f"{patch.patch_id}|{label}|"
                    f"{int('core' in required_closure(selected, [patch.patch_id]))}\n"
                    for patch, label in _utility_rows(selected)),
            encoding="ascii", newline="",
        )
        (modules / "settings").write_text(settings_index(selected), encoding="ascii", newline="")
        (staging / "autoexec.sh").chmod(0o755)

        # The last point where stopping costs nothing: past here the image is
        # written, and install_durably is one move that either happens or does
        # not.
        stop.checkpoint()
        notify(Message("job.encrypt"))
        temporary_output = output_directory / f".autoexec.bin.{os.getpid()}.tmp"
        try:
            size = firmware_module.write_autoexec(staging, temporary_output, key_path)
            plain = firmware_module.read_autoexec(temporary_output, key_path)
            if firmware_module.autoexec_iso_metadata(plain) != "UsbAuto":
                raise ValueError("generated runtime has an unexpected ISO volume")
            final_output = output_directory / "autoexec.bin"
            notify(Message("job.write"))
            digest = install_durably(temporary_output, final_output)
        finally:
            temporary_output.unlink(missing_ok=True)

    installed = tuple(patch.patch_id for patch in selected)
    write_manifest(output_directory, firmware, installed, size, digest)
    notify(Message("job.done"))
    return BuildResult(final_output, size, digest, installed)
