# Video tools: the files

This page says what each file of the video tools is for, which of them work on the hardware of the camera, and which header may be included where. The [front page](../README.md) introduces the module, and the [architecture](architecture.md) shows how the files work together. What the tools do and how they are built and used stands in the [usage page](../../../../docs/usage.md#extras-without-xpan---profile-extras), the addresses in the [address list](../../../../docs/addresses.md).

| Chapter | What you find there |
| --- | --- |
| [1. Folders of the module](#1-folders-of-the-module) | What stands in which folder |
| [2. Files that work on Canon's hardware](#2-files-that-work-on-canons-hardware) | The drivers, where a port or the search for a dangerous fault begins |
| [3. Files that do not work on hardware](#3-files-that-do-not-work-on-hardware) | All other code files, by tool, and the two kinds of them |
| [Framing lines](#framing-lines) | Lines that help to frame |
| [False color and its key](#false-color-and-its-key) | Colors that show the exposure, and what they mean |
| [Dialog over the live picture](#dialog-over-the-live-picture) | Fields and words that Canon's window system draws |
| [Waveform, RGB parade and vectorscope](#waveform-rgb-parade-and-vectorscope) | From the open waveform unit to the diagram on the screen |
| [Diagrams in 8K MP4 and fast 4K](#diagrams-in-8k-mp4-and-fast-4k) | The same diagrams where the live view leaves the waveform unit out |
| [Entries, pages and settings in Canon's menu](#entries-pages-and-settings-in-canons-menu) | What is chosen in the camera, and its files on the card |
| [Quick row](#quick-row) | Buttons over the live picture |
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
| `docs` | the user guide in [English](user-guide.md), [Simplified Chinese](user-guide.zh_CN.md), [Spanish](user-guide.es.md), [German](user-guide.de.md) and [French](user-guide.fr.md), its [pictures](pictures/README.md), the [architecture](architecture.md) with what the video tools use of the camera, the [test results](tested.md) and this page |

## 2. Files that work on Canon's hardware

**A file whose name ends in `_driver` works on Canon's hardware.** It calls Canon's functions for a hardware unit, or reads its registers. No other file does that. So a port to another camera, or a fault that could harm the live view, begins there.

| File | What it is for | Works with |
| --- | --- | --- |
| `level_ranges_driver.c` | reads and writes the ranges of the level unit of a display, the unit of Canon's zebra | **Canon's hardware** |
| `waveform_open_driver.c` | may Canon open the waveform unit with the live view | **Canon's hardware** |
| `memory_right_driver.c` | lets the waveform unit write into memory, while a diagram is chosen | **Canon's hardware** |
| `waveform_driver.c` | runs the open waveform unit: settings, memory for the next diagram, stop | **Canon's hardware** |
| `waveform_layer_driver.c` | shows and hides the layer of the display with the diagram | **Canon's hardware** |
| `single_pass_door_driver.c` | single small live pictures in 8K MP4 and fast 4K: every call of Canon's functions for them, the short pieces with the interrupts off, who is told of an end | **Canon's hardware** |
| `single_pass_read_driver.c` | the same: reads all words that say whether Canon needs a part | **Canon's hardware** |
| `single_pass_units_driver.c` | the same: opens, sets, stops and closes reader, port and the four units | **Canon's hardware** |
| `picture_lines_driver.c` | brings one line of a picture into the memory of the processor, with Canon's copy unit | **Canon's hardware** |

## 3. Files that do not work on hardware

They are of two kinds, and the first sentence of each file says which:

- **Canon's functions and memory:** uses Canon's windows, menus, files and events, and reads what the camera is set to.
- **Only calculation:** numbers in, numbers out. These files run on a computer without a fake camera.

### Framing lines

| File | What it is for | Works with |
| --- | --- | --- |
| `markers.c` | finds the picture, checks the palettes and gives lines and filled rectangles to Canon's task that draws the AF frames | Canon's functions and memory |
| `markers_choices.c` | the choices of the menu, or the start values of the build | only calculation |
| `markers_plan.c` | the start values, limits of the choices and places of all lines and masks | only calculation |
| `markers_hook.S` | hands the list to that task before it draws the AF frames | Canon's functions and memory |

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

### Waveform, RGB parade and vectorscope

| File | What it is for | Works with |
| --- | --- | --- |
| `scopes.c` | from the open unit to the diagram on the screen, and back after a fault | Canon's functions and memory |
| `scopes_view.c` | may the unit be open, is the plain live picture on a display, and at which levels Canon's zebra begins | Canon's functions and memory |
| `scopes_plan.c` | the words for the waveform unit and the layer, for each diagram | only calculation |
| `scopes_look.c` | size, place, opacity, spot and range of levels as chosen in the menu | only calculation |
| `scopes_marks.c` | the square in the live picture around the spot, and the line for Select Line | Canon's functions and memory |
| `scopes_lines.c` | the lines, boxes and letters in a finished diagram | only calculation |
| `memory_right_hook.S` | hook in Canon's code that loads the lists of memory users: Canon gets the list that the driver names | Canon's functions and memory |
| `scopes_trace.c` | Attack and Persistence, in a finished diagram | only calculation |
| `waveform_open_hook.S` | hook in Canon's display task that asks this and gives Canon the answer | Canon's functions and memory |
| `video_line.c` | a number set digit by digit; the line of the picture as a part of its height | only calculation |

### Diagrams in 8K MP4 and fast 4K

Only in an image with `--scopes-fast-modes`. `scopes.c` shows the result as every other diagram.

| File | What it is for | Works with |
| --- | --- | --- |
| `single_pass_diagram.c` | when a small live picture is counted, how fine, and when to pause | Canon's functions and memory |
| `single_pass_run.c` | the course of one count, from the borrowed memory to the way back | Canon's functions and memory |
| `single_pass_machine.c` | what comes next during a count, and what has to be given back | only calculation |
| `single_pass_look.c` | may a picture be counted now, or does Canon need a part | only calculation |
| `single_pass_plan.c` | the numbers for the units, from what is wanted | only calculation |
| `single_pass_area.c` | the memory that Canon lends for a count, with its borders | Canon's functions and memory |
| `single_pass_fetch.c` | one piece out of that memory, and whether it has arrived | Canon's functions and memory |
| `single_pass_map.c` | a count of a small picture as a diagram of the usual size | only calculation |
| `single_pass_marks.c` | the red trace of a spot, and the trace of one line, in a small picture | only calculation |

### Entries, pages and settings in Canon's menu

| File | What it is for | Works with |
| --- | --- | --- |
| `video_menu.c` | the two entries of Canon's Setup menu, without the pages | Canon's functions and memory |
| `video_menu_hook.S` | hooks for the names and the start of entries in Canon's menu | Canon's functions and memory |
| `video_choice.c` | what was chosen with these entries, and its file on the card with a copy | Canon's functions and memory |
| `video_file.inc` | reads and writes that file, with Canon's file functions. For its own 512 bytes it also asks Canon to empty the cache and to lend them to the card's hardware, as every file does that R Mod writes; that belongs to the file, so it is no driver | Canon's functions and memory |
| `video_page.c` | the pages in Canon's menu | Canon's functions and memory |
| `video_page_form.c` | the descriptions of these pages, from forms that are copied in the camera | Canon's functions and memory |
| `video_number_page.c` | the page for a number, a line of the picture or a size of a framing line: opening, keys, fingers | Canon's functions and memory |
| `video_number_form.c` | the description of that page, from two pages that are copied in the camera | Canon's functions and memory |
| `video_rows.c` | the rows of the pages, their words and values | only calculation |
| `video_settings.c` | the settings that were chosen | only calculation |
| `video_marker_numbers.c` | the numbers of the framing lines that were typed: sizes, places and ratios | only calculation |
| `video_settings_file.c` | their two files on the card | Canon's functions and memory |
| `counted.c` | which diagram of the processor belongs over the picture, and a part of its next map in each tick | only calculation |
| `counted_histogram.c` | the histogram, from the numbers that Canon counts, in playback from the points of the image | Canon's functions and memory |
| `counted_cie.c` | the CIE diagram: which cell a color belongs to, horseshoe and triangles | only calculation |
| `counted_measure.c` | a measurement of the picture in portions, from the empty counts to the finished map | Canon's functions and memory |
| `live_picture.c` | which live picture there is, and how its colors are coded | Canon's functions and memory |
| `playback_picture.c` | does playback show an image that stands, where it lies, and how its colors are coded | Canon's functions and memory |
| `counted_unit.c` | waveform, parade and vectorscope of an image in playback, counted as the waveform unit does it | only calculation |
| `canon_histogram.c` | takes Canon's histogram away while a diagram is there | Canon's functions and memory |

### Quick row

| File | What it is for | Works with |
| --- | --- | --- |
| `quick_row.c` | when the quick row is there, and what its buttons do | Canon's functions and memory |
| `quick_row_items.c` | which button stands where, and its words | only calculation |
| `quick_touch.c` | which finger on the screen is ours | Canon's functions and memory |
| `quick_touch_hook.S` | hook for Canon's touch events | Canon's functions and memory |
| `quick_line.c` | the buttons that move the line of Select Line, and what one does that is held | only calculation |
| `quick_drag.c` | the diagram follows a finger | only calculation |
| `quick_tap.c` | a tap on the diagram changes its size | only calculation |
| `quick_keys.c` | the keys of the quick row: whose press it is, and what it does | Canon's functions and memory |
| `quick_hold.c` | another key in place of the depth-of-field button | Canon's functions and memory |
| `video_panel.c` | the panel with the settings while recording, as a row of the quick row | only calculation |
| `video_panel_go.c` | the way through the pages of the panel | only calculation |
| `video_panel_lines.c` | which line of the panel stands where, and its words | only calculation |
| `quick_hint.c` | the hint in the viewfinder which button opens the row | only calculation |
| `quick_menu.c` | the button Menu of the row | Canon's functions and memory |

## 4. Headers of the border, in inc

Two rules, which `tests/test_video_tools_layout.py` checks: other code of R Mod includes only `video_tools.h`, and what is Canon's is declared only here. The table `struct NAME_api` with the functions that a part calls stands in `NAME_canon.h`, with the types that these functions need. So a unit test can put its own functions in the place of Canon's, and a port to another camera sees here what it has to find. In assembly code the hooks use Canon's names themselves, and `xpan/combo_observe_hook.S` calls `quick_touch_take`, which `video_tools.h` declares.

| Header | What it holds | Who may include it |
| --- | --- | --- |
| `video_tools.h` | the functions that R Mod calls in the video tools: the steps of the worker, and where the hooks lead | all code of R Mod, and `src` |
| `canon_histogram_canon.h` | Canon's function that shows or hides its histogram | `src` and the tests |
| `counted_canon.h` | Canon's log, for the diagrams that the processor makes | `src` and the tests |
| `false_color_canon.h` | Canon's functions for the level unit of a display | `src` and the tests |
| `live_dialog_canon.h` | Canon's functions for a dialog, and its timers | `src` and the tests |
| `markers_canon.h` | memory for the framing lines | `src` and the tests |
| `picture_lines_canon.h` | Canon's functions for its copy unit | `src` and the tests |
| `quick_row_canon.h` | Canon's function that sends a key | `src` and the tests |
| `scopes_canon.h` | Canon's functions for the waveform unit and its layer, and where the maps lie in memory | `src` and the tests |
| `scopes_marks_canon.h` | Canon's functions for the objects on the layer of the AF frames | `src` and the tests |
| `single_pass_canon.h` | Canon's functions for counting a small live picture, the registers of the units, and the words that say whether Canon needs one | `src` and the tests |
| `video_file_canon.h` | Canon's functions for files on the card | `src` and the tests |
| `video_menu_canon.h` | Canon's functions for the two entries of its menu | `src` and the tests |
| `video_number_canon.h` | Canon's functions for a page with a number | `src` and the tests |
| `video_page_canon.h` | Canon's functions for a page of its menu | `src` and the tests |

## 5. Headers of the code, in src

| Header | What it holds | Who may include it |
| --- | --- | --- |
| `canon_histogram.h` | when Canon's histogram is away | `src` and the tests |
| `counted.h` | the diagrams that the processor makes: which, when, and the histogram | `src` and the tests |
| `counted_picture.h` | the CIE diagram, and all in playback: the picture, its lines, the counts and the portions | `src` and the tests |
| `false_color.h` | false color: levels, and when the colors are there | `src` and the tests |
| `false_color_key.h` | the key to the colors | `src` and the tests |
| `level_ranges_driver.h` | what the driver of the level unit can do | `src` and the tests |
| `live_dialog.h` | a dialog of R Mod's: its items, its requests, Canon's table of dialogs, and which way a dial was turned | `src` and the tests |
| `markers.h` | framing lines, settings, calculation and the list for Canon's task | `src` and the tests |
| `quick_row.h` | the quick row: buttons, fingers, keys | `src` and the tests |
| `video_panel.h` | the panel with the settings while recording | `src` and the tests |
| `scopes.h` | the diagrams: plan, states, view, lines | `src` and the tests |
| `scopes_marks.h` | the marks in the live picture for spot and line | `src` and the tests |
| `scopes_trace.h` | Attack and Persistence | `src` and the tests |
| `single_pass.h` | one count of a small live picture: order, answer, what is still open | `src` and the tests |
| `single_pass_area.h` | the borrowed memory of a count | `src` and the tests |
| `single_pass_diagram.h` | the diagram in 8K MP4 and fast 4K: when to count, and what came of it | `src` and the tests |
| `single_pass_door.h` | the only way from a count to the camera; a test puts a model of the hardware behind it | `src` and the tests |
| `single_pass_fetch.h` | one piece out of the borrowed memory | `src` and the tests |
| `single_pass_look.h` | the words that are looked at before a count, and the reasons for a no | `src` and the tests |
| `single_pass_machine.h` | the steps of a count | `src` and the tests |
| `single_pass_map.h` | from a count to a diagram, with spot and line | `src` and the tests |
| `single_pass_plan.h` | the numbers for the units | `src` and the tests |
| `single_pass_read.h` | collects the words of a look | `src` and the tests |
| `single_pass_units.h` | opens and closes the units | `src` and the tests |
| `single_pass_words.h` | words of the camera, and structures without a C library | `src` and the tests |
| `this_core.h` | for three drivers: which core of the processor this is, and its interrupts off for one call | `src` and the tests |
| `video_line.h` | a number digit by digit, and the line of the picture | `src` and the tests |
| `video_menu.h` | the choice that is kept, its file, and the two entries without the pages | `src` and the tests |
| `video_number_page.h` | the page for that number | `src` and the tests |
| `video_page.h` | the pages: rows, descriptions, and the open page | `src` and the tests |
| `video_settings.h` | the settings and their two files | `src` and the tests |
| `video_marker_numbers.h` | the numbers of the framing lines, their ranges and their place in the file | `src` and the tests |
| `waveform_driver.h` | what the drivers of the waveform unit and its layer can do | `src` and the tests |
