# Video tools: the files

This page says what each file of the video tools is for, which of them work on the hardware of the camera, and which header may be included where. What the tools do and how they are built and used stands in the [usage page](../../../../docs/usage.md#extras-without-xpan---profile-extras), the addresses in the [address list](../../../../docs/addresses.md).

| Chapter | What you find there |
| --- | --- |
| [1. Folders of the module](#1-folders-of-the-module) | What stands in which folder |
| [2. Files that work on Canon's hardware](#2-files-that-work-on-canons-hardware) | The drivers, where a port or the search for a dangerous fault begins |
| [3. Files that do not work on hardware](#3-files-that-do-not-work-on-hardware) | All other code files, by tool, and the two kinds of them |
| [Framing lines](#framing-lines) | Lines that help to frame |
| [False color and its key](#false-color-and-its-key) | Colors that show the exposure, and what they mean |
| [Dialog over the live picture](#dialog-over-the-live-picture) | Fields and words that Canon's window system draws |
| [4. Headers of the border, in inc](#4-headers-of-the-border-in-inc) | What other code may use, and what is Canon's |
| [5. Headers of the code, in src](#5-headers-of-the-code-in-src) | What only the video tools use themselves |

## 1. Folders of the module

Everything of the video tools stands in `src/experimental/video_tools`:

| Folder | What is in it |
| --- | --- |
| `src` | the code that runs in the camera, with the headers that only this code uses |
| `inc` | the border to the outside, headers only: what R Mod calls here, and what is called of Canon's |
| `tools` | the build side of each option: it admits the choice, names the hooks and guard pages, and checks what each compiled file takes from the rest of the image |
| `tests` | the [unit tests](../tests/README.md) of the C files; the tests of the build side are in `tests` at the top of the repository |
| `docs` | this page |

## 2. Files that work on Canon's hardware

**A file whose name ends in `_driver` works on Canon's hardware.** It calls Canon's functions for a hardware unit, or reads its registers. No other file does that. So a port to another camera, or a fault that could harm the live view, begins there.

| File | What it is for | Works with |
| --- | --- | --- |
| `level_ranges_driver.c` | reads and writes the ranges of the level unit of a display, the unit of Canon's zebra | **Canon's hardware** |

## 3. Files that do not work on hardware

They are of two kinds, and the first sentence of each file says which:

- **Canon's functions and memory:** uses Canon's windows, menus, files and events, and reads what the camera is set to.
- **Only calculation:** numbers in, numbers out. These files run on a computer without a fake camera.

### Framing lines

| File | What it is for | Works with |
| --- | --- | --- |
| `markers.c` | finds the live picture on the display and gives the framing lines to Canon's task that draws the AF frames | Canon's functions and memory |
| `markers_plan.c` | where the framing lines go | only calculation |
| `markers_hook.S` | hook in that task of Canon's, behind the AF frames | Canon's functions and memory |

### False color and its key

| File | What it is for | Works with |
| --- | --- | --- |
| `false_color.c` | looks what the camera shows and decides when the colors are there | Canon's functions and memory |
| `false_color_levels.c` | which brightness gets which color, for each curve | only calculation |
| `false_color_key.c` | the key to the colors: what it shows, and its colors in Canon's table | Canon's functions and memory |

### Dialog over the live picture

| File | What it is for | Works with |
| --- | --- | --- |
| `live_dialog.c` | makes and removes a dialog of R Mod's over the live picture | Canon's functions and memory |
| `live_dialog_items.c` | fields and words in the form of Canon's dialogs | Canon's functions and memory |
| `live_table.c` | the table in which Canon finds a dialog | Canon's functions and memory |

## 4. Headers of the border, in inc

Two rules, which `tests/test_video_tools_layout.py` checks: other code of R Mod includes only `video_tools.h`, and what is Canon's is declared only here. The table `struct NAME_api` with the functions that a part calls stands in `NAME_canon.h`, with the types that these functions need. So a unit test can put its own functions in the place of Canon's, and a port to another camera sees here what it has to find. In assembly code the hooks use Canon's names themselves, and `xpan/combo_observe_hook.S` calls `quick_touch_take`, which `video_tools.h` declares.

| Header | What it holds | Who may include it |
| --- | --- | --- |
| `video_tools.h` | the functions that R Mod calls in the video tools: the steps of the worker, and where the hooks lead | all code of R Mod, and `src` |
| `false_color_canon.h` | Canon's functions for the level unit of a display | `src` and the tests |
| `live_dialog_canon.h` | Canon's functions for a dialog, and its timers | `src` and the tests |
| `markers_canon.h` | memory for the framing lines | `src` and the tests |

## 5. Headers of the code, in src

| Header | What it holds | Who may include it |
| --- | --- | --- |
| `false_color.h` | false color: levels, and when the colors are there | `src` and the tests |
| `false_color_key.h` | the key to the colors | `src` and the tests |
| `level_ranges_driver.h` | what the driver of the level unit can do | `src` and the tests |
| `live_dialog.h` | a dialog of R Mod's: its items, its requests, and Canon's table of dialogs | `src` and the tests |
| `markers.h` | framing lines: calculation, and the list for Canon's task | `src` and the tests |
| `this_core.h` | for two drivers: which core of the processor this is, and its interrupts off for one call | `src` and the tests |
