"""Offline host builder for the experimental silent XPan crop profile (EOS R5 2.2.1)."""
from __future__ import annotations

import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import sys
from typing import Callable, NamedTuple

XPAN_TOOLS_DIR = Path(__file__).resolve().parent
XPAN_SRC_DIR = XPAN_TOOLS_DIR.parent
XPAN_RESIDENT_DIR = XPAN_SRC_DIR / "resident"
XPAN_ROW_DIR = XPAN_SRC_DIR / "frame-row"
VIDEO_DIR = XPAN_SRC_DIR.parent / "video_tools"  # the video tools of --profile extras
VIDEO_SRC_DIR = VIDEO_DIR / "src"
VIDEO_INC_DIR = VIDEO_DIR / "inc"  # their border to all other code
VIDEO_TOOLS_DIR = VIDEO_DIR / "tools"
REPO_ROOT = XPAN_SRC_DIR.parents[2]
R5_221_SRC_DIR = REPO_ROOT / "src" / "r5_221"
TOOLS_DIR = REPO_ROOT / "tools"
CONFIG_DIR = REPO_ROOT / "config"
if str(VIDEO_TOOLS_DIR) not in sys.path:
    sys.path.append(str(VIDEO_TOOLS_DIR))

import feature_contract
import frame_native_profile
import frame_row_profile
import menu_vector
import playback_mask_profile
import playback_native_profile
import q_label_profile
import record_indicator as ri
import screenshot as sc
import shutter_count as shc
import markers as mk
import false_color as fc
import false_color_key as fk
import scopes as sco
import video_page as vp
import quick_row as qr
import single_pass as sp
import counted as cd
import crop_ratio as cr

from contracts import (
    MANIFEST as M,
    TARGET_CONTRACT,
    XPAN_TARGET_CONTRACT,
    admit_xpan_rom_with_provenance,
    deployment,
    patch_startup,
    validate_layout,
    validate_write_buffer,
    validate_xpan_target_contract_consistency,
)
from image_format import finalize_image, inspect_image
from input_files import hash_regular_file, read_regular_file
import canon_names
import firmware_tables
import no_dump
from toolchain import POLICY_PATH, admit_toolchain, controlled_environment

FORBIDDEN_AUDIO_SYMBOLS = (
    "audio_attempt",
    "audio_attempt_descriptor",
    "audio_submit_once",
    "audio_render",
    "audio_descriptor",
    "shutter_descriptor",
    "audio_packed",
    "shutter_packed",
    "pcm_packed_roles",
    "pcm_runtime_prepare",
    "pcm_runtime_report",
    "pcm_runtime_ready",
    "pcm_runtime_state",
    "packed_pcm_decode",
    "puff",
    "sound_worker_play_shutter",
)

# XPan automatic post-shot review fix (always linked): hook entries and owners.
REVIEW_FIX_SYMBOLS = (
    "xpan_review_authority_entry",
    "xpan_review_authority_observe",
    "xpan_review_outline_entry",
    "xpan_review_outline_decide",
    "xpan_review_gate_crop",
    "review_crop_entry",
    "review_crop_original",
    "review_crop_native_post",
    "review_crop_apply",
)
# Preview and thumbnail of an XPan JPEG (issue #34, always linked with the crop).
PREVIEW_FIX_SYMBOLS = (
    "xpan_preview_resize_entry", "xpan_preview_thumb_entry", "xpan_preview_encode_entry",
    "xpan_preview_resize2_entry", "xpan_preview_thumb2_entry", "xpan_preview_encode2_entry",
    "xpan_preview_resize", "xpan_preview_thumb", "xpan_preview_record", "xpan_preview_note",
)

XPAN_RESIDENT_MODULES = (
    "root_plan",
    "root_profile",
    "root_native",
    "menu_table",
    "menu_native",
)

XPAN_C_MODULES = (
    "multi_plan",
    "code_patch",
    "boot_policy",
    "feature_pages",
    "heap_span",
    "heap_native",
    "gui_crop",
    "rect_crop",
    "jpeg_crop",
    "jpeg_crop_trace",
    "frame_tags",
    "frame_memory",
    "frame_native",
    "frame_native_trace",
    "frame_disable_trace",
    "export_refresh",
    "export_refresh_native",
    "playback_box",
    "playback_tags",
    "playback_native",
    "playback_mask_native",
    "q_label",
    "playback_report",
    "playback_reject",
    "playback_first_view",
    "ifd_memory",
    "xpan_authority",
    "xpan_review_gate",
    "review_crop",
    "preview_fix",
)

XPAN_ASM_MODULES = (
    ("target_page.S", "target-page.o"),
    ("root_switch.S", "root-switch.o"),
    ("menu_hooks.S", "menu-hooks.o"),
    ("gui_crop_trampoline.S", "gui-trampoline.o"),
    ("rect_crop_trampoline.S", "rect-trampoline.o"),
    ("jpeg_crop_hooks.S", "jpeg-hooks.o"),
    ("frame_native_hooks.S", "frame-native-hooks.o"),
    ("export_refresh_hook.S", "export-refresh-hook.o"),
    ("playback_native_hooks.S", "playback-native-hooks.o"),
    ("playback_mask_hooks.S", "playback-mask-hooks.o"),
    ("q_label_hooks.S", "q-label-hooks.o"),
    ("xpan_authority_hook.S", "xpan-authority-hook.o"),
    ("xpan_review_outline_hook.S", "xpan-review-outline-hook.o"),
    ("review_crop_hook.S", "review-crop-hook.o"),
    ("preview_fix_hooks.S", "preview-fix-hooks.o"),
)

# The shared runtime inside the lists above: the private root, the page patcher and
# the report export. A build without the XPan crop (crop=False, --profile extras)
# compiles these and its opt-in extras only; a crop build compiles the full lists.
RUNTIME_RESIDENT_MODULES = ("root_plan", "root_profile", "root_native")
RUNTIME_C_MODULES = (
    "multi_plan", "code_patch", "boot_policy", "feature_pages", "export_refresh", "export_refresh_native",
)
# menu_hooks.S holds root_peer_shim; R5_XPAN_CROP_OFF leaves its menu shims and vector out.
RUNTIME_ASM_SOURCES = ("target_page.S", "root_switch.S", "menu_hooks.S", "export_refresh_hook.S")
CROP_OFF_DEFINE = "-DR5_XPAN_CROP_OFF=1"
# Owners of the crop that must not be linked without it, besides REVIEW_FIX_SYMBOLS
# and the destination of every crop hook (crop_symbols).
CROP_OWNER_SYMBOLS = (
    "menu_prepare", "menu_install", "menu_image_table_getter", "menu_report", "menu_vector",
    "menu_table_build", "heap_native_admit", "root_ifd_memory_admitted",
    "jpeg_crop_trace_report", "frame_native_report", "frame_disable_report", "playback_report",
    "playback_native_cache_snapshot", "playback_box_kind", "frame_native_admit", "playback_mask_fit_begin",
)


def crop_symbols() -> tuple[str, ...]:
    """Every symbol a build without the XPan crop must not link."""
    _, with_crop, _ = feature_contract.load_hooks()
    hooks = [h["destination"] for h in with_crop if h["destination"] not in feature_contract.RUNTIME_DESTINATIONS]
    return tuple(dict.fromkeys((*CROP_OWNER_SYMBOLS, *REVIEW_FIX_SYMBOLS, *PREVIEW_FIX_SYMBOLS, *hooks)))


def _modules(crop: bool) -> tuple[tuple[str, ...], tuple[str, ...], tuple[tuple[str, str], ...]]:
    """(resident C, C, ASM) base modules of a build, in the crop build's order."""
    if crop:
        return XPAN_RESIDENT_MODULES, XPAN_C_MODULES, XPAN_ASM_MODULES
    return (
        tuple(n for n in XPAN_RESIDENT_MODULES if n in RUNTIME_RESIDENT_MODULES),
        tuple(n for n in XPAN_C_MODULES if n in RUNTIME_C_MODULES),
        tuple(m for m in XPAN_ASM_MODULES if m[0] in RUNTIME_ASM_SOURCES),
    )


XPAN_HEADER_NAMES = (
    "root_plan.h",
    "root_native.h",
    "menu_table.h",
    "menu_native.h",
    "multi_plan.h",
    "code_patch.h",
    "boot_policy.h",
    "feature_pages.h",
    "geometry.h",
    "heap_span.h",
    "heap_native.h",
    "gui_crop.h",
    "rect_crop.h",
    "jpeg_crop.h",
    "jpeg_crop_trace.h",
    "frame_tags.h",
    "frame_memory.h",
    "frame_native.h",
    "frame_native_profile.h",
    "frame_native_trace.h",
    "frame_disable_trace.h",
    "export_refresh.h",
    "playback_box.h",
    "playback_tags.h",
    "playback_native.h",
    "playback_native_profile.h",
    "playback_mask_native.h",
    "playback_mask_profile.h",
    "q_label.h",
    "q_label_profile.h",
    "playback_report.h",
    "playback_reject.h",
    "playback_first_view.h",
    "ifd_memory.h",
    "xpan_authority.h",
    "xpan_review_gate.h",
    "review_crop.h",
    "preview_fix.h",
)


def _check_profile_headers_sync() -> None:
    if json.loads((XPAN_TOOLS_DIR / "frame-native-hooks.json").read_text()) != frame_native_profile.inventory():
        raise ValueError("framing hook inventory drift")
    if (XPAN_SRC_DIR / "frame_native_profile.h").read_text() != frame_native_profile.header():
        raise ValueError("framing source profile drift")
    for name, mod in (
        ("playback_native", playback_native_profile),
        ("playback_mask", playback_mask_profile),
    ):
        inv_name = "playback-native-hooks.json" if name == "playback_native" else "playback-mask-hooks.json"
        if json.loads((XPAN_TOOLS_DIR / inv_name).read_text()) != mod.inventory():
            raise ValueError(name + " hook inventory drift")
        if (XPAN_SRC_DIR / f"{name}_profile.h").read_text() != mod.header():
            raise ValueError(name + " source profile drift")
    if json.loads((XPAN_TOOLS_DIR / "q-label-hooks.json").read_text()) != q_label_profile.inventory():
        raise ValueError("Q label hook inventory drift")
    if (XPAN_SRC_DIR / "q_label_profile.h").read_text() != q_label_profile.header():
        raise ValueError("Q label source profile drift")


def _tracked_input_paths() -> list[Path]:
    paths: list[Path] = []
    paths.extend(
        R5_221_SRC_DIR / n
        for n in ("observer.h", "observer.S", "sound_boot.h", "sound_boot.c", "canon_start.h", "canon_start.c",
                  "sound_worker.h", "footer.S")
    )
    paths.extend(
        XPAN_RESIDENT_DIR / n
        for n in (
            "boot_mmu.h",
            "boot_mmu.c",
            "boot_mmu_capture.inc",
            "handoff.S",
            "handoff.ld",
            "observer.c",
            "sound_worker.c",
        )
    )
    paths.extend(XPAN_ROW_DIR / n for n in ("frame_row.h", "frame_row.c"))
    paths.extend(XPAN_SRC_DIR / f"{n}.c" for n in XPAN_RESIDENT_MODULES)
    paths.extend(XPAN_SRC_DIR / f"{n}.c" for n in XPAN_C_MODULES)
    paths.extend(XPAN_SRC_DIR / n for n in XPAN_HEADER_NAMES)
    paths.extend(XPAN_SRC_DIR / s for s, _ in XPAN_ASM_MODULES)
    paths.extend(XPAN_SRC_DIR / n for n in ri.SOURCE_NAMES)
    paths.extend(XPAN_SRC_DIR / n for n in sc.SOURCE_NAMES)
    paths.extend(XPAN_SRC_DIR / n for n in shc.SOURCE_NAMES)
    paths.extend(XPAN_SRC_DIR / n for n in cr.SOURCE_NAMES)
    paths.extend(_video_file(n) for n in mk.SOURCE_NAMES)
    paths.extend(_video_file(n) for n in fc.SOURCE_NAMES)
    paths.extend(_video_file(n) for n in fk.SOURCE_NAMES)
    paths.extend(_video_file(n) for n in sco.SOURCE_NAMES)
    paths.extend(_video_file(n) for n in vp.SOURCE_NAMES)
    paths.extend(_video_file(n) for n in qr.SOURCE_NAMES)
    paths.extend(_video_file(n) for n in sp.SOURCE_NAMES)
    paths.extend(_video_file(n) for n in cd.SOURCE_NAMES)
    paths.append(VIDEO_INC_DIR / "video_tools.h")
    paths.extend(
        CONFIG_DIR / n
        for n in (
            "firmware.json", "target_contract.json", "xpan_target_contract.json", "toolchain_policy.json",
            "features.json",
        )
    )
    paths.extend(
        TOOLS_DIR / n
        for n in ("build.py", "features.py", "contracts.py", "toolchain.py", "image_format.py", "input_files.py")
    )
    paths.extend(
        XPAN_TOOLS_DIR / n
        for n in (
            "xpan_build.py",
            "feature_contract.py",
            "frame_row_profile.py",
            "menu_vector.py",
            "frame_native_profile.py",
            "playback_native_profile.py",
            "playback_mask_profile.py",
            "q_label_profile.py",
            "feature-contract.json",
            "frame-native-hooks.json",
            "playback-native-hooks.json",
            "playback-mask-hooks.json",
            "q-label-hooks.json",
            "xpan-review-hooks.json",
            "xpan_font.json",
            *ri.TOOL_NAMES,
            *sc.TOOL_NAMES,
            *shc.TOOL_NAMES,
            *cr.TOOL_NAMES,
        )
    )
    paths.extend(VIDEO_TOOLS_DIR / n for n in (*mk.TOOL_NAMES, *fc.TOOL_NAMES, *fk.TOOL_NAMES, *sco.TOOL_NAMES, *vp.TOOL_NAMES, *qr.TOOL_NAMES,
                                              *sp.TOOL_NAMES, *cd.TOOL_NAMES))
    paths.append(TOOLS_DIR / "audio_profile.py")
    paths.extend(canon_names.INPUTS)
    return paths


def _video_file(name: str) -> Path:
    """A file of the video tools: the headers of their border lie in inc, all else in src."""
    border = VIDEO_INC_DIR / name
    return border if border.is_file() else VIDEO_SRC_DIR / name


def _option_source(name: str) -> Path:
    """A source file of an option: those of the video tools lie in a folder of their own."""
    video = VIDEO_SRC_DIR / name
    return video if video.is_file() else XPAN_SRC_DIR / name


def _optional_extensions(
    indicator_on: bool, screenshot_on: bool, count_on: bool = False, crop: bool = True, ratio_on: bool = False,
    markers_on: bool = False, colors_on: bool = False, key_on: bool = False, scopes_on: bool = False, page_on: bool = False, row_on: bool = False,
    fast_on: bool = False,
) -> tuple[str, ...]:
    """Opt-in hook extensions in their fixed order (record indicator, screenshot, shutter count, crop ratio, markers,
    false color, its key, scopes, the page in the menu, the quick row, the diagrams in the fast modes)."""
    return (
        *((ri.HOOK_EXTENSION,) if indicator_on else ()), *((sc.HOOK_EXTENSION,) if screenshot_on else ()),
        *(shc.extensions(crop, page_on) if count_on else ()), *((cr.HOOK_EXTENSION,) if ratio_on else ()),
        *((mk.HOOK_EXTENSION,) if markers_on else ()),
        *((fc.GUARD_EXTENSION,) if colors_on else ()),
        *((fk.GUARD_EXTENSION,) if key_on else ()),
        *((sco.HOOK_EXTENSION,) if scopes_on else ()),
        *((vp.GUARD_EXTENSION,) if page_on else ()),
        *((qr.extension(screenshot_on),) if row_on else ()),
        *((sp.GUARD_EXTENSION,) if fast_on else ()),
    )


NO_EXTRA_MESSAGE = (
    "a build without the XPan crop needs at least one of --record-indicator, --record-stop-indicator, --screenshot, "
    "--shutter-count, --marker-lines, --marker-frame, --false-color, --scopes"
)


def _worker_limitation(
    indicator_on: bool, screenshot_on: bool, count_on: bool, crop: bool, ratio_on: bool = False, markers_on: bool = False,
    colors_on: bool = False, key_on: bool = False, scopes_on: bool = False, page_on: bool = False, row_on: bool = False,
    fast_on: bool = False,
    counted: tuple[str, ...] = (),
) -> str:
    """What the resident worker runs each tick, for the build record."""
    name = "XPan worker" if crop else "Extras worker (no XPan crop)"
    steps = [
        *(["rec_tone_step"] if indicator_on else []), *(["combo_observe_step"] if screenshot_on else []),
        *(["shutter_count_step"] if count_on else []), *(["crop_store_step"] if ratio_on else []),
        *(["markers_step"] if markers_on else []), *(["false_color_step"] if colors_on else []),
        *(["false_color_key_step"] if key_on else []), *(["scopes_step"] if scopes_on else []),
        *(["counted_step"] if counted else []),
        *(["video_page_step"] if page_on else []), *(["quick_row_step"] if row_on else []),
    ]
    if not steps:
        return "Headless XPan worker runs boot_mmu_tick only; shutter audio disabled"
    return f"{name} runs {', '.join(steps)} then boot_mmu_tick; shutter audio disabled"


def _camera_regions(
    target_contract: dict, xpan_contract: dict, indicator_on: bool, screenshot_on: bool, count_on: bool,
    ratio_on: bool = False, crop: bool = False, markers_on: bool = False, colors_on: bool = False, key_on: bool = False,
    scopes_on: bool = False,
    page_on: bool = False,
    row_on: bool = False,
    fast_on: bool = False,
    copy_on: bool = False,
) -> list[dict]:
    """The parts of Canon's ROM that the camera compares, for the crop and the extras that this build has."""
    selected = zip(no_dump.EXTRAS, (indicator_on, screenshot_on, count_on, markers_on, colors_on, key_on, scopes_on, page_on, row_on, fast_on, copy_on, ratio_on), strict=True)
    return no_dump.regions(target_contract, xpan_contract, tuple(name for name, on in selected if on), crop)


# The objects that hold xpan_frame_row_cases, each its own copy: the header defines it static.
ROW_TABLE_SOURCES = (("frame_native.c", "frame_native.o"), ("frame_row.c", "frame-row.o"))
ROW_TABLE_RATIO_SOURCE = ("crop_ratio.c", "crop_ratio.o")
ROW_CHECK_DIR = "row-check"
ROW_CHECK_FIRST = 0xC0DE0000  # the values that stand for Canon's numbers in the second compile


def _row_table_objects(ratio_on: bool) -> tuple[str, ...]:
    return tuple(o for _s, o in (*ROW_TABLE_SOURCES, *((ROW_TABLE_RATIO_SOURCE,) if ratio_on else ())))


def _row_check_profile(profile: dict) -> dict:
    """The profile of a build without a dump, with another value than 0 in every place that the camera fills."""
    admitted = [{**item, "original": list(item["original"]), "projected": list(item["projected"])} for item in profile["admitted"]]
    table = bytearray(frame_row_profile.case_bytes(profile))
    value = ROW_CHECK_FIRST
    for _address, offset, size in frame_row_profile.camera_pieces():
        for at in range(offset, offset + size, 4):
            struct.pack_into("<I", table, at, value)
            value += 1
    for case, item in enumerate(admitted):
        words = struct.unpack_from("<24I", table, case * 96)
        item["original"], item["projected"] = list(words[:12]), list(words[12:])
    return {**profile, "admitted": admitted}


def _camera_pieces(symbols: dict, row_tables: list[int], crop: bool, manifest: dict, xpan_contract: dict) -> list:
    """What the camera copies from its ROM into the loaded image, by the addresses where the places are linked."""
    pieces = [no_dump.Piece(manifest["main_start"], symbols["boot_shadow_page"], 4096)]
    if crop:
        resource = xpan_contract["menu_vector_resource"]
        pieces += [
            no_dump.Piece(address, symbols["menu_vector"] + offset, size)
            for address, offset, size in menu_vector.camera_pieces(resource["address"], resource["bytes"])
        ]
        pieces += [
            no_dump.Piece(address, table + offset, size)
            for table in row_tables for address, offset, size in frame_row_profile.camera_pieces()
        ]
    return pieces


class XPanRomAdmission(NamedTuple):
    rom_caller_path: str | None  # these three are None in a build without a ROM dump
    rom_resolved: Path | None
    rom_bytes: bytes | None
    hooks: list[dict]
    startup: bytes
    rom_provenance: dict
    row_profile: dict | None  # None without the XPan crop
    vector_bytes: bytes | None
    vector_proof: dict | None


def admit_xpan_rom(
    rom_path: Path | None,
    *,
    indicator: str | None,
    stop_indicator: str | None,
    screenshot: str | None = None,
    shutter_count: str | None = None,
    crop_ratio: str | None = None,
    marker_lines: str | None = None,
    marker_frame: str | None = None,
    false_color: str | None = None,
    false_color_key: str | None = None,
    scopes: str | None = None,
    video_menu: str | None = None,
    quick_row: str | None = None,
    scopes_fast_modes: str | None = None,
    cie_diagram: str | None = None,
    playback_scopes: str | None = None,
    manifest: dict = M,
    target_contract: dict = TARGET_CONTRACT,
    xpan_contract: dict = XPAN_TARGET_CONTRACT,
    xpan_hooks: list[dict] | None = None,
    crop: bool = True,
) -> XPanRomAdmission:
    """Strictly admit the selected ROM for an XPan build of this start/stop cue and screenshot choice.

    Reads the ROM and the committed hook inventory only and derives the ROM-backed
    framing rows and menu vector in memory; writes nothing. build_xpan_image runs
    exactly this before it creates its output directory.

    crop=False (--profile extras) admits a build without the XPan crop: it needs a
    cue or the screenshot, keeps only the runtime hooks and the extras' own hooks (of
    xpan_hooks too), and neither checks nor derives the framing rows, the menu vector
    or the playback route words.

    rom_path None is a build without a dump: the camera then checks the same regions itself and copies what the
    image needs of Canon's ROM (tools/no_dump.py). The framing rows and the menu vector then hold R Mod's own
    numbers only."""
    if type(crop) is not bool:
        raise ValueError("crop must be bool")
    indicator = ri.admit_choice(indicator, "start")
    stop_indicator = ri.admit_choice(stop_indicator, "stop")
    indicator_on = ri.enabled(indicator, stop_indicator)
    screenshot = sc.admit_choice(screenshot)
    screenshot_on = sc.enabled(screenshot)
    shutter_count = shc.admit_choice(shutter_count)
    count_on = shc.enabled(shutter_count)
    crop_ratio = cr.admit_choice(crop_ratio)
    ratio_on = cr.enabled(crop_ratio)
    if ratio_on and not crop:
        raise ValueError(f"{cr.FLAG} needs the XPan crop")
    marker_lines, marker_frame = mk.admit(marker_lines, marker_frame)
    markers_on = mk.enabled(marker_lines, marker_frame)
    if markers_on and crop:
        raise ValueError(f"{' and '.join(mk.FLAGS.values())} need a build without the XPan crop")
    false_color = fc.admit(false_color)
    colors_on = fc.enabled(false_color)
    if colors_on and crop:
        raise ValueError(f"{fc.FLAG} needs a build without the XPan crop")
    false_color_key = fk.admit(false_color_key)
    key_on = fk.enabled(false_color_key)
    if key_on and not colors_on:
        raise ValueError(f"{fk.FLAG} needs {fc.FLAG}")
    scopes = sco.admit(scopes)
    scopes_on = sco.enabled(scopes)
    if scopes_on and crop:
        raise ValueError(f"{sco.FLAG} needs a build without the XPan crop")
    video_menu = vp.admit(video_menu)
    page_on = vp.enabled(video_menu)
    if page_on and not scopes_on:
        raise ValueError(f"{vp.FLAG} needs {sco.FLAG}")
    quick_row = qr.admit(quick_row)
    row_on = qr.enabled(quick_row)
    if row_on and not page_on:
        raise ValueError(f"{qr.FLAG} needs {vp.FLAG}")
    scopes_fast_modes = sp.admit(scopes_fast_modes)
    fast_on = sp.enabled(scopes_fast_modes)
    if fast_on and not page_on:
        raise ValueError(f"{sp.FLAG} needs {vp.FLAG}")
    copy_on = cd.uses_copy_unit(cd.selected(cie_diagram=cie_diagram, playback_scopes=playback_scopes))
    optional_extensions = _optional_extensions(
        indicator_on, screenshot_on, count_on, crop, ratio_on, markers_on, colors_on, key_on, scopes_on, page_on, row_on, fast_on)
    if not crop and not optional_extensions:
        raise ValueError(NO_EXTRA_MESSAGE)
    if rom_path is not None:
        rom_caller_path = str(rom_path)
        rom_resolved = Path(rom_path).resolve(strict=True)
        rom_bytes = read_regular_file(rom_resolved, exact_bytes=manifest["dump_bytes"])

    loaded_contract, loaded_hooks, _ = feature_contract.load_hooks(optional_extensions=optional_extensions, crop=crop)
    if xpan_hooks is None:
        hooks_to_check = loaded_hooks
    elif crop:
        hooks_to_check = xpan_hooks
    else:
        hooks_to_check = feature_contract.without_crop(xpan_hooks, optional_extensions)
    if any(h["destination"] == "rec_state_entry" for h in hooks_to_check) != indicator_on:
        raise ValueError(
            f"record indicator hook inventory disagrees with --record-indicator {indicator} "
            f"--record-stop-indicator {stop_indicator}"
        )
    screenshot_records = sorted(
        (int(h["va"], 16), h["length"], h["original_hex"].lower(), h["destination"])
        for h in hooks_to_check if h["destination"] in {d for *_, d in sc.HOOKS}
    )
    if screenshot_records != (sorted((va, n, o, d) for va, n, o, d in sc.HOOKS) if screenshot_on else []):
        raise ValueError(f"screenshot hook inventory disagrees with --screenshot {screenshot}")
    # With --scopes the window of the menu's texts has another owner, which sco.check_hooks looks at
    shc.check_hooks([h for h in hooks_to_check if h["destination"] != sco.video_menu.TEXT_ENTRY], selected=count_on, crop=crop, menu=page_on)
    cr.check_hooks(hooks_to_check, selected=ratio_on)
    mk.check_hooks(hooks_to_check, selected=markers_on)
    sco.check_hooks(hooks_to_check, selected=scopes_on)
    qr.check_hooks(hooks_to_check, selected=row_on, screenshot=screenshot_on)

    if rom_path is None:
        validate_xpan_target_contract_consistency(
            manifest, target_contract, xpan_contract, hooks=hooks_to_check, record_indicator=indicator_on,
            screenshot=screenshot_on, shutter_count=count_on, crop_ratio=ratio_on, markers=markers_on,
            false_color=colors_on, false_color_key=key_on, scopes=scopes_on, video_menu=page_on, quick_row=row_on, scopes_fast_modes=fast_on,
            cie_diagram=copy_on, guard_pages=[int(v, 16) for v in loaded_contract["source_guard_pages"]],
        )
        camera_regions = _camera_regions(
            target_contract, xpan_contract, indicator_on, screenshot_on, count_on, ratio_on, crop, markers_on, colors_on, key_on, scopes_on, page_on, row_on, fast_on, copy_on
        )
        provenance = no_dump.admission(target_contract, camera_regions)
        if not crop:
            return XPanRomAdmission(
                None, None, None, hooks_to_check, no_dump.stand_in(manifest), {**provenance, "xpan_crop": False},
                None, None, None,
            )
        # The camera compares the three route words as a part of their page: it has to be a guard page that it compares.
        guard_pages = {int(v, 16) for v in loaded_contract["source_guard_pages"]}
        compared_pages = {e["address"] for e in camera_regions if e["bytes"] == 4096}
        for role, va, _raw in playback_mask_profile.ROUTE_WORDS:
            if (va & ~4095) not in guard_pages or (va & ~4095) not in compared_pages:
                raise ValueError(f"playback fit route word {role} at {hex(va)} lies in no page that the camera compares")
        row_profile = frame_row_profile.build_profile_without_rom(
            identity=no_dump.IDENTITY, expected_table_sha256=xpan_contract["framing_table"]["sha256"]
        )
        vector_bytes, vector_proof = menu_vector.build_without_rom(linearize=True)
        return XPanRomAdmission(
            None, None, None, hooks_to_check, no_dump.stand_in(manifest), provenance, row_profile,
            vector_bytes, vector_proof,
        )

    startup, rom_provenance = admit_xpan_rom_with_provenance(
        rom_bytes,
        manifest=manifest,
        contract=target_contract,
        xpan_contract=xpan_contract,
        hooks=hooks_to_check,
        record_indicator=indicator_on,
        screenshot=screenshot_on,
        **({"shutter_count": True} if count_on else {}),
        **({"crop_ratio": True} if ratio_on else {}),
        **({"markers": True} if markers_on else {}),
        **({"false_color": True} if colors_on else {}),
        **({"false_color_key": True} if key_on else {}),
        **({"scopes": True} if scopes_on else {}),
        **({"video_menu": True} if page_on else {}),
        **({"quick_row": True} if row_on else {}),
        **({"scopes_fast_modes": True} if fast_on else {}),
        **({"cie_diagram": True} if copy_on else {}),  # the same code of Canon's for both that use the copy unit
        guard_pages=[int(v, 16) for v in loaded_contract["source_guard_pages"]],
        **({} if crop else {"crop": False}),
    )
    if not crop:
        return XPanRomAdmission(
            rom_caller_path, rom_resolved, rom_bytes, hooks_to_check, startup, rom_provenance, None, None, None,
        )

    # The JPEG-only XPan Quick Review route rewrites the fit caller's saved r8: its three
    # instructions must sit in a fingerprinted guard page and read exactly as pinned.
    guard_pages = {int(v, 16) for v in loaded_contract["source_guard_pages"]}
    for role, va, raw in playback_mask_profile.ROUTE_WORDS:
        offset = va - manifest["rom_base"]
        if (va & ~4095) not in guard_pages or rom_bytes[offset:offset + len(raw) // 2].hex() != raw:
            raise ValueError(f"playback fit route word {role} at {hex(va)} differs from its pin")

    # Derive ROM-backed framing rows and XPan menu vector only after strict ROM admission.
    row_profile = frame_row_profile.build_profile_from_rom(
        rom_bytes,
        rom_sha256=rom_provenance["sha256"],
        expected_table_sha256=xpan_contract["framing_table"]["sha256"],
        caller_path=rom_caller_path,
        resolved_path=str(rom_resolved),
    )
    vector_bytes, _, vector_proof = menu_vector.build_from_rom(
        rom_bytes,
        expected_resource_sha256=xpan_contract["menu_vector_resource"]["sha256"],
        resource_va=xpan_contract["menu_vector_resource"]["address"],
        resource_bytes=xpan_contract["menu_vector_resource"]["bytes"],
        linearize=True,
    )
    return XPanRomAdmission(
        rom_caller_path, rom_resolved, rom_bytes, hooks_to_check, startup, rom_provenance, row_profile,
        vector_bytes, vector_proof,
    )


def build_xpan_image(
    *,
    rom_path: Path | None,
    toolchain_dir: Path,
    output_dir: Path,
    validate_output_dir: Callable[[Path], Path],
    manifest_input_key: Callable[[str | Path], str],
    observer_source_header: Callable[[dict, str], str],
    shutter_worker_source_header: Callable[[dict], str],
    manifest: dict = M,
    target_contract: dict = TARGET_CONTRACT,
    xpan_contract: dict = XPAN_TARGET_CONTRACT,
    xpan_hooks: list[dict] | None = None,
    policy_path: Path = POLICY_PATH,
    record_indicator: str | None = None,
    record_stop_indicator: str | None = None,
    screenshot: str | None = None,
    shutter_count: str | None = None,
    crop_ratio: str | None = None,
    marker_lines: str | None = None,
    marker_frame: str | None = None,
    false_color: str | None = None,
    false_color_key: str | None = None,
    scopes: str | None = None,
    video_menu: str | None = None,
    quick_row: str | None = None,
    scopes_fast_modes: str | None = None,
    histogram: str | None = None,
    cie_diagram: str | None = None,
    playback_scopes: str | None = None,
    crop: bool = True,
    choice: firmware_tables.Choice | None = None,
) -> dict:
    """Execute the offline experimental XPan crop-only build into a fresh directory.

    Silent by default. record_indicator selects the opt-in movie record start cue
    and record_stop_indicator the stop cue (issue #14); with both "off" (the
    default) none of their code, hook or pages is linked. screenshot "rate" links the
    one-press screenshot (tools/screenshot.py); "off" (the default) links none of it.
    shutter_count "total" or "both" links the lifetime counters in the Setup menu
    (tools/shutter_count.py); "off" (the default) links none of it. crop_ratio "camera"
    lets the user change the crop's ratio in the camera (tools/crop_ratio.py).
    marker_lines and marker_frame put framing lines over the live picture (tools/markers.py),
    only without the crop; with both "off" (the default) none of it is linked. false_color puts
    exposure colours over the live picture of a movie (tools/false_color.py), also without the crop,
    false_color_key a key to them (tools/false_color_key.py), and scopes a waveform from the camera's own waveform unit (tools/scopes.py), on firmware 2.2.1.
    video_menu adds R Mod's own page in Canon's menu, where these tools are set (tools/video_page.py), and quick_row a row of
    buttons for them over the live picture (tools/quick_row.py). scopes_fast_modes adds the diagrams in 8K MP4 and in 4K at 100p and
    120p (tools/single_pass.py).
    buttons for them over the live picture (tools/quick_row.py). histogram, cie_diagram and playback_scopes add diagrams that the processor
    makes (tools/counted.py).

    crop=False (--profile extras) builds the same runtime and the selected extras
    without the XPan crop: no crop module, hook, framing row or menu vector, compiled
    with R5_XPAN_CROP_OFF. It needs at least one of the options above. With
    crop=True nothing about the build differs from before this parameter existed."""
    if type(crop) is not bool:
        raise ValueError("crop must be bool")
    indicator = ri.admit_choice(record_indicator, "start")
    stop_indicator = ri.admit_choice(record_stop_indicator, "stop")
    indicator_on = ri.enabled(indicator, stop_indicator)
    screenshot = sc.admit_choice(screenshot)
    screenshot_on = sc.enabled(screenshot)
    shutter_count = shc.admit_choice(shutter_count)
    count_on = shc.enabled(shutter_count)
    crop_ratio = cr.admit_choice(crop_ratio)
    ratio_on = cr.enabled(crop_ratio)
    if ratio_on and not crop:
        raise ValueError(f"{cr.FLAG} needs the XPan crop")
    marker_lines, marker_frame = mk.admit(marker_lines, marker_frame)
    markers_on = mk.enabled(marker_lines, marker_frame)
    if markers_on and crop:
        raise ValueError(f"{' and '.join(mk.FLAGS.values())} need a build without the XPan crop")
    false_color = fc.admit(false_color)
    colors_on = fc.enabled(false_color)
    if colors_on and crop:
        raise ValueError(f"{fc.FLAG} needs a build without the XPan crop")
    false_color_key = fk.admit(false_color_key)
    key_on = fk.enabled(false_color_key)
    if key_on and not colors_on:
        raise ValueError(f"{fk.FLAG} needs {fc.FLAG}")
    scopes = sco.admit(scopes)
    scopes_on = sco.enabled(scopes)
    if scopes_on and crop:
        raise ValueError(f"{sco.FLAG} needs a build without the XPan crop")
    video_menu = vp.admit(video_menu)
    page_on = vp.enabled(video_menu)
    if page_on and not scopes_on:
        raise ValueError(f"{vp.FLAG} needs {sco.FLAG}")
    quick_row = qr.admit(quick_row)
    row_on = qr.enabled(quick_row)
    if row_on and not page_on:
        raise ValueError(f"{qr.FLAG} needs {vp.FLAG}")
    scopes_fast_modes = sp.admit(scopes_fast_modes)
    fast_on = sp.enabled(scopes_fast_modes)
    if fast_on and not page_on:
        raise ValueError(f"{sp.FLAG} needs {vp.FLAG}")
    counted = cd.selected(histogram=histogram, cie_diagram=cie_diagram, playback_scopes=playback_scopes)
    if counted and not page_on:
        raise ValueError(f"{cd.FLAGS[counted[0]]} needs {vp.FLAG}")
    optional_extensions = _optional_extensions(
        indicator_on, screenshot_on, count_on, crop, ratio_on, markers_on, colors_on, key_on, scopes_on, page_on, row_on, fast_on)
    if not crop and not optional_extensions:
        raise ValueError(NO_EXTRA_MESSAGE)
    indicator_facts = ri.facts(indicator, stop_indicator) if indicator_on else None
    screenshot_facts = sc.facts(screenshot) if screenshot_on else None
    count_facts = shc.facts(shutter_count) if count_on else None
    ratio_facts = cr.facts(crop_ratio) if ratio_on else None
    marker_facts = mk.facts(marker_lines, marker_frame) if markers_on else None
    color_facts = fc.facts(false_color) if colors_on else None
    key_facts = fk.facts(false_color_key) if key_on else None
    scope_facts = sco.facts(scopes, page=page_on) if scopes_on else None
    page_facts = vp.facts(video_menu) if page_on else None
    row_facts = qr.facts(quick_row, screenshot=screenshot_on) if row_on else None
    fast_facts = sp.facts(scopes_fast_modes) if fast_on else None
    env = controlled_environment()
    _check_profile_headers_sync()
    _, toolchain_admission = admit_toolchain(toolchain_dir, policy_path=policy_path)

    (
        rom_caller_path, rom_resolved, rom_bytes, hooks_to_check, startup, rom_provenance, row_profile,
        vector_bytes, vector_proof,
    ) = admit_xpan_rom(
        rom_path,
        indicator=indicator,
        stop_indicator=stop_indicator,
        screenshot=screenshot,
        shutter_count=shutter_count,
        crop_ratio=crop_ratio,
        marker_lines=marker_lines,
        marker_frame=marker_frame,
        false_color=false_color,
        false_color_key=false_color_key,
        scopes=scopes,
        video_menu=video_menu,
        quick_row=quick_row,
        scopes_fast_modes=scopes_fast_modes,
        cie_diagram=cie_diagram,
        playback_scopes=playback_scopes,
        manifest=manifest,
        target_contract=target_contract,
        xpan_contract=xpan_contract,
        xpan_hooks=xpan_hooks,
        crop=crop,
    )
    actual_rom_sha256 = rom_provenance["sha256"]
    from_camera = rom_path is None
    if choice is None:
        choice = firmware_tables.Choice(firmware_tables.HOME, {})
    linked = bool(choice)  # tables for other firmwares behind the image
    if from_camera:
        camera_checksums = no_dump.load_checksums()
        camera_regions = _camera_regions(
            target_contract, xpan_contract, indicator_on, screenshot_on, count_on, ratio_on, crop, markers_on, colors_on, key_on, scopes_on, page_on, row_on, fast_on,
            cd.uses_copy_unit(counted)
        )
        row_objects = _row_table_objects(ratio_on) if crop else ()

        def camera_facts(block: bytes, symbols: dict | None, row_tables: list[int] | None) -> str:
            """startup-facts.inc; before the first link nothing has an address yet, and only the number of rows counts."""
            symbols = symbols or {"boot_shadow_page": 0, "menu_vector": 0, "copied_startup": 0}
            pieces = _camera_pieces(
                symbols, [0] * len(row_objects) if row_tables is None else row_tables, crop, manifest, xpan_contract
            )
            return no_dump.facts(
                camera_regions, camera_checksums, block, manifest, pieces=pieces, startup_address=symbols["copied_startup"],
                linked=linked,
            )

    # Create output directory only after all inputs and derived resources validate cleanly.
    out = validate_output_dir(output_dir)

    boot_va = 0xE0100000
    boot_off = boot_va - manifest["rom_base"]
    # Without a dump it is empty, and the camera copies its own page into it (tools/no_dump.py).
    (out / "target-page.bin").write_bytes(bytes(4096) if from_camera else rom_bytes[boot_off : boot_off + 4096])
    if crop:
        frame_row_profile.write_generated(out / "frame-row", row_profile)
        (out / "menu-vector.bin").write_bytes(vector_bytes)
        (out / "menu-vector-source.h").write_text(f"#define MENU_VECTOR_BYTES {len(vector_bytes)}u\n")
    feature = feature_contract.generate(
        out,
        rom_bytes,
        actual_rom_sha256=actual_rom_sha256,
        hooks_override=hooks_to_check,
        rom_base=manifest["rom_base"],
        optional_extensions=optional_extensions,
        **({} if crop else {"crop": False}),
        **({"page_checksums": no_dump.page_checksums(camera_checksums)} if from_camera else {}),
        **({"linked": True} if linked else {}),
    )

    profile = "crop-only" if crop else "extras-only"
    configuration = {
        "profile": profile,
        "audio": None,
        "shutter_audio": None,
        "packed_audio": None,
        "lossless_packed_full_audio": False,
        "capture_observer": True,
        "shutter_feedback": False,
        "boot_mmu_observations": True,
        "secondary_entry_observations": True,
        "private_feature_root": True,
        "native_crop_large_trial": crop,
        "native_rear_lcd_trial": crop,
        "captured_frame_tags": crop,
        "precopy_report_refresh": True,
        "xpan_instant_review_fix": crop,
        "feature_contract": feature,
        "menu_vector_proof": vector_proof,
        "record_indicator": indicator_facts,
    }
    if screenshot_on:  # absent when off: the default configuration (and its source digest) is unchanged
        configuration["screenshot"] = screenshot_facts
    if count_on:
        configuration["shutter_count"] = count_facts
    if ratio_on:
        configuration["crop_ratio"] = ratio_facts
    if markers_on:
        configuration["markers"] = marker_facts
    if colors_on:
        configuration["false_color"] = color_facts
    if key_on:
        configuration["false_color_key"] = key_facts
    if scopes_on:
        configuration["scopes"] = scope_facts
    if page_on:
        configuration["video_menu"] = page_facts
    if row_on:
        configuration["quick_row"] = row_facts
    if fast_on:
        configuration["scopes_fast_modes"] = fast_facts
    for option in counted:
        configuration[option] = cd.facts(option)
    if not crop:  # absent with the crop, for the same reason
        configuration["xpan_crop"] = False
    if from_camera:
        configuration["startup_from_camera"] = True
    if linked:
        configuration["firmware"] = choice.record()["starts_on"]

    tracked = [*_tracked_input_paths(), *(no_dump.INPUTS if from_camera else ()),
               *(firmware_tables.inputs(choice) if linked else ())]
    fingerprint = lambda: {str(p): hash_regular_file(p) for p in tracked}
    inputs = fingerprint()
    commands: list[dict] = []

    source_manifest = {
        "inputs": {manifest_input_key(name): h for name, h in inputs.items()},
        "configuration": configuration,
    }
    manifest_bytes = json.dumps(source_manifest, sort_keys=True, separators=(",", ":")).encode() + b"\n"
    (out / "source-manifest.json").write_bytes(manifest_bytes)
    source_digest = hashlib.sha256(manifest_bytes).hexdigest()

    body = (
        f"R5.221 HANDOFF: CANON_INIT_RETURNED\nROM_SHA256={actual_rom_sha256 or no_dump.IDENTITY}\nSOURCE_SHA256={source_digest}\n"
    ).encode("ascii")
    (out / "expected-R5BOOT.TXT").write_bytes(body)
    (out / "witness-template.bin").write_bytes(body)
    witness_path = manifest["witness"]["path"]
    (out / "witness-path.inc").write_text(".asciz " + json.dumps(witness_path) + "\n")

    def run(tool: str, *argv: str | Path) -> str:
        exe_path = toolchain_admission["executables"][f"arm-none-eabi-{tool}"]["path"]
        cmd = [exe_path, *map(str, argv)]
        proc = subprocess.run(cmd, capture_output=True, text=True, cwd=out, env=env)
        commands.append({"argv": cmd, "returncode": proc.returncode})
        with (out / "build.log").open("a") as f:
            f.write(json.dumps(cmd) + "\n" + proc.stdout + proc.stderr + "\n")
        if proc.returncode:
            raise RuntimeError(f"command failed ({tool}); see {out / 'build.log'}")
        return proc.stdout

    defs = {k: v for k, v in manifest.items() if type(v) is int}
    defs["audio_once"] = 0
    defs["audio_dual"] = 0
    defs["observe_capture"] = 1
    defs["shutter_feedback"] = 0
    defs["crop_only"] = 1
    (out / "firmware.inc").write_text("".join(canon_names.equate("FW_" + k.upper(), v, linked) for k, v in defs.items()))

    witness = manifest["witness"]
    observer = manifest["observer"]
    sw = manifest["shutter_worker"]
    with (out / "firmware.inc").open("a") as f:
        if from_camera:
            f.write(no_dump.DEFINE + (firmware_tables.assembler_lines(manifest) if linked else ""))
        for name, value in witness["bindings"].items():
            f.write(canon_names.equate("WITNESS_" + name.upper(), value, linked))
        for prefix, section in (
            ("STATE_", witness["state_offsets"]),
            ("STAGE_", witness["stages"]),
            ("ATTEMPT_", witness["attempt_flags"]),
        ):
            for name, value in section.items():
                f.write(".equ " + prefix + name.upper() + ", " + str(value) + "\n")
        for name, value in {
            "BODY_LENGTH": len(body),
            "STATE_BYTES": 4 * len(witness["state_offsets"]),
            "CONTEXT_BASE": witness["context_base"],
            "MOUNT_ATTEMPT_LIMIT": witness["mount_attempt_limit"],
            "SLEEP_MS": witness["sleep_ms"],
        }.items():
            f.write(".equ WITNESS_" + name + ", " + str(value) + "\n")
        f.write(canon_names.equate("OBSERVER_PUBLIC_SLOT", observer["public_slot"], linked))

    (out / "observer-source.h").write_text(observer_source_header(observer, source_digest[:16]))
    (out / "observer-bindings.c").write_text(
        '#include "observer.h"\n'
        '#include "sound_boot.h"\n'
        '_Static_assert(sizeof(uintptr_t) == 4, "native target pointers are 32-bit");\n'
        '__attribute__((section(".resident_text")))\n'
        "unsigned observer_read_counter(unsigned *context_out, unsigned *value_out)\n"
        "{\n"
        "    uintptr_t ctx = 0;\n"
        "    unsigned ok = counter_read_slot((const volatile uintptr_t *)OBSERVER_COUNTER_CONTEXT_SLOT,\n"
        "                                    OBSERVER_COUNTER_FIELD_OFFSET, &ctx, value_out);\n"
        "    *context_out = (unsigned)ctx;\n"
        "    return ok;\n"
        "}\n"
        'const struct observer_api observer_api __attribute__((section(".resident_rodata"))) = {\n'
        + "".join(
            " (" + type_name + ")" + canon_names.spelled(observer[name]) + ",\n"
            for name, type_name in (
                ("register_slave", "observer_register_fn"),
                ("ack", "observer_ack_fn"),
                ("debug", "observer_debug_fn"),
            )
        )
        + " observer_read_counter,\n"
        + " sound_boot_report,\n"
        + "};\n"
    )

    (out / "sound-worker-source.h").write_text(shutter_worker_source_header(sw))
    (out / "sound-worker-bindings.c").write_text(
        '#include "observer.h"\n'
        '#include "sound_worker.h"\n'
        '#include "sound_boot.h"\n'
        '#include "sound-worker-source.h"\n'
        '_Static_assert(sizeof(uintptr_t) == 4, "native target pointers are 32-bit");\n'
        '_Static_assert(SOUND_WORKER_CFG_STACK_BYTES == SOUND_WORKER_STACK_BYTES, "stack_bytes mismatch");\n'
        '_Static_assert(SOUND_WORKER_CFG_PRIORITY == SOUND_WORKER_PRIORITY, "priority mismatch");\n'
        '_Static_assert(SOUND_WORKER_CFG_OPTIONS == SOUND_WORKER_OPTIONS, "options mismatch");\n'
        '_Static_assert(SOUND_WORKER_CFG_READINESS_LIMIT == SOUND_WORKER_READINESS_LIMIT, "readiness_limit mismatch");\n'
        '__attribute__((section(".resident_text")))\n'
        "void sound_boot_read_hw_context(unsigned *cpsr_out, unsigned *slot_100c_out, int *slot_102c_out)\n"
        "{\n"
        "    unsigned cpsr = 0u;\n"
        '    __asm__ volatile ("mrs %0, cpsr" : "=r"(cpsr));\n'
        "    *cpsr_out = cpsr;\n"
        "    *slot_100c_out = *(const volatile unsigned *)(uintptr_t)(SOUND_WORKER_CONTEXT_BASE + 12u);\n"
        "    *slot_102c_out = *(const volatile int *)(uintptr_t)(SOUND_WORKER_CONTEXT_BASE + 44u);\n"
        "}\n"
        'const struct sound_worker_api sound_worker_api __attribute__((section(".resident_rodata"))) = {\n'
        "    (sound_worker_create_fn)SOUND_WORKER_CREATE_TASK_ADDR,\n"
        "    (sound_worker_start_fn)SOUND_WORKER_START_TASK_ADDR,\n"
        "    (sound_worker_delete_fn)SOUND_WORKER_DELETE_TASK_ADDR,\n"
        "    observer_read_counter,\n"
        "    (sound_worker_play_shutter_fn)0,\n"
        "    (sound_worker_sleep_fn)SOUND_WORKER_SLEEP_MS_ADDR,\n"
        "};\n"
        'const struct sound_boot_api sound_boot_api __attribute__((section(".resident_rodata"))) = {\n'
        "    sound_boot_read_hw_context,\n"
        "    sound_worker_start,\n"
        "};\n"
    )

    if indicator_on:
        (out / "rec-tone-bindings.c").write_text(ri.bindings_source(indicator_facts, manifest["audio"]))
    elif screenshot_on:
        (out / "rec-tone-bindings.c").write_text(sc.tone_api_bindings(manifest["audio"]))
    if screenshot_on:
        (out / "capture-cue-bindings.c").write_text(sc.capture_cue_bindings(screenshot_facts))

    (out / "startup.bin").write_bytes(startup)
    if from_camera:
        (out / "startup-facts.inc").write_text(camera_facts(startup, None, None))
    linker = (XPAN_RESIDENT_DIR / "handoff.ld").read_text()
    (out / "handoff.ld").write_text(firmware_tables.link_script(linker, manifest))
    # With tables for other firmwares the sources keep the names of Canon's numbers, and the linker gets the numbers.
    names = [firmware_tables.write_numbers(out / "canon-names.ld", firmware_tables.home_numbers())] if linked else []
    for_c, for_assembler = (firmware_tables.FOR_C, firmware_tables.FOR_ASSEMBLER) if linked else ((), ())

    indicator_defines = [
        *([ri.DEFINE] if indicator_on else []), *([sc.DEFINE] if screenshot_on else []),
        *([shc.define(shutter_count)] if count_on else []),
        *([cr.DEFINE] if ratio_on else []),
        *mk.defines(marker_lines, marker_frame),
        *fc.defines(false_color),
        *fk.defines(false_color_key),
        *sco.defines(scopes),
        *vp.defines(video_menu),
        *qr.defines(quick_row),
        *sp.defines(scopes_fast_modes),
        *cd.defines(counted),
        *feature_contract.defines(hooks_to_check),
        *([] if crop else [CROP_OFF_DEFINE]),
    ]
    resident_modules, c_modules, asm_modules = _modules(crop)
    row_include = ["-I", out / "frame-row"] if crop else []
    objects: list[Path] = []
    c_sources: list[tuple[Path, str]] = [
        (XPAN_RESIDENT_DIR / "observer.c", "observer.o"),
        (out / "observer-bindings.c", "observer-bindings.o"),
        (XPAN_RESIDENT_DIR / "sound_worker.c", "sound_worker.o"),
        (R5_221_SRC_DIR / "sound_boot.c", "sound_boot.o"),
        (R5_221_SRC_DIR / "canon_start.c", "canon_start.o"),
        (XPAN_RESIDENT_DIR / "boot_mmu.c", "boot_mmu.o"),
        *((XPAN_SRC_DIR / f"{name}.c", f"{name}.o") for name in resident_modules),
        (out / "sound-worker-bindings.c", "sound-worker-bindings.o"),
        *([(no_dump.SOURCES[1], "startup_copy.o")] if from_camera else []),
        *(firmware_tables.C_SOURCES if linked else ()),
        *((XPAN_SRC_DIR / f"{name}.c", f"{name}.o") for name in c_modules),
        *([(XPAN_ROW_DIR / "frame_row.c", "frame-row.o")] if crop else []),
    ]
    option_modules = [*(ri.C_MODULES if indicator_on else ()), *(sc.C_MODULES if screenshot_on else ()),
                      *(shc.C_MODULES if count_on else ()), *(cr.C_MODULES if ratio_on else ()),
                      *(mk.C_MODULES if markers_on else ()),
                      *(fc.C_MODULES if colors_on else ()),
                      *(fk.C_MODULES if key_on else ()),
                      *(sco.c_modules(page_on) if scopes_on else ()),
                      *(qr.C_MODULES if row_on else ()),
                      *(sp.C_MODULES if fast_on else ()), *cd.c_modules(counted)]
    video_include = ["-I", VIDEO_SRC_DIR, "-I", VIDEO_INC_DIR] if any((VIDEO_SRC_DIR / f"{name}.c").is_file() for name in option_modules) else []
    c_sources += [(_option_source(f"{name}.c"), f"{name}.o") for name in dict.fromkeys(option_modules)]
    if indicator_on or screenshot_on:
        c_sources.append((out / "rec-tone-bindings.c", "rec-tone-bindings.o"))
    if screenshot_on:
        c_sources.append((out / "capture-cue-bindings.c", "capture-cue-bindings.o"))
    def compile_c(source_file: Path, object_path: Path, first_includes: tuple[Path, ...] = ()) -> None:
        run(
            "gcc", "-c", *for_c, "-std=c11", "-Os", "-DR5_CROP_ONLY=1", *indicator_defines, "-mgeneral-regs-only",
            "-DOBS_FIRMWARE",
            "-mcpu=cortex-a9", "-mthumb", "-mno-unaligned-access", "-ffreestanding", "-fno-builtin",
            "-fno-unwind-tables", "-fno-asynchronous-unwind-tables", "-fno-stack-protector", "-fno-common",
            "-fstack-usage", "-Wall", "-Wextra", "-Werror", "-DOBSERVER_FIRMWARE",
            *(arg for include in first_includes for arg in ("-I", include)),
            "-I", out, *row_include, "-I", XPAN_RESIDENT_DIR, "-I", R5_221_SRC_DIR, "-I", XPAN_SRC_DIR, *video_include,
            source_file, "-o", object_path,
        )

    for source_file, object_name in c_sources:
        compile_c(source_file, out / object_name)
        objects.append(out / object_name)
    if from_camera and crop:
        # The compiler sees 0 where the camera will put Canon's numbers. It must not have worked a 0 into the code: the same
        # sources with other values in those places have to give the same objects, but for the table itself.
        check_profile = _row_check_profile(row_profile)
        frame_row_profile.write_generated(out / ROW_CHECK_DIR / "frame-row", check_profile)
        own_table, check_table = frame_row_profile.case_bytes(row_profile), frame_row_profile.case_bytes(check_profile)
        by_object = {object_name: source_file for source_file, object_name in c_sources}
        for object_name in row_objects:
            check_object = out / ROW_CHECK_DIR / object_name
            compile_c(by_object[object_name], check_object, (out / ROW_CHECK_DIR, out / ROW_CHECK_DIR / "frame-row"))
            found = check_object.read_bytes()
            if found.count(check_table) != 1 or found.replace(check_table, own_table) != (out / object_name).read_bytes():
                raise ValueError(f"{object_name} depends on Canon's framing numbers, which this build does not have")

    for source_name, object_name in (
        *asm_modules, *(ri.ASM_MODULES if indicator_on else ()), *(sc.ASM_MODULES if screenshot_on else ()),
        *(shc.ASM_MODULES if count_on and not crop else ()), *(cr.ASM_MODULES if ratio_on else ()),
        *(mk.ASM_MODULES if markers_on else ()),
        *(sco.ASM_MODULES if scopes_on else ()),
        *(qr.asm_modules(screenshot_on) if row_on else ()),
    ):
        run(
            "gcc", "-c", *for_assembler, "-x", "assembler-with-cpp", "-DR5_CROP_ONLY=1", *indicator_defines, "-mcpu=cortex-a9",
            "-marm",
            "-ffreestanding", "-nostdlib",
            "-I", out, "-I", XPAN_RESIDENT_DIR, "-I", R5_221_SRC_DIR, "-I", XPAN_SRC_DIR, *video_include,
            _option_source(source_name), "-o", out / object_name,
        )
        objects.append(out / object_name)

    def compile_link() -> dict[str, int]:
        run(
            "gcc", "-c", *for_assembler, "-x", "assembler-with-cpp", "-DR5_CROP_ONLY=1", *indicator_defines, "-mcpu=cortex-a9",
            "-marm", "-ffreestanding", "-nostdlib", "-Wa,--fatal-warnings",
            "-I", out, "-I", XPAN_RESIDENT_DIR, "-I", R5_221_SRC_DIR, "-I", XPAN_SRC_DIR, *video_include,
            XPAN_RESIDENT_DIR / "handoff.S", "-o", out / "handoff.o",
        )
        run(
            "gcc", "-c", "-x", "assembler-with-cpp", "-mcpu=cortex-a9", "-marm", "-ffreestanding", "-nostdlib",
            R5_221_SRC_DIR / "footer.S", "-o", out / "footer.o",
        )
        run(
            "ld", "--no-undefined", "--no-warn-rwx-segments",
            "-T", out / "handoff.ld", "-Map=" + str(out / "handoff.map"),
            "-o", out / "handoff.elf", out / "handoff.o", *objects, out / "footer.o", *names,
        )
        txt = run("nm", "-n", out / "handoff.elf")
        return {name: int(addr, 16) for addr, _kind, name in (line.split() for line in txt.splitlines() if len(line.split()) == 3)}

    symbols = compile_link()
    layout = validate_layout(symbols, manifest=manifest)
    write_buffer = validate_write_buffer(
        symbols["witness_body"], len(body), symbols["_resident_start"], symbols["_resident_data_end"]
    )
    patched = patch_startup(startup, symbols["copied_startup"], symbols, manifest=manifest)
    (out / "startup.bin").write_bytes(patched)
    if from_camera:
        no_dump.check_linked(symbols, manifest)
        row_tables = sorted(
            int(row.split()[0], 16) for row in run("nm", out / "handoff.elf").splitlines()
            if row.split()[-1:] == ["xpan_frame_row_cases"]
        ) if crop else []
        if len(row_tables) != len(row_objects):
            raise ValueError("another number of framing tables is linked than objects hold one")
        (out / "startup-facts.inc").write_text(camera_facts(patched, symbols, row_tables))

    final = compile_link()
    if final != symbols:
        raise ValueError("layout changed after startup patching")

    undefined = run("nm", "-u", out / "handoff.elf").strip()
    relocs = run("readelf", "-rW", out / "handoff.elf")
    disasm = run("objdump", "-d", out / "handoff.elf")
    if undefined or re.search(r"\bR_ARM_", relocs):
        raise ValueError("unresolved symbols/relocations")

    (out / "symbols.json").write_text(json.dumps(symbols, indent=2) + "\n")
    (out / "disassembly.txt").write_text(disasm)
    (out / "relocations.txt").write_text(relocs)

    run("objcopy", "-O", "binary", out / "handoff.elf", out / "handoff.unfinalized")
    raw = (out / "handoff.unfinalized").read_bytes()
    if raw[:4] != bytes.fromhex("00bf01e0") or raw[7] != 0xEA:
        raise ValueError("dual entry prefix")

    startup_disasm = run(
        "objdump", "-D", "-b", "binary", "-m", "arm", "-M", "force-thumb",
        "--adjust-vma=" + hex(symbols["copied_startup"]), out / "startup.bin",
    )
    (out / "startup-disassembly.txt").write_text(startup_disasm)

    for patch in manifest["patches"]:
        addr = symbols["copied_startup"] + patch["offset"]
        target = symbols[patch["symbol"]] & ~1
        line = next((l for l in startup_disasm.splitlines() if l.strip().startswith(f"{addr:x}:")), "")
        if not re.search(r"\b(?:0x)?" + f"{target:x}" + r"\b", line):
            raise ValueError("patch disassembly differs: " + line)

    try:
        current_inputs = fingerprint()
    except OSError as exc:
        raise ValueError("build inputs changed") from exc
    if current_inputs != inputs:
        raise ValueError("build inputs changed")
    if not from_camera and hash_regular_file(rom_resolved, exact_bytes=rom_provenance["bytes"]) != actual_rom_sha256:
        raise ValueError("selected ROM changed during build")

    data = finalize_image(raw)
    facts = inspect_image(data)
    if from_camera:
        # Every place that the camera fills is empty in the file, and around them stands what R Mod wrote itself.
        in_file = lambda address: symbols["_resident_load_offset"] + address - symbols["_resident_start"]
        camera_pieces = _camera_pieces(symbols, row_tables, crop, manifest, xpan_contract)
        for piece in camera_pieces:
            if not symbols["_resident_start"] <= piece.to <= symbols["_resident_data_end"] - piece.size:
                raise ValueError("a place for Canon's bytes lies outside the resident part")
            if any(data[in_file(piece.to) : in_file(piece.to) + piece.size]):
                raise ValueError(f"the place for Canon's bytes at {hex(piece.to)} is not empty in the image")
        rom_provenance = {
            **rom_provenance, "camera_copied_pieces": len(camera_pieces),
            "camera_copied_bytes": sum(piece.size for piece in camera_pieces),
        }
        if crop:
            at = in_file(symbols["menu_vector"])
            if data[at : at + len(vector_bytes)] != vector_bytes:
                raise ValueError("linked menu vector differs from R Mod's own part")
            own_table = frame_row_profile.case_bytes(row_profile)
            if any(data[in_file(t) : in_file(t) + len(own_table)] != own_table for t in row_tables):
                raise ValueError("a linked framing table differs from R Mod's own part")

    for forbidden_sym in FORBIDDEN_AUDIO_SYMBOLS:
        if forbidden_sym in symbols:
            raise ValueError(f"forbidden audio symbol retained in xpan-crop build: {forbidden_sym}")
    if not crop:
        retained = [n for n in crop_symbols() if n in symbols]
        if retained:
            raise ValueError("XPan crop retained in a build without it: " + ", ".join(retained))
    if indicator_on:
        indicator_record = ri.verify_linked(
            data,
            symbols,
            indicator_facts,
            manifest["audio"],
            minimum_user_left=manifest["minimum_user_left"],
            remaining_user_bytes=layout["remaining_user_bytes"],
        )
    else:
        indicator_record = None
        shared = set(sc.SHARED_SYMBOLS) if screenshot_on else set()
        retained = [n for n in ri.ALL_SYMBOLS if n in symbols and n not in shared]
        if retained:
            raise ValueError("record indicator retained without opt-in: " + ", ".join(retained))
    sizes = {
        row.split()[3]: int(row.split()[1], 16)
        for row in run("nm", "-S", "--defined-only", out / "handoff.elf").splitlines()
        if len(row.split()) == 4
    } if screenshot_on or count_on or markers_on or colors_on or scopes_on else {}
    if screenshot_on:
        screenshot_record = sc.verify_linked(
            data,
            symbols,
            sizes,
            screenshot_facts,
            feature["hooks"],
            indicator=indicator_on,
            minimum_user_left=manifest["minimum_user_left"],
            remaining_user_bytes=layout["remaining_user_bytes"],
        )
    else:
        screenshot_record = None
        retained = [n for n in sc.SYMBOLS if n in symbols]
        if retained:
            raise ValueError("screenshot retained without opt-in: " + ", ".join(retained))
    if count_on:
        shc.check_object(
            run("nm", "-u", out / "shutter_count.o"), run("objdump", "-d", out / "shutter_count.o"),
            screenshot=screenshot_on,
        )
        count_record = shc.verify_linked(
            data,
            symbols,
            sizes,
            count_facts,
            feature["hooks"],
            crop=crop,
            menu=page_on,
            minimum_user_left=manifest["minimum_user_left"],
            remaining_user_bytes=layout["remaining_user_bytes"],
        )
    else:
        count_record = None
        retained = [n for n in (*shc.SYMBOLS, *shc.HOOK_SYMBOLS) if n in symbols]
        if retained:
            raise ValueError("shutter count retained without opt-in: " + ", ".join(retained))
    if ratio_on:
        ratio_record = cr.verify_linked(
            data,
            symbols,
            ratio_facts,
            feature["hooks"],
            minimum_user_left=manifest["minimum_user_left"],
            remaining_user_bytes=layout["remaining_user_bytes"],
        )
    else:
        ratio_record = None
        retained = [n for n in cr.SYMBOLS if n in symbols]
        if retained:
            raise ValueError("crop ratio retained without opt-in: " + ", ".join(retained))
    if markers_on:
        for name in mk.C_MODULES:
            mk.check_object(name, run("nm", "-u", out / f"{name}.o"), run("objdump", "-d", out / f"{name}.o"), menu=scopes_on, page=page_on)
            mk.check_stack(name, (out / f"{name}.su").read_text())
        marker_record = mk.verify_linked(
            data,
            symbols,
            sizes,
            marker_facts,
            feature["hooks"],
            minimum_user_left=manifest["minimum_user_left"],
            remaining_user_bytes=layout["remaining_user_bytes"],
        )
    else:
        marker_record = None
        retained = [n for n in mk.SYMBOLS if n in symbols]
        if retained:
            raise ValueError("markers retained without opt-in: " + ", ".join(retained))
    if colors_on:
        for name in fc.C_MODULES:
            fc.check_object(name, run("nm", "-u", out / f"{name}.o"), run("objdump", "-d", out / f"{name}.o"), page=page_on)
        color_record = fc.verify_linked(
            data,
            symbols,
            sizes,
            color_facts,
            minimum_user_left=manifest["minimum_user_left"],
            remaining_user_bytes=layout["remaining_user_bytes"],
        )
    else:
        color_record = None
        retained = [n for n in fc.SYMBOLS if n in symbols]
        if retained:
            raise ValueError("false color retained without opt-in: " + ", ".join(retained))
    if key_on:
        for name in fk.C_MODULES:
            fk.check_object(name, run("nm", "-u", out / f"{name}.o"), run("objdump", "-d", out / f"{name}.o"), page=page_on)
        key_record = fk.verify_linked(
            data,
            symbols,
            sizes,
            key_facts,
            page=page_on,
            row=row_on,
            markers=markers_on,
            minimum_user_left=manifest["minimum_user_left"],
            remaining_user_bytes=layout["remaining_user_bytes"],
        )
    else:
        key_record = None
        retained = [n for n in (fk.OWN_SYMBOLS if page_on else fk.SYMBOLS) if n in symbols]
        if retained:
            raise ValueError("colour key retained without opt-in: " + ", ".join(retained))
    if scopes_on:
        for name in sco.c_modules(page_on):
            sco.check_object(name, run("nm", "-u", out / f"{name}.o"), run("objdump", "-d", out / f"{name}.o"),
                             screenshot=screenshot_on, page=page_on, row=row_on, processor=bool(counted),
                             playback="playback_scopes" in counted, markers=markers_on, fast=fast_on)
        scope_record = sco.verify_linked(
            data,
            symbols,
            sizes,
            scope_facts,
            hooks_to_check,
            page=page_on,
            row=row_on,
            minimum_user_left=manifest["minimum_user_left"],
            remaining_user_bytes=layout["remaining_user_bytes"],
        )
        scope_record["display_task_stack_bytes"] = sco.check_stack(
            {name: (out / f"{name}.su").read_text() for name in (*sco.c_modules(page_on), *(sp.C_MODULES if fast_on else ()), "root_native")})
    else:
        scope_record = None
        retained = [n for n in sco.SYMBOLS if n in symbols]
        if retained:
            raise ValueError("scopes retained without opt-in: " + ", ".join(retained))
    if page_on:
        page_record = vp.verify_linked(
            data,
            symbols,
            sizes,
            page_facts,
            row=row_on,
            colors=colors_on,
            markers=markers_on,
            minimum_user_left=manifest["minimum_user_left"],
            remaining_user_bytes=layout["remaining_user_bytes"],
        )
    else:
        page_record = None
        retained = [n for n in vp.SYMBOLS if n in symbols]
        if retained:
            raise ValueError("video menu retained without opt-in: " + ", ".join(retained))
    if row_on:
        for name in qr.C_MODULES:
            qr.check_object(name, run("nm", "-u", out / f"{name}.o"), run("objdump", "-d", out / f"{name}.o"),
                            cd.quick_row_imports(name, counted) | qr.marker_imports(name, markers_on))
        row_record = qr.verify_linked(
            data,
            symbols,
            sizes,
            row_facts,
            screenshot=screenshot_on,
            minimum_user_left=manifest["minimum_user_left"],
            remaining_user_bytes=layout["remaining_user_bytes"],
            more_buttons=cd.buttons(counted),
        )
    else:
        row_record = None
        retained = [n for n in qr.SYMBOLS if n in symbols]
        if retained:
            raise ValueError("quick row retained without opt-in: " + ", ".join(retained))
    if fast_on:
        for name in sp.C_MODULES:
            sp.check_object(name, run("nm", "-u", out / f"{name}.o"), run("objdump", "-d", out / f"{name}.o"))
        fast_record = sp.verify_linked(
            data,
            symbols,
            sizes,
            fast_facts,
            minimum_user_left=manifest["minimum_user_left"],
            remaining_user_bytes=layout["remaining_user_bytes"],
        )
    else:
        fast_record = None
        retained = [n for n in sp.SYMBOLS if n in symbols]
        if retained:
            raise ValueError("diagrams of the fast modes retained without opt-in: " + ", ".join(retained))
    if counted:
        for name in cd.c_modules(counted):
            cd.check_object(name, run("nm", "-u", out / f"{name}.o"), run("objdump", "-d", out / f"{name}.o"), counted)
        counted_records = cd.verify_linked(
            data,
            symbols,
            sizes,
            counted,
            minimum_user_left=manifest["minimum_user_left"],
            remaining_user_bytes=layout["remaining_user_bytes"],
        )
    else:
        counted_records = {}
        retained = [n for n in cd.SYMBOLS if n in symbols]
        if retained:
            raise ValueError("counted diagrams retained without opt-in: " + ", ".join(retained))

    loc = lambda name: symbols["_resident_load_offset"] + symbols[name] - symbols["_resident_start"]
    props_expected = struct.pack(f"<{len(observer['properties'])}I", *observer["properties"])
    obs_api_expected = struct.pack(
        "<5I",
        observer["register_slave"],
        observer["ack"],
        observer["debug"],
        symbols["observer_read_counter"] | 1,
        symbols["sound_boot_report"] | 1,
    )
    if data[loc("properties") : loc("properties") + len(props_expected)] != props_expected:
        raise ValueError("linked observer property list mismatch")
    if data[loc("observer_api") : loc("observer_api") + len(obs_api_expected)] != obs_api_expected:
        raise ValueError("linked observer API table mismatch")

    sw_api_expected = struct.pack(
        "<6I",
        sw["create_task"],
        sw["start_task"],
        sw["delete_task"],
        symbols["observer_read_counter"] | 1,
        0,
        sw["sleep_ms"],
    )
    sb_api_expected = struct.pack(
        "<2I",
        symbols["sound_boot_read_hw_context"] | 1,
        symbols["sound_worker_start"] | 1,
    )
    if data[loc("sound_worker_api") : loc("sound_worker_api") + len(sw_api_expected)] != sw_api_expected:
        raise ValueError("linked sound_worker API table mismatch")
    if data[loc("sound_boot_api") : loc("sound_boot_api") + len(sb_api_expected)] != sb_api_expected:
        raise ValueError("linked sound_boot API table mismatch")

    for sym in (
        "sound_worker_start",
        "sound_worker_entry",
        "sound_worker_poll_once",
        "sound_worker_set_enabled",
        "sound_worker_is_enabled",
        "sound_worker_api",
        "sound_boot_record_boot_return",
        "sound_boot_record_startup_outcome",
        "sound_boot_context_is_ready",
        "sound_boot_start_worker",
        "sound_boot_report",
        "sound_boot_read_hw_context",
        "sound_boot_api",
        "sound_boot_state",
        *((*REVIEW_FIX_SYMBOLS, *PREVIEW_FIX_SYMBOLS) if crop else ()),
    ):
        if not symbols["_resident_start"] <= symbols[sym] < symbols["_resident_data_end"]:
            raise ValueError(f"{sym} outside resident initialized section")
    if not symbols["_bss_start"] <= symbols["sound_worker_state"] < symbols["_private_stack_top"]:
        raise ValueError("sound_worker_state outside resident BSS")

    if linked:
        offsets = tuple((p.to - symbols["copied_startup"]) & 0xFFFFFFFF for p in camera_pieces)
        firmware_tables.check_numbers(commands, out, manifest, feature["hooks"], offsets)
        data = firmware_tables.attach(run, out, [out / "handoff.o", *objects, out / "footer.o"], linker, raw, symbols, choice,
                                      manifest, feature["hooks"], feature["capacity"])
        facts = inspect_image(data)
    autoexec_path = out / "autoexec.bin"
    autoexec_path.write_bytes(data)

    caller_input_hashes = {
        "rom": None if from_camera else {
            "caller_input_path": rom_caller_path,
            "resolved_path": str(rom_resolved),
            "bytes": rom_provenance["bytes"],
            "sha256": actual_rom_sha256,
            "word_sum": rom_provenance["word_sum"],
            "admission_mode": rom_provenance["admission_mode"],
        },
        "toolchain": {
            "caller_input_path": toolchain_admission["caller_input_path"],
            "resolved_path": toolchain_admission["resolved_path"],
            "target": toolchain_admission["target"],
            "gcc_version": toolchain_admission["gcc_version"],
            "executables": {k: v["sha256"] for k, v in toolchain_admission["executables"].items()},
        },
    }

    shutter_feedback_record = {
        "bindings": {k: sw[k] for k in ("create_task", "start_task", "delete_task", "sleep_ms")},
        "stack_bytes": sw["stack_bytes"],
        "priority": sw["priority"],
        "options": sw["options"],
        "readiness_limit": sw["readiness_limit"],
        "context_base": sw["context_base"],
        "fio_skipped": True,
        "sound_worker_api_pointers": {
            "create_task": sw["create_task"],
            "start_task": sw["start_task"],
            "delete_task": sw["delete_task"],
            "read_counter": symbols["observer_read_counter"] | 1,
            "play_shutter": 0,
            "sleep_ms": sw["sleep_ms"],
        },
        "sound_boot_api_pointers": {
            "read_context": symbols["sound_boot_read_hw_context"] | 1,
            "start_worker": symbols["sound_worker_start"] | 1,
        },
        "worker_rows": ["worker_boot", "worker_task", "worker_playback", "worker_baseline", "worker_counters"],
    }

    record = {
        "profile": profile,
        "build_profile": "xpan-crop" if crop else "extras",
        "target": target_contract["target"],
        "firmware": choice.record(),
        "output_image": str(autoexec_path),
        "caller_input_hashes": caller_input_hashes,
        "rom_admission": rom_provenance,
        "audio": None,
        "shutter_audio": None,
        "record_indicator": indicator_record,
        "screenshot": screenshot_record,
        "shutter_count": count_record,
        "crop_ratio": ratio_record,
        "markers": marker_record,
        "false_color": color_record,
        "false_color_key": key_record,
        "scopes": scope_record,
        "video_menu": page_record,
        "quick_row": row_record,
        "scopes_fast_modes": fast_record,
        **{option: counted_records.get(option) for option in cd.FLAGS},
        "shutter_feedback": shutter_feedback_record,
        "configuration": configuration,
        "host_build_ok": True,
        "runtime_executed": False,
        "camera_or_card_actions": False,
        "deployment": deployment(),
        "reservation": layout,
        "format": facts,
        "undefined_symbols": False,
        "retained_relocations": False,
        "dual_entry_valid": True,
        "roundtrip_patch_check": True,
        "inputs": {manifest_input_key(k): v for k, v in inputs.items()},
        "toolchain_admission": toolchain_admission,
        "commands": commands,
        "output": str(out),
        "witness": {
            **witness,
            "expected_sha256": hashlib.sha256(body).hexdigest(),
            "source_manifest_sha256": source_digest,
            "expected_bytes": len(body),
            "path": witness_path,
            "fio_skipped": True,
            "write_buffer": write_buffer,
            "stack_policy": "Retain Canon init-task stack for scheduling calls; private stack only during early CamIF",
        },
        "observer": {
            **observer,
            "capture_trigger": False,
            "initial_notifications": "retained without classification",
            "observed_payload_scope": "first_u32_when_len_ge_4",
            "source_id": source_digest[:16],
            "native_execution_verified": False,
            "limitations": [
                "Canonical registration can assert on request OOM",
                "Stock logging/ACK internals have no proven nonblocking bound",
                "8-byte MechaCounter second word is outside FIRST_U32 prefix",
                _worker_limitation(indicator_on, screenshot_on, count_on, crop, ratio_on, markers_on, colors_on, key_on, scopes_on, page_on, row_on, fast_on,
                                   counted),
            ],
        },
    }
    (out / "build.json").write_text(json.dumps(record, indent=2) + "\n")
    return record
