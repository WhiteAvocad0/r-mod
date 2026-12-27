# How the video tools work together

This page shows a developer the parts of the video tools, who calls whom, on which task it runs, and what happens step by step. The video tools are the scopes (waveform, RGB parade, vectorscope), the histogram and the CIE diagram, all of these over an image in playback, false color with its color key, the framing lines, and their menu and quick row; they are options of `--profile extras`.

| Chapter | What you find there |
| --- | --- |
| [1. The module in one picture](#1-the-module-in-one-picture) | The layers, from R Mod's worker down to the camera's hardware |
| [2. Files and dependencies](#2-files-and-dependencies) | The folders, and which file uses which |
| [2.1 Scopes](#21-scopes) | The files behind the diagrams that the camera counts |
| [2.2 Diagrams that the processor makes](#22-diagrams-that-the-processor-makes) | The files behind the histogram, the CIE diagram and the diagrams in playback |
| [2.3 Framing lines and false color](#23-framing-lines-and-false-color) | The files behind the lines, the masks, the colors and their key |
| [2.4 Menu and settings](#24-menu-and-settings) | The files behind the menu pages, the settings and the page for a number |
| [2.5 Quick row, panel and hint](#25-quick-row-panel-and-hint) | The files behind the buttons over the live picture |
| [2.6 State that several parts share](#26-state-that-several-parts-share) | Who owns it and who reads it |
| [2.7 Build options](#27-build-options) | What each option needs and which files it adds |
| [2.8 The rule for calls, and its exceptions](#28-the-rule-for-calls-and-its-exceptions) | Who may call whom, and where the code differs |
| [2.9 Canon's driver for the waveform unit](#29-canons-driver-for-the-waveform-unit) | What Canon's functions do, what this module does, and which functions are called |
| [3. Tasks and shared data](#3-tasks-and-shared-data) | What works at the same time |
| [3.1 What runs where](#31-what-runs-where) | Each task and interrupt, its core and its files |
| [3.2 What protects shared data](#32-what-protects-shared-data) | Each piece of data and its protection, and how a call never meets a closed unit |
| [4. What happens step by step](#4-what-happens-step-by-step) | Eleven sequences |
| [4.1 The live view opens](#41-the-live-view-opens) | The checks, and the way to the first diagram |
| [4.2 From one map to the next](#42-from-one-map-to-the-next) | The change between the four maps, and the lines in a finished one |
| [4.3 The live view ends, or a clip runs](#43-the-live-view-ends-or-a-clip-runs) | When a diagram stops and begins again |
| [4.4 No map comes](#44-no-map-comes) | A fault, the pause, and the next try |
| [4.5 The histogram over the live picture](#45-the-histogram-over-the-live-picture) | From Canon's numbers to the diagram, and how the maps change hands |
| [4.6 A picture that the processor measures](#46-a-picture-that-the-processor-measures) | The CIE diagram, and every diagram in playback |
| [4.7 False color and Canon's zebra](#47-false-color-and-canons-zebra) | Switching the colors on and off |
| [4.8 A tap in the quick row](#48-a-tap-in-the-quick-row) | From the finger to the two files on the card |
| [4.9 A key that is held](#49-a-key-that-is-held) | Who gets a press of SET or Magnify: Canon or the quick row |
| [4.10 A value chosen in the menu](#410-a-value-chosen-in-the-menu) | A list, a long list, and the page for a number |
| [4.11 A small live picture in the fast modes](#411-a-small-live-picture-in-the-fast-modes) | The diagrams in 8K MP4 and in 4K at 100p and 120p |
| [5. States](#5-states) | What the state words mean |
| [5.1 Scopes](#51-scopes) | From the closed unit to the running diagram |
| [5.2 A measurement of the processor](#52-a-measurement-of-the-processor) | From a new picture to the diagram that stands |
| [5.3 Quick row](#53-quick-row) | Which row is open, and what closes it |
| [6. Map memory](#6-map-memory) | The four maps, and who may write when |
| [7. Port](#7-port) | What another firmware and another camera need |
| [7.1 Other firmwares of the EOS R5](#71-other-firmwares-of-the-eos-r5) | Which are built, and how one image knows its addresses |
| [7.2 Another camera](#72-another-camera) | What changes, what can stay, what has to be proven first |
| [8. What the video tools use of the camera](#8-what-the-video-tools-use-of-the-camera) | For authors of other mods: everything that is taken, when, and how it is given back |
| [8.1 Hooks in Canon's code](#81-hooks-in-canons-code) | The places in Canon's code, and which other option uses the same one |
| [8.2 Hardware units, DMA channels and interrupts](#82-hardware-units-dma-channels-and-interrupts) | Units that count, copy, read and write, and what R Mod does when one is in use |
| [8.3 Displays, palettes and marks](#83-displays-palettes-and-marks) | Layers, colors and marks on the two displays |
| [8.4 Memory](#84-memory) | R Mod's own part with its size for each option, the maps, borrowed memory |
| [8.5 Buttons and touch](#85-buttons-and-touch) | Which keys and touches are taken, when, and what Canon still gets |
| [8.6 Canon's menus and dialogs](#86-canons-menus-and-dialogs) | Entries with another name, the numbers of our dialogs, Canon's histogram |
| [8.7 Tasks, timers and time](#87-tasks-timers-and-time) | The worker, core 1, Canon's GUI timers, processor time |
| [8.8 Files on the card](#88-files-on-the-card) | The two files with the settings |
| [8.9 Canon's words that are written](#89-canons-words-that-are-written) | What R Mod changes directly in Canon's memory |
| [8.10 Where two features can meet](#810-where-two-features-can-meet) | Shared places of today, and what the build checks |

| Figure | Diagram | The question it answers |
| --- | --- | --- |
| 1 | [Layers](#1-the-module-in-one-picture) | Which part reaches the hardware? |
| 2 | [Files of the scopes](#21-scopes) | Which files belong to a diagram that the camera counts? |
| 3 | [Files of the processor's diagrams](#22-diagrams-that-the-processor-makes) | Which files make the histogram, the CIE diagram and playback? |
| 4 | [Files of the framing lines and false color](#23-framing-lines-and-false-color) | Where do lines, colors and key come from? |
| 5 | [Files of the menu](#24-menu-and-settings) | How does a menu page get to its settings? |
| 6 | [Files of the quick row](#25-quick-row-panel-and-hint) | Which file handles a finger, a key, a button? |
| 7 | [Live view opens](#41-the-live-view-opens) | Why is there a diagram, or none? |
| 8 | [Next picture](#42-from-one-map-to-the-next) | When may a map be shown or written again? |
| 9 | [Live view ends, clip runs](#43-the-live-view-ends-or-a-clip-runs) | What stops a diagram? |
| 10 | [No map comes](#44-no-map-comes) | How does a fault end without a restart? |
| 11 | [Histogram](#45-the-histogram-over-the-live-picture) | Who counts, who draws, and when are the maps free? |
| 12 | [Measured picture](#46-a-picture-that-the-processor-measures) | How is a picture measured in portions, and what if it changes? |
| 13 | [False color](#47-false-color-and-canons-zebra) | Who switches the colors on and off? |
| 14 | [Tap in the quick row](#48-a-tap-in-the-quick-row) | How does a tap get onto the card? |
| 15 | [Held key](#49-a-key-that-is-held) | Is this press Canon's or ours? |
| 16 | [Value in the menu](#410-a-value-chosen-in-the-menu) | Who draws the list or the number, who takes the value? |
| 17 | [Small live picture](#411-a-small-live-picture-in-the-fast-modes) | How does a diagram come in 8K MP4 and fast 4K, and what does it hold? |
| 18 | [States of the scopes](#51-scopes) | Which state follows which, and why? |
| 19 | [States of a measurement](#52-a-measurement-of-the-processor) | What does the processor do in which order? |
| 20 | [States of the quick row](#53-quick-row) | What opens and closes a row? |

## 1. The module in one picture

An arrow means "calls" or "gives data to". Only the nine files whose names end in `_driver.c` work on the camera's hardware units: the waveform unit, its display layer, the level ranges, Canon's copy unit, and in the fast modes a memory reader, a counter and a writer. The fast modes are 8K MP4 and 4K at 100p and 120p, with the option `--scopes-fast-modes`. The framing lines and the color key do not need a driver: Canon's own drawing and window functions put them on the screen.

A diagram in memory is called a map. There are three ways to one. For waveform, parade and vectorscope over the live picture the camera's waveform unit counts, and the processor only edits the finished map. In the fast modes the live view never reaches that unit; there free units count one small live picture after the other from memory ([4.11](#411-a-small-live-picture-in-the-fast-modes)). The histogram, the CIE diagram and all diagrams in playback are made by the processor: from numbers that Canon has counted, or from lines of the picture that the copy unit brings. The three ways share the maps and the layer, and never use them at the same time.

```mermaid
flowchart TD
    R["R Mod: start,<br/>worker, hooks"] --> U["Menu, quick row,<br/>settings"] & S["Scopes"] & P["Diagrams of<br/>the processor"] & F["False color"] & M["Framing lines,<br/>color key"]
    R --> O["waveform_open_driver.c<br/>memory_right_driver.c"]
    U -->|"choices"| S & P & F & M
    F -->|"colors are complete"| M
    S -->|"maps are free"| P
    U & S & P & F & M --> C["Files that<br/>only calculate"]
    U & S & M --> G["Canon's GUI, drawing<br/>and file functions"]
    S --> W["waveform_driver.c"]
    S & P --> L["waveform_layer_driver.c"]
    P --> K["picture_lines_driver.c"]
    S -->|"fast modes"| N["the three drivers<br/>single_pass_..."]
    F --> Z["level_ranges_driver.c"]
    O & W & L & K & Z & N --> B["Canon's live view<br/>and video functions"]
    B --> H["Waveform unit and<br/>its DMA writer"] & D["Display layer<br/>of the diagram"] & Q["Copy unit"] & E["Level ranges<br/>of the zebra"]
    N --> J["Reader, counter<br/>and writer"]
```
**Figure 1.** The layers of the module: only the drivers reach the camera's hardware.[^diagrams]

## 2. Files and dependencies

The code and its internal headers stand in `src/`. `inc/` is the border to the outside: `video_tools.h` is all that R Mod's own code includes, and each `NAME_canon.h` declares a table of Canon's functions. `tools/` holds the Python checks of the build, `tests/` the [unit tests](../tests/README.md) for a computer, `docs/` this page and the [list of all files](files.md), headers too.

In Figures 2 to 6 an arrow goes from a file to one that it calls or whose state it reads. Each figure shows its own topic, so a file of another topic can have more arrows in its own figure. Left out everywhere are `scopes_state` (see 2.6), the small helper `scopes_pointer_ok()` in `scopes_view.c`, and a file that only borrows the table of another one (see 2.8).

### 2.1 Scopes

The hook asks on Canon's display task whether the waveform unit may open, an interrupt counts the finished maps, and all decisions are made on R Mod's worker (see 3.1). Not drawn: `memory_right_driver.c` prepares the memory lists at the start; `scopes_marks.c` reads the plan of the diagram and marks in the live picture what is counted apart, the square of the spot or the line of Select Line. `canon_histogram.c` takes Canon's own histogram away while a diagram is there.

```mermaid
flowchart TD
    H["waveform_open_hook.S"] --> O["waveform_open_driver.c"]
    O -->|"without quick row"| A["video_choice.c or<br/>video_settings_file.c"]
    S["scopes.c"] --> A & V["scopes_view.c"] & W["waveform_driver.c"] & L["waveform_layer_driver.c"]
    S --> X["scopes_look.c<br/>scopes_lines.c<br/>scopes_trace.c"]
    S & W --> P["scopes_plan.c"]
    S & L -->|"has the processor<br/>the maps?"| C["counted.c"]
    S -->|"wanted"| O
    L --> W
    X & S & V -->|"with menu"| Y["video_line.c<br/>video_settings.c"]
```
**Figure 2.** The files of the scopes, and which other files they need.[^diagrams]

Not drawn are the files of the fast modes, twelve with the names `single_pass_...`. `scopes.c` asks only `single_pass_diagram.c` for a diagram, and `single_pass_run.c` whether the numbers of this firmware are known. `single_pass_diagram.c` decides when a picture is counted; `single_pass_map.c` and `single_pass_marks.c` make a map of the usual size from the count. `single_pass_run.c` does one count: `single_pass_machine.c` tells it what comes next and what has to be given back, `single_pass_look.c` whether Canon needs a part, `single_pass_plan.c` the numbers for the units, `single_pass_area.c` and `single_pass_fetch.c` handle the borrowed memory. Three drivers work on the hardware: `single_pass_door_driver.c` calls Canon's functions, `single_pass_read_driver.c` reads the words, `single_pass_units_driver.c` opens and closes the units.

### 2.2 Diagrams that the processor makes

`counted.c` decides which of these diagrams belongs over the picture, when it may have the maps, and does one part of the work in each tick. `counted_histogram.c` reads the numbers that Canon counts for its own histogram. `counted_measure.c` goes through a picture point by point: a live picture for the CIE diagram (`live_picture.c` finds it), an image in playback for every diagram (`playback_picture.c`). `counted_unit.c` counts as the waveform unit would do it.

```mermaid
flowchart TD
    C["counted.c"] --> H["counted_histogram.c"] & M["counted_measure.c"] & V["scopes_view.c<br/>playback_picture.c"] & L["waveform_layer_driver.c"]
    C -->|"plan"| I["counted_cie.c"] & U["counted_unit.c"]
    M --> H & I & U
    M --> F["live_picture.c<br/>playback_picture.c"]
    M --> D["picture_lines_driver.c"]
    H & I & U & C --> P["scopes_plan.c<br/>scopes_look.c"]
    U -->|"levels of the zebra"| V
    U --> X["scopes_lines.c<br/>scopes_trace.c"]
    H -->|"in playback"| U
    C & M & I & U & P & F --> S["video_settings.c"]
```
**Figure 3.** The files of the histogram, of the CIE diagram and of the diagrams in playback.[^diagrams]

### 2.3 Framing lines and false color

These two are independent of the scopes. `markers_plan.c` calculates every line and mask from the choices that `markers_choices.c` hands over: with menu pages those of the user, without them the start values of the build.

```mermaid
flowchart TD
    M["markers_hook.S"] --> N["markers.c"] --> K["markers_plan.c"]
    N --> J["markers_choices.c"] -->|"without menu"| K
    N -->|"On or Off,<br/>with scopes"| A["video_choice.c or<br/>video_settings_file.c"]
    J -->|"with menu"| S["video_settings.c<br/>video_marker_numbers.c"]
    F["false_color.c"] --> L["false_color_levels.c"] & D["level_ranges_driver.c"]
    F -->|"with menu"| S
    Y["false_color_key.c"] -->|"complete?"| F
    Y -->|"with menu"| S
    Y --> G["live_dialog.c"] --> T["live_table.c"] --> I["live_dialog_items.c"]
    Y --> I
```
**Figure 4.** The files of the framing lines, of false color and of the key to its colors.[^diagrams]

### 2.4 Menu and settings

This is the build with menu pages (`--video-menu`). Canon's menu asks through the hook what an entry is called and what it starts. `video_page.c` answers and hears what is chosen. `video_rows.c` says which rows a page has. `video_settings.c` keeps the chosen values in memory, `video_marker_numbers.c` the sizes and places of the framing lines that are typed, and `video_settings_file.c` keeps both on the card. A number is typed digit by digit on a page of its own: `video_number_page.c` runs it, `video_number_form.c` describes it for Canon, and `video_line.c` does the calculation.

```mermaid
flowchart LR
    H["video_menu_hook.S"] --> P["video_page.c"]
    B["video_settings_file.c"] -->|"is a page open?"| P
    B --> S["video_settings.c"] --> K["video_marker_numbers.c"]
    P --> S & K
    P --> F["video_page_form.c"] --> R["video_rows.c"] --> S
    P --> R & T["live_table.c"] & G["video_number_form.c"]
    T --> J["live_dialog_items.c"]
    P <-->|"open, page functions"| N["video_number_page.c"] --> S & K
    P & N --> L["video_line.c"]
```
**Figure 5.** The files of the menu pages, from Canon's menu to the settings.[^diagrams]

With everything built there are 16 pages: the two tabs "Assistance Functions" and "Extended Settings", the pages behind them for waveform, vectorscope, trace, touch, false color and the framing lines, and two that others share: one for lists that are too long to open in place, and one for a number. The three user markers have one set of pages; `video_page_state` knows which marker is meant.

### 2.5 Quick row, panel and hint

`quick_row.c` decides when a row is there and what a button does. The files around it each handle one thing: fingers, keys, layout, the line of Select Line, dragging and tapping the diagram, the way to the menu. The panel is the menu while a clip runs: it shows the same rows as the pages, from `video_rows.c`. The hint is one line in the viewfinder that says which button opens the row. Canon's window system draws all three as one dialog; the `live_` files describe it for Canon.

```mermaid
flowchart TD
    H["quick_touch_hook.S or<br/>hook of the screenshot"] --> A["quick_touch.c"] --> B["quick_hold.c<br/>quick_keys.c"]
    Q["quick_row.c"] --> A & B & C["quick_row_items.c<br/>quick_line.c"] & D["quick_drag.c<br/>quick_tap.c"] & M["quick_menu.c"] & E["video_panel.c<br/>video_panel_go.c<br/>video_panel_lines.c"] & I["quick_hint.c"]
    C & D -->|"new line, place, size"| Q
    B -->|"are keys wanted?"| Q
    C & E & X --> N["video_line.c"]
    C -->|"lines of the movie"| O["video_number_page.c"]
    Q -->|"plain picture?"| V["scopes_view.c"]
    Q -->|"measure again"| G["counted_measure.c"]
    D --> X["scopes_look.c"]
    D --> A
    E --> R["video_rows.c"]
    Q & C & D & E & I & X & R --> S["video_settings.c"]
    Q & M --> P["video_page.c"]
    Q & M & A & B --> L["live_dialog.c"] --> T["live_table.c"] --> J["live_dialog_items.c"]
    Q --> J
```
**Figure 6.** The files of the quick row, and what they use of the menu and of the scopes.[^diagrams]

### 2.6 State that several parts share

| State, and its header | Owner | Who else uses it |
| --- | --- | --- |
| `scopes_state`, `scopes_opening` (`scopes.h`) | `scopes.c`, `waveform_open_driver.c` | all files of the scopes. The `counted` files put their plan, their window and "shown" there too, so layer, marks and quick row need not know who made a diagram. `canon_histogram.c` hides Canon's histogram while a diagram is there (`expected`, `shown`); `quick_row.c` asks `hindered` and `scopes_clean_page()` whether a row makes sense |
| `counted_state` (`counted.h`) | `counted.c` | `kind` says that the processor has the maps and the layer: `scopes.c` then shows nothing, and `waveform_layer_driver.c` asks for less |
| `video_choice_state`, the choice word (`video_menu.h`) | `video_choice.c` or `video_settings_file.c`, only one is linked; both include `video_file.inc` for the card | without pages `video_menu.c`; the scopes, the diagrams in playback and the framing lines. With pages `video_settings.c` writes the word |
| `video_settings_state` (`video_settings.h`) | `video_settings.c` | all tools with menu pages, the pages, the quick row and its panel. `video_marker_numbers.c` raises its counter of changes, so typed numbers are saved as well |
| `video_marker_state` (`video_marker_numbers.h`) | `video_marker_numbers.c` | the framing lines, the pages; `video_settings.c` hands it to the file |
| table of dialogs, requests (`live_dialog.h`) | `live_table.c`, `live_dialog.c` | color key and quick row; the menu pages only the table; `canon_histogram.c` and `quick_menu.c` only the requests to Canon's GUI task |
| `quick_touch_state`, `quick_hold_state`, `quick_keys_state` (`quick_row.h`) | `quick_touch.c`, `quick_hold.c`, `quick_keys.c` | the finger: `quick_row.c` and `quick_drag.c`; the others are asked by functions only |
| `false_color_state.complete` (`false_color.h`) | `false_color.c` | the color key. `level_ranges_driver.c` gives `false_color_api` to both |

### 2.7 Build options

`tools/build.py` of R Mod checks the choices with the Python files of this module. After a change of a dependency, look at the import lists and the hook and guard JSON files there: the build compares each compiled file with them. `--scopes` and `--shutter-count` exclude each other, because both rename the same menu entry. With `--video-menu` they work together: `video_menu_hook.S` passes the other texts on to `shutter_label_entry`.

| Option | Needs | Files that it adds |
| --- | --- | --- |
| `--marker-lines`, `--marker-frame` | - | `markers.c`, `markers_choices.c`, `markers_plan.c`, `markers_hook.S` |
| `--false-color` | - | `false_color.c`, `false_color_levels.c`, `level_ranges_driver.c` |
| `--false-color-key` | `--false-color` | `false_color_key.c` and the three dialog files `live_dialog.c`, `live_dialog_items.c`, `live_table.c` |
| `--scopes` | - | `memory_right_driver.c`, `waveform_open_driver.c`, `waveform_driver.c`, `waveform_layer_driver.c`, `waveform_open_hook.S`, `scopes.c`, `scopes_view.c`, `scopes_plan.c`, `scopes_lines.c`, `video_menu_hook.S`, `video_menu.c`, `video_choice.c` |
| `--video-menu` | `--scopes` | in place of `video_menu.c` and `video_choice.c`: `video_page.c`, `video_page_form.c`, `video_rows.c`, `video_settings.c`, `video_settings_file.c`, `video_marker_numbers.c`; also `video_number_page.c`, `video_number_form.c`, `video_line.c`, the dialog files, `canon_histogram.c`, `scopes_look.c`, `scopes_marks.c`, `scopes_trace.c` |
| `--quick-row` | `--video-menu` | `quick_row.c`, `quick_row_items.c`, `quick_line.c`, `quick_touch.c`, `quick_hold.c`, `quick_keys.c`, `quick_drag.c`, `quick_tap.c`, `quick_menu.c`, `quick_hint.c`, the three `video_panel` files, and `quick_touch_hook.S`. With `--screenshot` the hook of the screenshot, `combo_gui_dispatch_entry`, asks for the quick row instead |
| `--scopes-fast-modes` | `--video-menu` | the twelve `single_pass_` files of [2.1](#21-scopes) |
| `--histogram` | `--video-menu` | `counted.c`, `counted_histogram.c` |
| `--cie-diagram` | `--video-menu` | `counted.c`, `counted_measure.c`, `counted_cie.c`, `live_picture.c`, `picture_lines_driver.c` |
| `--playback-scopes` | `--video-menu` | `counted.c`, `counted_measure.c`, `counted_unit.c`, `playback_picture.c`, `picture_lines_driver.c` |

### 2.8 The rule for calls, and its exceptions

The worker or a hook calls a tool. A tool calls settings, calculations and drivers, and results come back as data. A calculation does not ask the camera, a driver does not know the menu, and only a driver works on a video unit. The code differs from this rule here:

| Place | What it does against the rule | Does it matter? |
| --- | --- | --- |
| files with a table of Canon's functions | use `root_mod_active` and some `observer_api` of R Mod | No. They need the boot check and the log. |
| files that only calculate | get Canon's names through `scopes.h` and `scopes_canon.h` | No. They call nothing of Canon's. |
| `waveform_open_driver.c` | reads the choice word, without the quick row | No. The choice can be newer than the worker's last tick. |
| `waveform_open_driver.c`, `waveform_driver.c` and files of the `counted` group | call `scopes_pointer_ok()` in `scopes_view.c`; `waveform_driver.c` also takes the constant `scopes_matrix` from `scopes_plan.c` | Little. A small helper stands in the wrong file. |
| `waveform_driver.c`, `waveform_layer_driver.c` | read and write `scopes_state`; the second also reads `counted_state.kind` | Little. Both run on the worker, but need `scopes.c` and `counted.c`, which could also give them what they read. |
| `waveform_open_driver.c`, `waveform_driver.c`, in the image with the fast modes | ask `single_pass_run.c` whose receiver is at the counter, tell `single_pass_diagram.c` to stop, and read its state | Little. A driver calls a file above it, but these are single words, and on the hook's stack nothing more would fit. |
| `single_pass_diagram.c` | reads the line of Select Line from the settings | No. It only reads. |
| `memory_right_driver.c`, `picture_lines_driver.c`, `scopes_view.c`, `scopes_marks.c`, `canon_histogram.c`, and of the `counted` group all but `counted_cie.c` and `counted_unit.c` | use `scopes_api`, the table of `waveform_driver.c`, to read a word of Canon's, to find a map, or to ask whether the boot check was passed | Little. Only linking: without the scopes there is none of them. |
| `counted.c` and its files | write the plan, the scope and `last` in `scopes_state` | Little. All on the worker, and `scopes.c` leaves them alone while `counted_state.kind` is set. |
| `scopes_trace.c`, `counted_measure.c`; `scopes_look.c`, `counted_cie.c`, `counted_unit.c`, `video_rows.c` | read `CANON_MICROSECOND_TIMER`; read settings, `video_rows.c` also `scopes_state.hindered` | No. They only read. The timer is one that Canon keeps running; the first two measure their own time with it. |
| `quick_drag.c`, `quick_tap.c`, `quick_line.c` | read the finger or the diagram, and call back `quick_row_put()`, `quick_row_put_size()`, `quick_row_put_line()` | Little. The files need each other, on one task. |
| `quick_touch.c`, `quick_hold.c`, `quick_keys.c`, `quick_menu.c`; `live_table.c`, `live_dialog_items.c`, `video_page_form.c`, `video_number_form.c`; `video_number_page.c` | use the table of another file: `quick_row_api`; `live_dialog_api`; `video_page_api` | Little. Only linking is circular. |
| `video_settings.c`; `video_settings_file.c` | writes the choice word of the other; asks `video_page.c` whether a page is open | No. The tools read the same word with and without pages; the rows of an open page must not change. |
| `video_file.inc` | reads the state of the screenshot; calls Canon's cache and buffer functions | No. Both write to the card, and the buffer belongs to the file. |

### 2.9 Canon's driver for the waveform unit

The firmware of the EOS R5 has the functions that work the waveform unit and its layer on the display, and code that opens the unit together with the live view. But when Canon prepares the live view, it writes a 0, "no waveform", into its parameters (`LIVE_PARAMETERS`, `+0x5C`), so the unit stays closed. This module answers there with a 1, and then calls those functions. "Driver" means these functions of Canon's; our files that call them end in `_driver.c`. The names of the functions below are ours, not Canon's; [`addresses.md`](../../../../docs/addresses.md#14-waveform-and-vectorscope-opt-in---scopes) has their addresses.

**Who is responsible for what**

| Task | Canon | This module |
| --- | --- | --- |
| Power | Keeps the units on the way from the picture to the diagram on, for its own work | Only checks before the opening that they are in use |
| Opening and closing | Opens the unit with the live view and closes it with the live view, on core 1 | Says yes or no to each opening: `waveform_open_driver.c` |
| Waiting | Would wait for the unit at every picture | Ends that: `waveform_leave()` sets the 1 back to 0 when Canon's first setting has passed |
| Interrupts | Has the handlers for "a map is written" and "the counter is empty" | Names one function that the first handler calls. It only counts: `map_done()` |
| DMA writer | Writes the counts into the memory that it was given | Gives it the memory of the next map, or none: then it takes in no new picture |
| Memory | Decides by lists who may write where. The writer is in none of them | Adds the writer to a copy of the lists at the start (`memory_right_driver.c`), has the four maps, and asks for the right before each address |
| Settings | Puts them into the hardware | Calculates them: size, kind, levels, matrix, spot, line |
| Picture on the screen | Shows the layer with the map | Chooses the map, draws scale and lines into it with the processor, sets colors, opacity and place |
| Faults | Stops the camera at a call for a closed unit or a forbidden address | Asks before each call, notices when no map comes, and tries again ([4.4](#44-no-map-comes)) |

**The functions of Canon's that are called**, all of them on R Mod's worker. Those of the unit are called in `waveform_driver.c` on core 1, through `tell()`: with the interrupts off, and only while the unit is open and the opening still ours ([3.2](#32-what-protects-shared-data)). Those of the layer are called in `waveform_layer_driver.c`, normally on core 0, also for the diagrams that the processor makes.

| Function | What it does, and what it gets | Called by |
| --- | --- | --- |
| `WAVEFORM_ON_DONE` | Whom to call after each map: a function and a number for it | `waveform_report()` |
| `WAVEFORM_AREA` | Eight words: two zeros; width and height of the picture that goes in, then of the one that is counted, in points (the same here); kind of diagram: 0 waveform, 1 a single line, 2 Y, Pb, Pr, 4 RGB, 8 vectorscope; cells in a line of the map | `waveform_set_up()` |
| `WAVEFORM_LEVELS` | Which levels fill the height: 0 all, 1 half, 2 a quarter of them; and from how many percent on. It also loads a matrix, so the next one comes after it | the same |
| `COUNTER_MATRIX` | From the colors of the picture to red, green and blue: the number of the counter, and 13 words, `0x1000` is 1 | the same |
| `WAVEFORM_SPOT` | A part that is counted a second time: `0x100` or 0 for none; first and last column, first and last line, in points of the picture | the same |
| `WAVEFORM_LINE` | The number of the only line that is counted, for kind 1; else 0 | the same |
| `WAVEFORM_START` | Where the next pictures are counted. Six words: cells in a line, 0, address (lower and upper half), 0, 0. Six zeros: it takes in no new picture, but the one at work may still write. An address only with the right to write, or Canon stops the camera | `waveform_write_next()`, `waveform_stop()` |
| `WAVEFORM_LAYER_COLOUR` | The display (0 rear screen, 1 viewfinder), then six colors, each red, green, blue and opacity from 0 to 255 | `waveform_layer_show()`, only while nothing is shown |
| `WAVEFORM_LAYER_OPACITY` | The display, and how much the layer hides, 0 to 255 | the same |
| `WAVEFORM_LAYER_SHOW` | The next map. 14 words: display, address, size of the map and the part that is shown, in cells, place in points of the display, enlargement | `waveform_layer_show()`. For a diagram of the unit only while the live view still has the picture that was counted, in the fast modes only while its path is still open; a diagram of the processor has no such check here. With `--video-menu` also only while the display is still the same |
| `DISPLAY_LAYER_OFF`, `DISPLAY_LAYER_ON`, for the viewfinder `FINDER_LAYER_OFF`, `FINDER_LAYER_ON` | Hide the layer, and hide it no more: our number 998, the layer `0x20`, two zeros. Canon's display task carries it out later | `waveform_layer_hide()`, `waveform_layer_show()` |
| `TASK_TO_CORE` | Binds the worker to core 1 or 0. No part of the driver, only the way to it | around each group of calls for the unit |

**One life of the unit:** Canon asks, the hook says yes, Canon opens it. After two pictures without use by Canon `waveform_leave()`, after two more `waveform_report()`. Then `waveform_set_up()` and `waveform_write_next()`; from here on it counts. When a map has ended, first `waveform_write_next()` gives the unit the next one. The picture at work still goes into the old map, so after one more end the old map is complete, and `waveform_layer_show()` shows it. When the diagram goes away, `waveform_stop()` and `waveform_layer_hide()`. In the end Canon closes the unit with the live view. A new diagram in the same live view begins at `waveform_set_up()`. The details stand in [4.1](#41-the-live-view-opens) to [4.4](#44-no-map-comes).

**What is no call of the driver.** The four files `waveform_open_driver.c`, `memory_right_driver.c`, `waveform_driver.c` and `waveform_layer_driver.c` read words of Canon's memory, for example whether the unit is open (`LIVE_UNITS`), whether it may write (`WAVEFORM_MEMORY_RIGHT`) and how large the picture is (`LIVE_PICTURE_SIZE`). They write only one word of Canon's directly, the `+0x5C` above. They write no register of the hardware. At the start one word of Canon's program is replaced as well, the address of the memory lists ([8.1](#81-hooks-in-canons-code)). A hook at the place where Canon loads them decides whether it gets the list with the unit.

**Where the module goes beyond the driver:** in 8K MP4 and in 4K at 100p and 120p Canon's code does not feed the unit. With `--scopes-fast-modes` the `single_pass_` drivers themselves write the registers of a port, a cutter, a scaler, the counter of the waveform unit and another writer. They also write two words for the counter's interrupt, the one that lets it through and the one that acknowledges it. For the memory reader, the power, the borrowed memory, the copies, and for who is called at an interrupt they call Canon's functions ([4.11](#411-a-small-live-picture-in-the-fast-modes)). The layer is the same, through Canon's functions.

## 3. Tasks and shared data

### 3.1 What runs where

The worker, `sound_worker_entry`, runs the steps that are built, one after the other, and then sleeps 20 ms. One pass is a tick, so 50 ticks are about one second. The other extras come first: record indicator, screenshot, shutter count. Then the order is: `video_choice_step` (choices and their files), `markers_step`, `false_color_step`, `false_color_key_step`, `scopes_step`, `counted_step`, which needs to know whether the scopes have let the maps go, `video_page_step`, then `canon_histogram_step` and `scopes_marks_step`, which need to know whether a diagram is there, `quick_row_step`, and last `boot_mmu_tick`.

| Task or interrupt | Core | What runs there |
| --- | --- | --- |
| Start, before any change of Canon's code | primary | `feature_pages.c` calls `memory_right_driver.c` |
| R Mod's worker | 0; to work with the waveform unit, or with the units of a count in the fast modes, it goes to core 1 and back | all steps above, the ring of maps, all files on the card |
| Canon's GUI task | not known | `video_page.c` but its step; `video_number_page.c`; the callbacks of the color key, the histogram and the quick row, with the dials of the viewfinder (`quick_keys_dial()`). Without pages Canon's task of the menu runs `video_menu.c` |
| Canon's task that hands out GUI events | not known | `quick_touch_hook.S`, `quick_touch_take()`, `quick_hold_take()`, `quick_keys_take()` |
| Canon's display task | 1, the hook refuses every other | `waveform_open_hook.S`, `waveform_open_driver.c`; later Canon's orders to hide and unhide the layer |
| Interrupt at the end of a map | not known; the opening check expects the value 2 in its core bits | `map_done()` in `waveform_driver.c` |
| Interrupts of a count in the fast modes: reader, writer, counter | 1 | `single_pass_door_end_receive()` in `single_pass_door_driver.c`: it counts the end and wakes the worker |
| Canon's task that lends memory | not known | `single_pass_door_area_granted_receive()`: takes the answer, nothing else |
| Canon's task DrawFrame | not known; can be another one than the worker's | `markers_hook.S`, `markers_draw()` |

### 3.2 What protects shared data

| Data | From, to | Protection |
| --- | --- | --- |
| `scopes_lists` | start, to Canon | Made once, and never changed after that: Canon only loads this list or its own. The pointer, the CRC-32 and a free entry are checked. If one is wrong, R Mod does not start. |
| `scopes_opening` | worker and hook, both ways | One writer for each word, with fences. `given` is written after the parameters, `answered` last. |
| the open waveform unit | worker, against Canon's task that closes it | The question "still open, still our opening?" and one call stand together, on core 1 with its interrupts off. See below. |
| the units of a count in the fast modes | worker, against Canon | Three things: R Mod is a user of the power from before the first register until after the last one; it takes Canon's lock on the memory lists for the work with them; and for port, cutter, scaler, counter and writer the question whether the unit is free and the first write to it are one piece on core 1 with its interrupts off. The start of a count is such a piece too. The reader is the exception: Canon's own functions open it, with the interrupts on, right after a look. A unit that is seen to be somebody else's is not written to. |
| `single_pass_diagram_state.stop` | display task, to worker | The display task only sets it, when Canon prepares a live view. The worker clears it before its first look, so a live view that begins later is seen, and a count that has not started does not start. |
| Canon's answer about borrowed memory | Canon's task, to worker | The answer first, then its number, with a fence between them. An answer that comes late is taken at a later tick, and the memory goes back at once. |
| level ranges of a display | worker, against Canon switching the display off | The same on core 0, where Canon does that: with interrupts off the bits that say "on" are asked, then one read or one call follows. |
| Canon's word "wait for the unit" | hook and worker, to Canon | `clear_enabled()` clears it in the same way as a call of the unit, and only if the opening number, the parameters and the 1 in it are those of our opening. |
| `scopes_state.done` | interrupt, to worker | Only the interrupt writes. The worker compares by subtraction, so an overflow does no harm. |
| `false_color_state.complete` | worker, to GUI task | One word for each display, read and written atomically. |
| choice word, without pages | menu and worker, both ways | Compare and exchange, so a press of SET is not lost while the file is read. |
| settings and the line of Select Line, with pages | GUI task or worker, to worker | An open page writes them, else the quick row on the worker. Each side first sets its flag (`entering` or `moving`), then looks at the other one. Who sees the other one's flag does nothing: the button changes nothing, or the page does not open. When both begin at the same moment, both can step back, and the user presses again. |
| typed numbers of the framing lines | GUI task, to worker | Only the menu writes them, and the counter of changes is raised behind them. |
| request in `live_dialog` | worker, to GUI task and back | Numbers `posted`, `begun`, `served`, with fences. The callback checks again what is wanted. |
| `quick_touch_state` | worker and hook, both ways | A field is one word. The finger's point is written before the contact, and both carry the same number. |
| `quick_keys_state` | event task and GUI task, to worker | Two lists with eight places, one for each task, and in each a counter for each side. Two places stay free for the release of a key. If a list is full, a new press goes to Canon. The release of SET waits one tick, so that a step of a dial in the other list is done first. |
| `quick_hold_state.press` | event task and worker | Hook or worker decides whether a press was long, by one compare and exchange, so never both. |
| framing lines | worker, to DrawFrame | The counter `turn` is odd during a change. A copy counts only if `turn` was even and did not change, and if the size of the display fits. |
| marks for spot and Select Line | worker, to DrawFrame | Only the order of the writes, by fences, so one drawing can show a mark half changed. The worker asks for ten redraws after a change, five ticks apart, then for one every 250 ticks, and a later one corrects it. |

**How a call never meets a closed unit.** Canon can close the waveform unit at any moment, and a call for a closed unit stops the camera. Canon closes it in a task that is bound to core 1. So the worker binds itself to core 1 (`at_unit`) before it works with the unit. There `tell` turns the interrupts off, asks whether the unit is still open and the opening still ours (`held_open`), makes one call, and turns them on again. While they are off, Canon's task on core 1 cannot run, so nothing can come between question and call. When the unit is set up, five such calls follow each other, each with its own question. Then the worker goes back to core 0 (`at_home`); if that fails, the next look tries it again. If it is not on core 1 after the change, it calls nothing and asks again at the next tick. The longest time of one `tell` stands as `T` in the row `R5SC` of Canon's log; the one word that `clear_enabled` writes is not measured. In the fast modes `T` also counts the pieces of a [single pass](#411-a-small-live-picture-in-the-fast-modes): the claim of a unit, the last look with the start, the question to the writer, and the taking out of its receivers. It is then the longest time of all of these.

## 4. What happens step by step

### 4.1 The live view opens

When Canon prepares the live view, the hook asks whether the waveform unit may open with it. The worker has already allowed it (`wanted`) in movie mode, unless heat, a display on a cable, a camera error or a full recording buffer speaks against it. `waveform_open_driver.c` then checks twice that Canon's words are as expected. A refusal counts until the live view opens again.

```mermaid
sequenceDiagram
    scopes.c->>waveform_open_driver.c: wanted
    Canon->>waveform_open_driver.c: hook: may the unit open?
    waveform_open_driver.c->>waveform_open_driver.c: caller, then all words twice
    alt a check fails
        waveform_open_driver.c-->>Canon: 0: the unit stays closed
    else all is as expected
        waveform_open_driver.c-->>Canon: 1, with a new opening number: the unit opens
        scopes.c->>waveform_driver.c: waveform_look at each tick, and after two<br/>pictures without use by Canon waveform_leave
        waveform_driver.c->>Canon: do not wait for the unit
        scopes.c->>waveform_driver.c: two more such pictures: waveform_report,<br/>again at each tick until it has worked
        waveform_driver.c->>Canon: call map_done after each map
        scopes.c->>scopes.c: begin: check size and right, make a plan
        scopes.c->>waveform_driver.c: waveform_set_up, waveform_write_next
        scopes.c->>waveform_layer_driver.c: a map is finished, see Figure 8: waveform_layer_show
    end
```
**Figure 7.** From the question whether the unit may open to the first diagram.[^diagrams]

- **What is checked:** the live trigger, no frame and no photo in work, four units in use, the waveform unit closed, Canon's parameters, two interrupts and their receivers. The kind of picture has to be 1 or 3 at each look.
- **Without the quick row** a choice of Off refuses the opening, and a choice that is not known yet allows it. With the quick row Off does not count, because a button can switch the diagram on at any moment. To be shown, a diagram also has to be chosen, on a display that is switched on for it, over the plain live picture without magnification.
- **If the unit stays closed** for 50 ticks although a diagram is wanted, `watch_closed` notes why: `SCOPES_WIDE` for live view paths 2 and 3, else `SCOPES_FAULTY`. With `--scopes-fast-modes` path 2 has a way of its own, see [4.11](#411-a-small-live-picture-in-the-fast-modes). Without pages the entry in the menu names this reason. The pages and the panel do not name it: the choice can be made, and no diagram comes.
- **Two sizes only:** the unit is started for a picture of 2048 x 1080 or 4096 x 2160 points. Any other size counts as a fault, `SCOPES_SIZE`.
- **Order of the settings** in `waveform_set_up`: area, levels, matrix, spot, line. The levels come before the matrix, because they load a matrix of their own. The line is 0 but for Select Line.

### 4.2 From one map to the next

The unit writes into one of four maps in memory. The example in Figure 8 has one display: map 0 was shown last, map 1 is being written. A new address counts only from the next picture on, so the old map is finished one picture later. For the first map `scopes.c` waits for two ends, because a picture may have begun before the address was set. Attack and Persistence exist only with menu pages, the usual lines are left out when Scale is Off, and color and opacity are set only when nothing was shown before.

```mermaid
sequenceDiagram
    Waveform unit->>map_done: end of a map
    scopes.c->>waveform_driver.c: done is high enough: waveform_write_next
    waveform_driver.c->>Waveform unit: next pictures into map 2
    scopes.c->>scopes.c: finishing = 1, wait for one more end
    Waveform unit->>map_done: end of the last picture in map 1
    scopes.c->>scopes.c: done is high enough: Attack,<br/>Persistence, then the lines
    scopes.c->>waveform_layer_driver.c: waveform_layer_show(1)
    waveform_layer_driver.c->>waveform_layer_driver.c: address, place, same picture?<br/>Then show map 1, unhide the layer if needed
    Note over Waveform unit,waveform_layer_driver.c: last = 1, unit writes map 2, next is 3, map 0 is free
```
**Figure 8.** The unit goes on to map 2, and map 1 is finished and shown.[^diagrams]

- **Lines at brightnesses.** With "Vertical Scale for HDR" on nits, `scopes_look_signal()` gives a PQ picture a scale of its own, and `scopes_lines.c` draws the lines at brightnesses in place of percent. For every other picture the choice changes nothing.
- **Lines of the zebra.** With "Waveform Lines" on Zebra, `scopes_lines_zebra()` draws the levels at which Canon's zebra begins. `scopes_zebra()` reads them from Canon's settings for each map, also while the stripes are off, and they are drawn also when Scale is Off. The vectorscope keeps its own lines.
- **In playback** `counted_unit.c` asks the same functions, so both kinds of lines are there over an image too.

### 4.3 The live view ends, or a clip runs

At each tick the worker looks what the display shows and whether the opening is still the same, before it does anything with the unit or a map. The start or end of a clip alone changes nothing: `next_map` goes on. A diagram stops when it is not visible any more, when another one is chosen, also one that the processor makes, or when the size of the picture changes. With pages, another display or a changed setting counts as another choice too: every value from a list up to the framing lines, and the line of Select Line (`video_settings_state.changes`). A new place, a typed number and the three settings for buttons and touch do not. While `clip_stop` is set, the unit may not open with a new live view either.

```mermaid
sequenceDiagram
    scopes.c->>scopes_view.c: scopes_view
    scopes_view.c-->>scopes.c: may open? visible?
    scopes.c->>waveform_driver.c: waveform_look
    alt unit closed, or another opening
        scopes.c->>waveform_layer_driver.c: waveform_layer_hide, then CLOSED
    else recording buffer above 75 percent
        scopes.c->>waveform_driver.c: clip_stop is set: waveform_stop
        scopes.c->>waveform_layer_driver.c: waveform_layer_hide
        scopes.c->>scopes.c: STOPPING, two pictures, READY
        scopes.c->>scopes.c: after the clip: begin again
    end
```
**Figure 9.** A closed unit or a full recording buffer stops the diagram.[^diagrams]

### 4.4 No map comes

`stands_still` counts the ticks without a new map: ten before the first one, five afterwards. Then `lose` stops the unit, and `retry` takes it over again after a pause. The pause is 2 seconds, then 5, then always 10. It runs only while the diagram would be visible. So a fault never needs a restart, as long as Canon keeps the unit open. After 100 good maps in a row, or when the live view ends, the pauses begin at 2 seconds again (`tries` is 0). `waveform_leave` accepts Canon's cleared word only if `left` says that R Mod cleared it in this opening.

```mermaid
sequenceDiagram
    scopes.c->>waveform_driver.c: lose: waveform_ours?
    alt closed, or another opening
        Note over scopes.c,waveform_driver.c: no fault: the next tick goes to CLOSED
    else still ours
        scopes.c->>waveform_driver.c: waveform_stop
        scopes.c->>waveform_layer_driver.c: waveform_layer_hide
        scopes.c->>scopes.c: LOST, pause of 2, 5 or 10 s, SETTLING
        scopes.c->>waveform_driver.c: two pictures before each: waveform_leave, waveform_report,<br/>then waveform_set_up, waveform_write_next
        scopes.c->>waveform_layer_driver.c: a map is finished: waveform_layer_show
    end
```
**Figure 10.** After a fault the unit is stopped and taken over again.[^diagrams]

**A stop that did not reach the unit** is not forgotten: `to_stop` is set, and `stop_again` repeats it at each tick. Until it has worked, the unit counts as writing, so nobody else gets a map. A new opening clears it, because the new unit has no address of ours.

### 4.5 The histogram over the live picture

Canon counts each live picture for its own histogram, whether that is on the screen or not. `counted_histogram.c` reads these numbers and draws them, larger and in the window of the waveform. Canon's own setting for the histogram says whether it is the brightness or red, green and blue. Nothing is asked of the copy unit.

```mermaid
sequenceDiagram
    scopes.c->>waveform_driver.c: the histogram is chosen: waveform_stop
    counted.c->>scopes_view.c: scopes_view: plain live picture?
    counted.c->>counted.c: unit closed, or two pictures and<br/>some ticks since the stop?<br/>May this display read the maps?
    counted.c->>counted_histogram.c: new numbers? counted_histogram_take
    counted.c->>counted.c: first time: plan, kind = COUNTED_HISTOGRAM
    loop four ticks, 32 of 128 lines in each
        counted.c->>counted_histogram.c: counted_histogram_line
    end
    counted.c->>waveform_layer_driver.c: waveform_layer_show
    Note over scopes.c,counted.c: another diagram is chosen: counted.c hides the layer and<br/>sets kind to 0, and scopes.c begins in the next tick
```
**Figure 11.** The unit lets the maps go, then the processor draws Canon's numbers into them.[^diagrams]

- **Which map:** the next one in turn, but never one that a display showed last.
- **How often:** four ticks for a map, so at most about 12 diagrams a second.
- **No new numbers:** the diagram that is on the screen stays for 25 ticks, because Canon can be writing them at this moment. Then it is taken away, and each tick asks again.

### 4.6 A picture that the processor measures

The CIE diagram needs the colors of the picture, which the waveform unit does not count, and in playback Canon has that unit closed. In both cases `counted_measure.c` goes through the picture itself, once, and then the diagram stands. Canon's copy unit brings one line after the other into memory that the processor can read quickly.

```mermaid
sequenceDiagram
    counted.c->>counted_measure.c: counted_measure_step, at each tick
    counted_measure.c->>live_picture.c: live picture: where, how large, which colors?
    counted_measure.c->>playback_picture.c: or in playback: which image?
    counted_measure.c->>counted_measure.c: the same for a moment? Then empty maps 1 and 2
    loop every line, or every second, fourth ...: at most 300
        counted_measure.c->>counted_measure.c: still the same picture?
        counted_measure.c->>picture_lines_driver.c: picture_lines_copy
        picture_lines_driver.c->>Canon: copy one line on channel 1, and wait
        counted_measure.c->>counted_cie.c: counted_cie_points, in playback also<br/>counted_unit.c or counted_histogram.c
    end
    counted_measure.c->>counted_cie.c: draw map 0 or 3, line by line: counted_cie_row,<br/>or the same of the other two files
    counted_measure.c-->>counted.c: COUNTED_READY
    counted.c->>waveform_layer_driver.c: waveform_layer_show, once
```
**Figure 12.** One picture is counted in portions, and the finished diagram stays on the screen.[^diagrams]

- **What is counted:** at most 300 lines of the picture. The CIE diagram takes two neighboring points together, because they share their color.
- **Another picture:** Canon writes the words that describe the live picture while they are read here, so for a moment they can be wrong. Such a look counts no line and is asked again, up to eight times in a tick. The measurement begins again only when the same other picture, and nothing else, was there in four ticks, or when others were there for half a second and never its own. Ticks without any picture between them do not count. A finished map is shown only when its picture was seen once more. When Canon's words for the part without bars are missing, its place is guessed from the number of points; a guess counts for nothing once those words were there in the same measurement. In playback one look is enough, because the next image must not get the diagram of the one before. A new live view with the same size and the same colors is not told apart from the one before.
- **Time:** in each tick new portions are begun for 8 milliseconds, or for 4 while a clip runs. The last portion, a line of the picture for example, is still finished, and one is done in any case. So keys and the live picture hardly wait.
- **Another picture:** another image, movie mode or coding of the colors ends the measurement, or takes the finished diagram away, and a new one begins. A diagram never stands over an image to which it does not belong. Over the live picture the content may change; the button CIE in the quick row measures again.
- **A changed setting:** the CIE diagram over the live picture only gets its new place or look; it is measured again when its lines are switched on or off, because they are a part of the map. In playback a new measurement begins with every changed value from a list up to the framing lines, and with a new line of Select Line. The three settings for buttons and touch, a new place and a typed number of the framing lines do not begin one.
- **Playback** counts only when one whole image is there and stands: a photo without a dialog of Canon's over it, or a clip whose player stands; not enlarged, not on the information page with Canon's own histogram, only on the camera's own displays, and not while memory is used for a 4K picture. Black borders are not counted. Waveform, parade and vectorscope count the whole image, without a spot or a single line; the lines at brightnesses and those of the zebra are the same as over the live picture (see 4.2). Attack works for these three; Persistence has nothing before it. There is no quick row in playback.
- **The copy unit** gets a line only while it is ready and channel 1 is set up as Canon does it. The line buffer is ours, and Canon's function gives control back when the copy is done.

### 4.7 False color and Canon's zebra

Canon's menu item Zebra is the switch: Canon turns the level unit on and off and uses its ranges 6 and 7. R Mod only fills ranges 0 to 5, in movie mode, on a display that is lit and was selected: with menu pages in the row "Show on", without them in the build. The page also offers fixed levels, for the standard curve, Canon Log 3 or HDR PQ, in place of those that fit the picture. When the user goes to the other display, the ranges of the old one are switched off first. The colors are not wanted any more as soon as the zebra goes off or the display shows anything but the live picture of movie mode.

```mermaid
sequenceDiagram
    false_color.c->>level_ranges_driver.c: display lit? range 0 free? unit on?
    alt zebra on
        false_color.c->>false_color_levels.c: levels for this picture, or the chosen ones
        opt levels changed, or ranges not there
            false_color.c->>level_ranges_driver.c: level_range_paint, for ranges 0 to 5
            level_ranges_driver.c->>Canon: levels, color, range on
            false_color.c->>false_color.c: complete = 1
        end
        false_color_key.c->>false_color.c: complete? Then show the key
    else colors not wanted any more
        false_color.c->>level_ranges_driver.c: complete = 0, ranges 1 to 5 off, then 0
        level_ranges_driver.c->>Canon: range off
    end
```
**Figure 13.** The colors come and go with Canon's zebra.[^diagrams]

- **With menu pages** no display counts as selected until the settings are at work. That is so when the card was read, when 5 seconds have passed without a file, or when the user changes something before. So no color flashes up that the user has switched off.
- **Canon's highlight alert** uses range 0 too. While Canon's flag for it is set, nothing is painted until range 0 has stood still for 150 ticks. R Mod also leaves range 0 alone when the alert has set it.
- **After a refusal** by Canon all ranges go off. The fifth refusal in a row brings a pause of 2 seconds, the sixth 5, each later one 10.
- **If the display is dark**, switching off waits until it is lit again. The key also needs its own setting and the plain live picture.

### 4.8 A tap in the quick row

The touch hook decides at the beginning of a contact whether it belongs to R Mod or to Canon. A tap is one finger that stays near its place, goes up inside the same field and takes less than 50 ticks. The worker carries it out only if the row on the screen is still the right one. The example changes a setting, after the settings were read from the card.

```mermaid
sequenceDiagram
    quick_touch.c->>quick_touch.c: down in a field of ours, up again: a tap
    quick_row.c->>quick_touch.c: quick_touch_tap
    quick_row.c->>video_settings.c: row still drawn, no page open:<br/>video_setting_choose (value, then count)
    video_settings_file.c->>video_settings.c: next tick: video_settings_use
    video_settings_file.c->>Card: after 100 quiet ticks: read both files
    video_settings_file.c->>Card: write the one that is worth less, read it again
    opt it is right
        video_settings_file.c->>Card: write the other one, read it again
    end
```
**Figure 14.** A tap changes a setting, which is then saved in two files.[^diagrams]

- **Writing** waits while a clip runs or a photo is in work. When a clip begins in the middle of it, only what is open is closed, and both files are written once more later. Both files get the same content with a `turn` one higher than the highest found. The values are taken once for both, so a choice that comes between them is written with the next number. The better one is written last, and only when the other one was read back rightly. So a good file that was there is not lost, also when the battery is taken out; only the very first save has none to fall back on. After a failed write the next try comes after 1, 2, 4, 8 and then always 16 minutes.
- **Reading** takes the first 512 bytes. All of them have to be there, with the right magic number, version and checksum; what stands behind them in a longer file is not looked at. Of two files with settings the one with the later `turn` counts. Later is decided by the difference of the two numbers, so 0 comes after `0xFFFFFFFF`.
- **A file that is there but cannot be read** is not the same as none: nobody knows what it holds. It is asked again once a second, four times when the other file has settings, else for half a minute. Then the other one counts, and the next save may write over the unreadable one. If neither can be read, the start values are at work, and nothing is written until a file was read or is known to be missing or damaged. A file that can be read again just before the write is taken in first.
- **What can get lost by that:** if the other file has settings, at most what was newer in the unreadable one. That is usually nothing, because both files get the same content. If the other file is missing or damaged, or holds only the choice of an image without pages, all settings in the unreadable one can get lost. For that it must be unreadable for half a minute after the start, and again for half a minute after the user has changed something. Then both files are written with the values that are at work: the start values, that choice, and what the user has chosen since. A file that cannot even be opened counts as missing.
- **Another card** cannot come in while R Mod runs: Canon switches the camera off when the card cover opens. So what was found on the card holds until power off.
- **An image without pages** has no settings: it writes its choice into the first file and into a copy of its own, `RMODCOPY.CFG`, which an image with pages does not read. It does not know every diagram, so its "off" can also mean one that it cannot make. Therefore its choice is compared with the one that stands beside the settings, which is what that image had found, and only what is different goes over them. What was chosen since the start goes over both files. The button Marks counts for the display on which it was pressed; for the other one the file still counts when it is read later.
- **The place of a value** in the file is the number of its setting, and it is stored as its place in the list plus 1; 0 means never chosen. The type of the waveform, the displays of the framing lines and the kind of diagram have fixed numbers in the file instead, because their lists differ from image to image. New settings go to the end of `enum video_setting`. Settings that this image does not know are kept as they are, so an older image does not lose those of a newer one. An image without the quick row does not keep a place that a finger has chosen.

### 4.9 A key that is held

The user can choose SET or Magnify in place of the depth-of-field button. Canon acts on such a key as soon as it goes down, but only the release tells whether the press was long. So the hook keeps the press back and decides whose it is, once, when the key goes down. This owner stays until the release, whatever opens meanwhile.

```mermaid
sequenceDiagram
    Canon->>quick_hold.c: hook: the key goes down
    quick_hold.c->>quick_hold.c: chosen as the button, over the live picture<br/>of a movie, no clip begins or ends,<br/>Canon does not empty its list of events?
    alt no: it is Canon's
        quick_hold.c-->>Canon: press and release go on as always
    else yes: it is ours
        quick_hold.c-->>Canon: nothing yet
        alt still held when the worker counts 50 ticks
            quick_row.c->>quick_hold.c: quick_hold_step: long, decided by the worker
            quick_row.c->>quick_row.c: the row opens or closes
            quick_hold.c-->>Canon: neither press nor release
        else let go before
            quick_hold.c->>quick_hold.c: short, decided by the hook
            quick_hold.c->>Canon: the press, then the release goes on
        end
    end
```
**Figure 15.** A short press comes to Canon at the release, a long one opens the quick row.[^diagrams]

- **Something changed while the key was down,** a clip began, another button was chosen, or something of Canon's came over the picture: the worker looks at each tick and the hook at the release, and when one of them sees it, the press means nothing any more and nobody gets it.
- **In the row for the line** in the viewfinder SET stays a key of the row, because a held SET goes on by itself there.
- **A lost release** does no harm: the next press begins anew.
- **The press that Canon gets back** passes the hook once more. So a short SET still chooses a button while the row is open in the viewfinder.
- **The depth-of-field button** is not taken. Its state is read, and Canon does its usual work with it. It opens or closes the row once at 50 ticks. If it still says "down" after 500, it counts for nothing until it was seen free.
- **Keys of the open row** (`quick_keys.c`) follow the same rule: at the first event of the joystick or of SET it is decided whose it is, and it stays so until the release, even when the row closes before.

### 4.10 A value chosen in the menu

Canon draws the page and its lists; R Mod describes them and is called back. `video_page_step` on the worker writes all descriptions first and then enters them in Canon's table of dialogs. Until that is done the entry "Battery info." stays Canon's own.

```mermaid
sequenceDiagram
    Canon's menu->>video_page.c: SET on the entry: open_first
    video_page.c->>video_page.c: entering = 1, then look at moving
    video_page.c->>Canon's menu: make the page, fill the rows, show it
    Canon's menu->>video_page.c: SET on a row
    alt a row with a list
        video_page.c->>Canon's menu: open its list, and hide the field MENU at list_opens
        Canon's menu->>video_page.c: list_closes, with the reason
        video_page.c->>video_settings.c: only if a value was taken: video_setting_choose
    else a row with a longer list
        video_page.c->>Canon's menu: open the page with six values and "More values"
        video_page.c->>video_settings.c: a value was taken: video_setting_choose, and back
    else a row with a number
        video_page.c->>video_number_page.c: video_number_open
        Canon's menu->>video_number_page.c: keys and fingers change the number
        video_number_page.c->>video_settings.c: only with OK and a new number: video_line_choose
        video_number_page.c->>video_marker_numbers.c: or for framing lines: video_marker_choose
        video_number_page.c->>Canon's menu: take this page away
    end
    video_page.c->>Canon's menu: write all values, after a list field MENU back
```
**Figure 16.** A value is chosen in a list, on a page with more values, or typed as a number.[^diagrams]

The taken value is read before the rows are written again, or the old one would replace it. If the page is gone meanwhile, `list_closes` does nothing more. The worker then uses and saves the value as in Figure 14. A row that is grey says why on Canon's own screen for that when SET is pressed.

The line of Select Line is kept as a part of the picture's height, so it stays in its place when the movie size changes. The row is grey while another type is chosen. A new line counts as a changed setting: the diagram stops and begins again, as in the last part of Figure 9, and `scopes_look.c` calculates the line for the unit. Sizes, places and ratios of the framing lines have a range each; a number outside it, from a damaged file, counts as the start value, and only this one. Without pages, `video_menu_next_scope` and `video_menu_next_markers` change the choice word at each press of SET (if the name on the screen is not the newest, the first press only corrects it), and `video_choice.c` saves it in `RMODTOOL.CFG` only.

### 4.11 A small live picture in the fast modes

In 8K MP4 and in 4K at 100p and 120p Canon's live view has two outputs, and neither reaches the waveform unit. With `--scopes-fast-modes` R Mod takes one small live picture (640 x 360 points, in the 17:9 modes 640 x 338), copies it into memory that Canon lends, and lets units that are free in these modes count it. That is a single pass. `scopes.c` calls the step at every tick, also when no diagram is wanted, because a part that could not be given back at once goes back at one of the next ticks.

```mermaid
sequenceDiagram
    scopes.c->>single_pass_diagram.c: single_pass_diagram_step, at each tick
    single_pass_diagram.c->>single_pass_run.c: single_pass_check: two looks, 100 ms apart
    loop every fourth tick
        single_pass_diagram.c->>single_pass_run.c: single_pass_once
        single_pass_run.c->>single_pass_area.c: on core 0: borrow memory, copy the picture into it
        single_pass_run.c->>single_pass_door_driver.c: on core 1: look, power, look, lock, look
        single_pass_run.c->>single_pass_units_driver.c: open the units, empty the counter, set the numbers
        single_pass_run.c->>single_pass_door_driver.c: last look and start, in one piece
        single_pass_door_driver.c-->>single_pass_run.c: reader and writer have finished
        single_pass_run.c->>single_pass_units_driver.c: close the units
        single_pass_run.c->>single_pass_door_driver.c: lock and power back
        single_pass_run.c-->>single_pass_diagram.c: on core 0: the count, piece by piece
        single_pass_diagram.c->>single_pass_map.c: write each piece into a free map
        single_pass_run.c->>single_pass_area.c: memory back
        single_pass_diagram.c-->>scopes.c: SINGLE_PASS_MAP
        scopes.c->>waveform_layer_driver.c: Attack, Persistence, lines, then waveform_layer_show
    end
```
**Figure 17.** One small live picture is counted from borrowed memory, and everything goes back before the next one.[^diagrams]

- **How often and how fine:** a count every four ticks, so about 12 diagrams a second, with 256 columns that are spread to the usual width. When a count holds the units for more than 5 milliseconds again and again, or is cut off, this live view gets 160 columns.
- **Spot and Select Line** come from the same small picture: the processor reads the lines that it needs out of the borrowed memory. Place, size, gain, colors and lines are made as for every other diagram.
- **Canon comes first.** Before a count and again between its steps about a hundred words of Canon's and of the hardware are compared. The first look reads only memory: the registers are read when R Mod is a user of their power, and it becomes one only while the live view is open. One that says "needed" ends the count. If a part already belongs to somebody else, nothing of it is touched any more. Directly before each copy Canon's words are asked whether the copy unit may still use the memory.
- **While the processor has the maps** (`counted_state.kind`, see [6](#6-map-memory)), for the histogram or the CIE diagram, no picture is counted. The step only gives back what a count still holds.
- **Every wait has a limit:** 200 ms for the memory, 2 ms for emptying the counter, 10 ms from opening the units to the end of the count. A count that fails leaves a list of what is still open. Each tick looks at it again and gives back what is safe, and only then a new count begins.
- **After five refused counts** there is a pause of 3 seconds, then the looks begin anew. The diagram of before stays for a second and is then taken away. A new live view, another diagram, and the begin or end of a clip start the looks anew too.
- **One case has no way back:** a memory reader that neither finishes nor confirms that it has stopped. The memory goes back to Canon, but the reader is not touched again. After 3 seconds in the fast modes `scopes_state.hindered` is `SCOPES_HELD`. In an image without `--playback-scopes` the rows `WFM: LCD` and `WFM: VF` are then grey while waveform, parade or vectorscope is chosen, and say that the camera has to be switched off and on. With `--playback-scopes` they stay free and say nothing, because they also switch the diagram in playback; only the diagram is missing. The diagrams of all other movie modes do not need this reader and go on, and so do those of the processor. This was made to happen in the unit tests; whether it can happen in a camera is not known.

The numbers for these units are known for firmware 1.8.1 and newer, see [7.1](#71-other-firmwares-of-the-eos-r5). An EOS R5 with 2.2.1 showed the diagrams in 8K MP4 and in 4K at 120p, in standby and while recording. 4K at 100p and the older firmwares have not run on a camera ([test results](tested.md)).

## 5. States

### 5.1 Scopes

The names stand in `enum scopes_step_state`, there with `SCOPES_` in front. One arrow is not drawn in Figure 18: from every state a closed unit or another opening leads to CLOSED. While the diagram is not visible, only COUNTING and STOPPING go on; the others wait and count their pictures from the beginning again. If the opening is gone while the unit is being set up, the state stays READY until the next tick sees it. While a diagram of the processor is chosen the unit comes to READY and stays there: open, but without a map. In playback it is CLOSED.

In the fast modes it stays CLOSED as well. There `single_pass_diagram_state.state` says how far it is: LOOKING until two looks were good, COUNTING while counts follow each other, CLOSING while something of a failed count is still open. The steps within one count stand in `single_pass_machine.h`.

```mermaid
stateDiagram-v2
    [*] --> CLOSED
    CLOSED --> SETTLING : unit open, visible
    SETTLING --> LEAVING : two pictures
    LEAVING --> READY : two more, receiver is in
    READY --> COUNTING : address set
    READY --> SETTLING : Canon uses the unit
    COUNTING --> STOPPING : hidden, other choice or size
    STOPPING --> READY : two pictures
    SETTLING --> LOST : timeout, wrong parameters
    LEAVING --> LOST : timeout, Canon uses it
    READY --> LOST : no right, wrong size
    COUNTING --> LOST : no right, map or layer
    STOPPING --> LOST : timeout
    LOST --> SETTLING : pause over
```
**Figure 18.** The states of the scopes, and what leads from one to the next.[^diagrams]

### 5.2 A measurement of the processor

These are the phases of `counted_measure.c`, for the CIE diagram and for playback. Two arrows are not drawn in Figure 19: another choice in the menu or in the quick row leads from every state to WAITING, and so does a refusal, which also sets a pause before the next measurement.

```mermaid
stateDiagram-v2
    [*] --> WAITING
    WAITING --> EMPTYING : same picture for some ticks
    EMPTYING --> COUNTING : places of the counts are zero
    COUNTING --> DRAWING : all lines counted
    DRAWING --> MEASURED : picture still the same
    COUNTING --> WAITING : another picture for some ticks
    DRAWING --> WAITING : another picture for some ticks
    MEASURED --> WAITING : another picture, button CIE
```
**Figure 19.** The phases of a measurement, and what leads from one to the next.[^diagrams]

When there is no diagram, `counted.c` writes the reason into Canon's log at each change, in the row `R5CD` as `W`: a number, the place in `enum counted_why`. Every reason is asked again, so none needs a restart:

| Reason | What it means | When it is asked again |
| --- | --- | --- |
| `COUNTED_BUSY`, `COUNTED_NO_RIGHT` | The waveform unit still writes into the maps; this display may not read them | At each tick |
| `COUNTED_NO_NUMBERS`, `COUNTED_OLD`, `COUNTED_NO_PICTURE` | Canon has no whole count, no new one, or there is no picture | At each tick. The diagram on the screen stays for 25 ticks |
| `COUNTED_NO_LAYER`, `COUNTED_NO_COPY` | Canon has refused the layer or the copy | After 5 seconds |
| `COUNTED_CODING` | The colors are coded in a way that is not known here, as with HLG | After 5 seconds, in playback at the next 10 ticks, because the next image can be another kind |

### 5.3 Quick row

`quick_row_state.row` says which row is open. With `QUICK_CLOSED` the rear screen can still show the symbol that opens it, and the viewfinder the hint. A long press is 50 ticks on the button that the user has chosen. In the first row, a press on a diagram that is off switches it on; a press on the one that is on opens its own row. Histogram and CIE diagram have no row of their own: a press on CIE that is on measures again, and in the viewfinder the two buttons stand in the row of the vectorscope. The waveform's row in the viewfinder has no button Menu, and with histogram or CIE diagram that of the vectorscope has none either.

```mermaid
stateDiagram-v2
    [*] --> QUICK_CLOSED
    QUICK_CLOSED --> QUICK_FIRST : symbol, long press
    QUICK_FIRST --> QUICK_WAVEFORM : Wave again
    QUICK_FIRST --> QUICK_VECTOR : Vector again
    QUICK_WAVEFORM --> QUICK_LINE_NUMBER : Select Line again
    QUICK_LINE_NUMBER --> QUICK_WAVEFORM : Back
    QUICK_WAVEFORM --> QUICK_FIRST : Back
    QUICK_VECTOR --> QUICK_FIRST : Back
    QUICK_FIRST --> QUICK_PANEL : Menu, in a clip
    QUICK_WAVEFORM --> QUICK_PANEL : Menu, in a clip
    QUICK_VECTOR --> QUICK_PANEL : Menu, in a clip
    QUICK_PANEL --> QUICK_LINE_NUMBER : Select Line
    QUICK_FIRST --> QUICK_CLOSED : close
    QUICK_PANEL --> QUICK_CLOSED : close
```
**Figure 20.** The rows of the quick row, and what leads from one to the next.[^diagrams]

- **Close** leads from every row to `QUICK_CLOSED`, also from the three without an arrow for it. A row closes by the X on the rear screen or in the panel, by another long press, after 25 ticks without the live picture on this display, and by the button Menu without a clip. In the viewfinder, and for the panel on both displays, 400 ticks without a key or finger close it too. It closes at the end of the same tick; no release of a key is waited for, because its owner is known (see 4.9).
- **The button Menu** does two things. While no clip runs, `quick_menu.c` sends Canon's key MENU, waits until Canon's menu stands still, and opens the page of the video tools on the GUI task. If that does not come within 100 ticks, it is given up. While a clip runs Canon's menu cannot be opened, so the panel opens in its place.
- **The panel** has five lines with the rows of the pages. A list with up to three values goes on to the next one at each press, a longer list opens. Rows that cannot work now are grey and say why for 100 ticks. The numbers of the framing lines are set in the menu, before the clip. Nothing is changed in the moment in which a clip begins or ends.
- **Moving and tapping:** the button for the place (`QUICK_LOCK`) lets a finger move the diagram (`free`). That ends with the same button, when the row closes, when the panel opens or when the size is Fullscreen. With "Tap on Scope" on, a tap on the diagram takes the next size, also without a row, but not while the panel is open. The CIE diagram has the window of the vectorscope, and so its size and its side.
- **A held button** in the row for the line goes on after 25 ticks, then every 5 ticks, and waits each time until the last number is on the screen.
- **The hint** comes when the viewfinder has shown the plain live picture for 50 ticks and no clip runs, stays for 150, and does that at five looks after a start. Once the row has been opened in the viewfinder, its setting goes to Off.

## 6. Map memory

Four maps lie one behind the other in memory window 2, which the processor sees without its cache. A map has 81,920 bytes, and 40,960 bytes stay free before, between and behind the maps. A cell has 10 bits: 8 for the count or the brightness to be shown, below them 2 that say in which group of 128 cells of its line it stands, for the color. Waveform, parade and histogram have 512 x 128 cells, of which the parade shows 384 columns; vectorscope and CIE diagram have 256 x 256. The address stands in the [address list](../../../../docs/addresses.md#14-waveform-and-vectorscope-opt-in---scopes).

While the waveform unit counts, the maps take turns:

| Map | Who may write | Why |
| --- | --- | --- |
| `writing` | the unit | `waveform_write_next` takes the next map in the ring, but never one that a display showed last. Right before, it checks the right to write and the opening. |
| `finishing` | first the unit, then the worker | The picture in work still goes into it. After one more end the worker draws the lines and shows it. |
| `last`, one for each display | nobody | It can still be on the screen, and Canon can show it again when the display comes on. Persistence reads it. It is free after the next map was shown on that display. |
| the rest | nobody yet | Free for the next turn. With two displays there may be none while a map is finishing. |

In the fast modes the unit is closed, and only the worker writes: into the next map in turn, but never one that a display showed last. The units write into the borrowed memory and never into these maps. If a count fails while it is copied, the map is not shown.

While `counted_state.kind` is set they belong to the processor. It may begin only when the unit is closed, or when it was stopped and two pictures and five ticks have passed since, because until then the unit can still write. The diagram must also be on a display that may read this memory.

| Diagram | Which maps, and for what |
| --- | --- |
| Histogram over the live picture | The next one in turn, but never one that a display showed last. |
| CIE diagram, and everything in playback | Maps 1 and 2 hold the counts, two bytes for each cell. Maps 0 and 3 take turns with the finished diagram, so the new one is never drawn into the one on this display. The last map of the other display is not asked for. |

## 7. Port

### 7.1 Other firmwares of the EOS R5

The video tools can be built for the firmwares `2.2.1`, `2.2.0`, `2.1.0`, `2.0.0`, `1.9.0` and `1.8.1`. **Only `2.2.1` has run on a camera.** The others are prepared, not run on a camera yet. With a video tool chosen, the build leaves `1.7.0` and older out of the image, or stops when exactly such a version was asked for. The [usage page](../../../../docs/usage.md#firmware-versions) says how a version is chosen.

The code is the same for all of them. It uses names for Canon's addresses, and the linker puts in those of `2.2.1`. Those stand in `config/canon_names.tsv`. `config/firmware/r5/` has one file for each other version, with its numbers and with the checksums of the parts of Canon's code that are compared at the start. At the start the camera takes the table of its own version and changes the addresses in the loaded image. So for the video tools a new address of Canon's needs three things: a name in `config/canon_names.tsv`, the declaration in an `inc/*_canon.h`, and its number in the file of each version. A version without that number is left out or refused by the build, so the question never comes up in the camera.

`--scopes-fast-modes` works on the same versions; only `2.2.1` has run on a camera. It is the one option that can be missing alone: when the file of a version lacks a number that only this option needs, the build says so and goes on. In the table of such a version `FAST_MODES_KNOWN` is 0, so `scopes.c` uses none of these numbers there, and the fast modes have no diagram. One number, how many users Canon's live view has for each unit, is only likely on the older versions; [addresses.md](../../../../docs/addresses.md#18-diagrams-in-8k-mp4-and-fast-4k-opt-in---scopes-fast-modes) says what follows if it is wrong.

Not only addresses differ. So do how many dialogs Canon has (see [8.6](#86-canons-menus-and-dialogs)), the numbers of the dialogs and pictures of Canon's that are copied or shown, places inside Canon's settings, and where the free memory begins. They all stand in the same files.

### 7.2 Another camera

The [porting guide](../../../../docs/porting.md) comes first. An image for the EOS R5 must never run on another model.

| Files | On another camera |
| --- | --- |
| the nine `_driver.c` files, `single_pass_look.c`, `single_pass_plan.c`, `inc/*_canon.h`, the hooks (`.S`), the numbers and checks in `tools/` | change |
| files that use Canon's GUI, menu, events and card functions, `live_picture.c` and `playback_picture.c` | check each record, event number and size of the display |
| `video_settings.c`, `video_rows.c`, `video_marker_numbers.c`, `markers_plan.c`, `false_color_levels.c`, `scopes_lines.c`, `counted_cie.c`, `counted_unit.c`, `single_pass_machine.c`, `single_pass_map.c`, `single_pass_marks.c`, `video_line.c` | can stay, if sizes, curves and the form of a map are the same |

Prove these points on that camera first, with steps that only read. Tests on a computer cannot prove any of them.

1. The boot, the free memory, the cache and the exact bytes at each hook are known.
2. The waveform unit exists, has power, and the live view feeds it. It may write into the memory for the maps, which belongs to nobody else.
3. The interrupt really means that a map is finished, and the display lets go of an old map.
4. The task in which Canon opens and closes the waveform unit, and the core to which it is bound.
5. For false color: ranges 0 to 5 are free beside the zebra, and the core on which Canon switches a display off.
6. For the CIE diagram and playback: who uses copy channel 1, and where the picture lies that the display shows.
7. For the fast modes: which reader, port, counter and writer are free, who switches their power, and every word that says so.

## 8. What the video tools use of the camera

This chapter is for the author of another mod, or of another option of R Mod: it lists everything of the camera that the video tools take, so that two features do not want the same thing without knowing it. Each table says which option needs it, when it is held, how it is given back, and what happens when somebody else has it. Nothing is held in an image without the option.

The names are those of the code; `config/canon_names.tsv` has the address behind a name, and [addresses.md](../../../../docs/addresses.md) what is known about it. Addresses and numbers are those of the EOS R5 with firmware 2.2.1; on the older firmwares the same places have other addresses, and Canon has fewer dialogs ([8.6](#86-canons-menus-and-dialogs)). "Not noticed" means that no code looks for it: there the author of the other mod has to take care. `tests/test_video_tools_resources.py` compares these tables with the code, so a new hook, channel, interrupt, palette entry, key, written word or file needs its row here.

### 8.1 Hooks in Canon's code

A hook is a place in Canon's code at which R Mod's code is called first. One place can have one owner only. All hooks are put in once at the start and stay until power off.

| Place | Name in the code | Option | What it is for | Somebody else at this place |
| --- | --- | --- | --- | --- |
| `HOOK_DRAW_FRAME`, `0xE0493116` | `markers_draw_entry` | `--marker-lines`, `--marker-frame` | Gives Canon's task for the AF frames a longer list, with the framing lines in front | No other option of R Mod |
| `HOOK_WAVEFORM_OPEN`, `0xE09B6258` | `scopes_open_entry` | `--scopes` | Says yes or no when Canon opens the live view: with the waveform unit or without. It runs on Canon's display task and may use 128 bytes of its stack | No other option |
| `HOOK_MEMORY_LISTS`, `0xE08DEE70` | `scopes_lists` | `--scopes` | One word of data, not code: it leads to a copy of Canon's lists of who may use which memory, with one more user in it | No other option. When the lists are not the known ones, R Mod does not start |
| `HOOK_LISTS_LOAD`, `0xE08DED30` | `scopes_lists_load_entry` | `--scopes` | Canon loads these lists here when its memory configuration becomes another one: when the movie live view gives way to the menu, playback or photo mode, and when it comes back. While no diagram is chosen, it gets its own list for window 2. With `--quick-row` it always gets the one with the unit, because the row can switch a diagram on over the open live view | No other option |
| `HOOK_MENU_TEXT`, `0xE0B5D22C` | `video_menu_text_entry` | `--scopes` | The name of an entry in Canon's menu | `--shutter-count` and the XPan crop use the same place, see [8.10](#810-where-two-features-can-meet) |
| `HOOK_MENU_START`, `0xE0A31578` | `video_menu_start_entry` | `--scopes` | What SET on that entry does | No other option |
| `HOOK_GUI_EVENT`, `0xE04A8028` | `quick_touch_entry` | `--quick-row` | Sees keys and touches before Canon does | `--screenshot` uses the same place, see [8.10](#810-where-two-features-can-meet) |

The build puts in two more hooks in every image of this kind, `root_peer_shim` and `export_refresh_precopy`. False color, its key, the pages in the menu, the histogram, the CIE diagram, playback and the fast modes have no hook of their own.

**Beside it:** choose another place. If it has to be the same one, let one hook ask both features, as the hook of `--screenshot` does with `quick_touch_take()`.

### 8.2 Hardware units, DMA channels and interrupts

DMA means that a unit of the camera reads or writes memory by itself, without the processor. Such a unit has a number or a channel, and an interrupt tells the processor that it has finished; the function that is then called is its receiver.

| What | Name in the code | Option | When it is held, and how it is given back | Somebody else has it |
| --- | --- | --- | --- | --- |
| Waveform unit and its DMA writer, user `0x46` of the memory | `WRITER` in `memory_right_driver.c`, `waveform_driver.c` | `--scopes` | From the opening of the live view in a movie mode until Canon closes it. With `--quick-row` also while no diagram is chosen: it is open then and counts nothing | Before each opening the table `conditions` is compared twice with what the camera shows. Any doubt: the unit stays closed, and there is no diagram of the unit until the live view opens again; those of the processor go on. Later: a fault, then a new try after 2, 5 and always 10 seconds |
| Interrupt `0x185`, a map is written | `WRITTEN`, `WAVEFORM_RECEIVER` | `--scopes` | The receiver is put in when the unit is set up, and it is gone when Canon has closed the unit | The unit is not opened |
| Interrupt `0x1C5`, the counter is empty | `COUNTED`, `INTERRUPT_COUNTER`, `COUNTER_RECEIVER` | `--scopes`, `--scopes-fast-modes` | With the waveform unit it is Canon's. In the fast modes R Mod puts its own receiver in; it stays between two counts, until Canon opens the waveform unit | The unit is not opened, or no count is started |
| Level unit of each display, ranges 0 to 5 of 8 | `LEVEL_UNIT_SET_RANGE`, `level_ranges_driver.c` | `--false-color` | Only in a movie mode while Canon's zebra is on. When it goes off, the ranges are switched off | Canon's zebra has ranges 6 and 7, and its highlight alert in playback has range 0: while the alert has it, R Mod waits. **Another mod in ranges 0 to 5 is not noticed**, and its levels are written over |
| Copy unit, channel `1`: copies from memory to memory | `CHANNEL`, `COPY_CHANNEL`, `MEMORY_COPY` | `--cie-diagram`, `--playback-scopes`, `--scopes-fast-modes` | During one copy of a line, through Canon's own function: at most 300 lines for a diagram, one after the other | In normal use nobody else is there: only one function of Canon's uses this channel, for adjustments in the factory. A second user waits in line, without a limit of time, so a mod that copies on it too makes both wait for each other. When the channel is not set up or Canon's function refuses, there is no diagram until the next try after 5 seconds |
| Memory reader, channel `0x56`, with interrupt `0x003` | `READER_CHANNEL`, `INTERRUPT_READER` | `--scopes-fast-modes` | During one count, about 12 times a second, only in 8K MP4 and in 4K at 100p and 120p; then stopped and its receiver taken out | About a hundred words are looked at before each count and again between its steps. A part in use: no count. After five in a row a pause of 3 seconds |
| Picture port 1 behind the reader `0x17`, cutter, scaler and counter | `PORT_SELECTOR_READER`, `single_pass_units_driver.c` | `--scopes-fast-modes` | During one count | As the row before |
| Writer 2, unit `0x0D000202`, with interrupt `0x155` | `WRITER` in `single_pass_door_driver.c`, `INTERRUPT_WRITER` | `--scopes-fast-modes` | During one count; its receivers are taken out behind it | As the row before |
| Power of the units, by one more user in Canon's count for each | `UNIT_USERS_ADD`, `UNIT_USERS_REMOVE` | `--scopes-fast-modes` | During one count, and for a moment in each look before one; only while the live view is open | Several users are what this count is for: a unit goes off when the last one has left. A mod that takes out a user which it has not put in could switch the units off under R Mod |
| Canon's lock on the memory lists | `MEMORY_CONFIG_LOCK` | `--scopes-fast-modes` | During one count. Canon cannot change to other lists in this time | R Mod waits 10 ms at the most, then there is no count |

There is one case without a way back: a memory reader that neither finishes nor says that it has stopped. R Mod then does not touch it again, and in the fast modes there are no diagrams until power off; all others go on (see [4.11](#411-a-small-live-picture-in-the-fast-modes)). No camera has shown this case.

Only read, and so free for everybody: the numbers that Canon counts for its own histogram (`--histogram`), and Canon's record of the picture on the display (`--cie-diagram`, `--playback-scopes`).

**Beside it:** in the live view of a movie leave these units alone, or ask first whether the word at `LIVE_UNITS` `+0x08` has its bit 25 (waveform unit open). The answer can be old at the next moment, see [3.2](#32-what-protects-shared-data). In the fast modes a unit that is in use is enough: R Mod sees it and waits. Ranges 6 and 7 and photo mode are free of false color.

### 8.3 Displays, palettes and marks

A palette is a table of colors in which a drawing names its color by a number, the entry.

| What | Name in the code | Option | When it is held, and how it is given back | Somebody else has it |
| --- | --- | --- | --- | --- |
| The layer `0x20` of the waveform on the rear screen or in the viewfinder | `WAVEFORM_LAYER` | `--scopes` | While a diagram is shown, also one of the processor and with `--playback-scopes` in playback; then hidden | Not noticed when somebody hides it. When Canon refuses it, the diagram pauses as after a fault |
| The number `998` under which that layer is hidden and shown | `WHO` | `--scopes` | From the call that hides the layer to the one that shows it again, for each display. Canon keeps the numbers in ten places | Not noticed when another mod uses the same number, or when all ten places are taken |
| GUI colors `0x13B` to `0x13F` and `0x147` of 512 | `PLACE_BLACK`, `PLACE_CLIP`, `GUI_COLOURS` | `--false-color-key` | Written when the key is first shown, again when Canon has renewed its table, and never put back | Written only over the magenta of a free place. Otherwise there is no key; false color itself goes on |
| Entries `40` and `41` in the four palettes of the AF frames | `MASK_75_ENTRY`, `MASK_25_ENTRY`, `DRAW_FRAME_CANVAS` | `--marker-lines` or `--marker-frame`, with `--video-menu` | Written only when all eight words are 0 or already ours, and never put back | A mask with 75 % or 25 % is drawn with 50 % |
| Places 9 and 10 in Canon's table of ten objects of the AF frames | `DRAW_FRAME_OBJECTS`, `FRAME_OBJECT_MAKE` | `--video-menu` | Both are made when a spot or a line is first marked in the picture, then only hidden, never given back. When Canon makes its table anew, they are made again | No mark in the picture; a new try every 5 seconds. The diagram goes on. An object of the same kind in this place, a square in 9 or a line in 10, is **not noticed** and taken for ours |

The framing lines themselves take no place in Canon's table: Canon's task gets a longer list for one drawing. Of the entries that are there already they use 32 to 39.

**Beside it:** use other GUI colors and entries, and do not count on a free object behind Canon's eight. For a layer choose another number than `998`.

### 8.4 Memory

| What | Name in the code | Option | When it is held, and how it is given back | Somebody else has it |
| --- | --- | --- | --- | --- |
| R Mod's own part: code, data and state | `FREE_MEMORY_START`, `FREE_MEMORY_BYTES` | all | From the start until power off, at the beginning of Canon's free memory. Canon gets the rest | R Mod checks at the start that this memory is mapped as expected, not whether another mod is in it |
| Four maps, 532,480 bytes from `0x60060000` on, in memory window 2 (not cached) | `SCOPE_MAPS` | `--scopes` | Always. Written by the waveform unit or by the processor while a diagram is made, with `--playback-scopes` also in playback | **Not noticed.** It is the free end of a block that Canon keeps for a program of its own, which ends below it. A test on a camera saw no change there in three movie modes ([result](tested.md#memory-of-the-diagrams-and-writing-the-settings)) |
| Canon's work memory, area `0x1C` | `MEMORY_AREA`, `AREA_ASK`, `AREA_RETURN` | `--scopes-fast-modes` | Borrowed from Canon for one count, then returned | When Canon uses it or does not answer within 200 ms, there is no count |
| Stack of R Mod's worker, 4,096 bytes | `SOUND_WORKER_STACK_BYTES` | all | Always; all extras share it | - |

This is how much of the free memory (1,099 KiB) an image takes for R Mod's own part. The numbers were measured with GCC 15.2.1 and contain about 75 KiB that every image of this kind needs. A Canon code page with a hook costs a copy of 4 KiB, and one table has to begin at a multiple of 16 KiB, so the steps are uneven.

| Options | KiB |
| --- | --- |
| `--false-color` | 76 |
| `--false-color`, `--false-color-key` | 79 |
| `--marker-lines`, `--marker-frame` | 82 |
| `--scopes` | 93 |
| `--scopes`, `--video-menu` | 119 |
| the same with `--histogram` | 119 |
| the same with `--cie-diagram` or with `--playback-scopes` | 139 |
| `--scopes`, `--video-menu`, `--quick-row` | 143 |
| all of these together, without `--scopes-fast-modes` | 194 |
| `--scopes`, `--video-menu`, `--scopes-fast-modes` | 161 |
| everything in this table together | 220 |

On an older firmware the program is the same, and the tables with the addresses leave nothing in memory. But Canon's free memory begins up to 6 KiB earlier there, and R Mod's part stays where it is, so up to 6 KiB more are gone. The numbers of your image stand in its `build.json`: `bytes_reserved` and `remaining_user_bytes`.

**Beside it:** an extra inside R Mod needs no agreement, the linker gives it its own place. Do not use memory window 2 between `+0x60000` and `+0xE2000`, also not in playback.

### 8.5 Buttons and touch

All of this belongs to `--quick-row` and to the live picture of a movie, except the row with the page for a number. Every other key is always Canon's. Keys come to R Mod in two ways: through the hook of the GUI events, before Canon sees them, or as an event to our own dialog, after Canon has handed them out.

| What | Name in the code | When it is taken | What Canon still gets |
| --- | --- | --- | --- |
| Depth-of-field button, held for a second | `DOF_BUTTON` | Never: its state is only read | Everything. It does its usual work while it opens the row |
| SET (`10`, let go `11`) or Magnify (`28`, `29`), held for a second; through the hook | `QUICK_CODE_SET`, `QUICK_CODE_MAGNIFY` | Only when chosen as the button of the row in the menu, only over the live picture of a movie, and not while a clip begins or ends | A short press, when the button is let go instead of when it is pressed. A long press never, and also none when the picture or the recording has changed while it was down |
| Joystick (`118` let go, `119` to `126` the directions, `127` pressed) and SET (`10`, `11`); through the hook | `STICK_FREE`, `STICK_FIRST`, `STICK_PRESSED`, `QUICK_CODE_SET` | While a row or the panel is open **in the viewfinder** with nothing over it, and not while a clip begins or ends. A key that went down before stays Canon's until it is let go, and one of ours stays ours | On the rear screen everything. In the viewfinder a new press when six events are waiting already |
| Dials (`0x81C` to `0x821`, `0x824` and `0x825`); through our dialog | `live_dial()` | As the row before | On the rear screen everything. In the viewfinder a step when eight are waiting already |
| Touches `0xBF` to `0xCF`; through the hook | `TOUCH_FIRST`, `TOUCH_LAST` | Only a finger that goes down on a field of ours on the rear screen: the symbol or X, the row, the panel, a diagram while its place is free, or with `Tap on Scope` while the panel is not open | Every other contact from its beginning to its end. The first finger decides; a second one ends the gesture and changes no owner |
| The dials, SET (`0x83C`), the cross keys and the joystick (pressed: `0x816`) | `EVENT_STICK_PRESSED`, `EVENT_SET`, `live_dial()` | On the page for a number (`--video-menu`), which is a page of Canon's menu. On the two pages with tabs only the two dials at the top: the main dial, `0x824` and `0x825`, and quick control dial 2, `0x820` and `0x821` | Everything else on these pages |
| Canon's key MENU (`12`, `13`) | `KEY_MENU` | Not taken but sent: the button `Menu` of the row presses it for the user, while no clip runs | It opens its menu |

What the row has taken is seen neither by Canon nor by `--screenshot`. The key of the screenshot, RATE, is never taken.

While a clip runs the row works as well, and its button `Menu` opens the panel. On the rear screen the panel takes only the fingers on itself, and every touch beside it is Canon's; in the viewfinder it takes the keys of the table. The hint in the viewfinder takes no key.

**Beside it:** a mod that reads the depth-of-field button acts at the same time as the row. The user can choose another button in the menu, or a mod takes a key that is not in this table. A mod that wants SET, Magnify or the joystick from Canon's events should look at them behind `quick_touch_take()`, as the screenshot does.

### 8.6 Canon's menus and dialogs

| What | Name in the code | Option | What changes | Somebody else has it |
| --- | --- | --- | --- | --- |
| Entry "Manual/software URL" (`0xB9`, text `0x150A`) | `MENU_ENTRY_MANUAL_URL`, `TEXT_ID_MANUAL_URL` | `--scopes` without `--video-menu` | Name and action: SET chooses the diagram. The page of Canon's cannot be reached | `--shutter-count` shows its number here: the build is refused |
| Entry "Certification Logo Display" (`0x7C`, text `0x0899`) | `MENU_ENTRY_CERTIFICATION_LOGO`, `TEXT_ID_CERTIFICATION_LOGO` | the same, with framing lines | Name and action: SET switches the lines | As the row before |
| Entry "Battery info." (`0x71`, text `0x0947`) | `MENU_ENTRY_BATTERY_INFO`, `TEXT_ID_BATTERY_INFO` | `--video-menu`; the two entries above are not taken then, and show the numbers of `--shutter-count` if that is built | Name "Assistance Functions", and SET opens the pages of the video tools | Not noticed beyond the hooks of 8.1 |
| Canon's table of 621 dialogs | `DIALOG_TABLE`, `live_table` | `--false-color-key`, `--video-menu` | Replaced by a copy with our dialogs behind Canon's, see below | A table that is neither Canon's nor ours is left alone. Then there is no key, page or row until it is gone |
| Canon's histogram | `HISTOGRAM_SHOW`, `canon_histogram.c` | `--video-menu` | Hidden while a diagram is shown over the live picture, unless the user has chosen otherwise, and shown again a fifth of a second after it. It can go up to 3 seconds before the diagram comes | Not noticed when another mod hides it too |

A dialog is known by its number, the place in that table. Canon's come first, and how many there are depends on the firmware. Ours follow in this order. The first number is kept for the key also when it is not built; a page of the menu has a number only when its tool is in the image, so with fewer options the later numbers move up:

| Dialogs | Number with firmware 2.2.1 | On other firmwares |
| --- | --- | --- |
| Canon's own | 1 to 621 | 621 on 2.2.0; 609 on 2.1.0; 608 on 2.0.0, 1.9.0 and 1.8.1 |
| Key to the colors | 622 | The first behind Canon's |
| Pages of the menu: 6 at least, 16 with everything built | 623 to 638 | Behind it |
| Quick row, panel and hint, one dialog for the three | 639 | Behind the pages |

**Beside it:** take another entry of the menu, and do not write `DIALOG_TABLE`: a third table there makes all dialogs of the video tools go. An option of R Mod adds its dialog to `live_table` instead (`LIVE_DIALOGS` in `live_dialog.h`).

### 8.7 Tasks, timers and time

| What | Name in the code | Option | How much, and when | Somebody else |
| --- | --- | --- | --- | --- |
| R Mod's worker, one task with priority 19 | `sound_worker_entry`, `SOUND_WORKER_POLL_MS` | all | Every 20 ms, one tool after the other. The other extras run on it too | A long step of one extra makes all others late; nobody measures that |
| The change of the worker to core 1 and back | `TASK_TO_CORE` | `--scopes`, `--scopes-fast-modes` | For each call of the waveform unit, because Canon closes the unit there. In the fast modes once for a count, and for each look before one | When the worker is not on core 1 it does not call, and asks again |
| Interrupts of one core off | `waveform_driver.c`, `level_ranges_driver.c`, `single_pass_door_driver.c` | `--scopes` and `--scopes-fast-modes` on core 1, `--false-color` on core 0 | For one question and one call, or one look at the registers. The longest measured time on core 1 stands in microseconds as `T` in the row `R5SC` of Canon's log, see [3.2](#32-what-protects-shared-data) | - |
| One semaphore of Canon's, `SinglePass` | `door_wake` | `--scopes-fast-modes` | Made before the first count and kept until power off. It wakes the worker when a unit has finished | When Canon has none left there is no count, and the next try asks again |
| Canon's GUI timers, 30 for the whole camera | `GUI_TIMER`, `TIMERS_FOR_CANON` | `--false-color-key`, `--video-menu`, `--quick-row` | One for each request to Canon's GUI task, for 10 ms | R Mod takes one only while more than eight are free, and else asks again later. It keeps none back: somebody else can take them in the same moment. One timer more than there are stops the camera, so another mod has to count them too |

Processor time per second as a whole was not measured. Known from the code: the histogram is made at most 12 times a second; the CIE diagram and the diagrams in playback are made once for a picture, with 8 ms of each tick at most, 4 ms while a clip runs. The fast modes make about 12 diagrams a second. The time of Attack and Persistence is measured in the camera; no number is known here.

### 8.8 Files on the card

| File | Name in the code | Option | When it is written | Somebody else |
| --- | --- | --- | --- | --- |
| `B:/RMODTOOL.CFG`, 512 bytes | `VIDEO_FILE_PATH` | `--scopes` | When the menu, the page or the quick row closes, or two seconds after a change while it stays open; not while a clip runs or a photo is in work | A file with another form or checksum does not count and is written over at the next change |
| `B:/RMODCOPY.CFG`, 512 bytes | `VIDEO_COPY_PATH` | `--scopes` without `--video-menu` | At the same time, with the same choice. While the first file is good, the copy is written first and read again. It counts when there is no good first file | As the row before |
| `B:/RMODTOO2.CFG`, 512 bytes | `VIDEO_FILE_PATH_2` | `--video-menu` | At the same time, with the same content. Both are read first; the one that is worth less is written first and read again, then the other. So one good file is there at every moment | As the row before |

A file that is there but cannot be read is not written over at once: R Mod asks for it again, once a second, four times when the other file has settings, else for half a minute. After that a change of the user is written over it too. Only when both files are there and neither can be read, nothing is written. What can get lost by that stands in [4.8](#48-a-tap-in-the-quick-row).

Of the 512 bytes the settings use the beginning; the enumeration in `video_settings.h` says which byte is which. The last ones are `VIDEO_SET_SCOPE_TAP` (49, a tap changes the size), `VIDEO_SET_QUICK_BUTTON` (50, the button of the row), `VIDEO_SET_QUICK_HINT` (51) and `VIDEO_SET_MENU_COLOUR` (52, the color of the pages). There is room for 64, and behind them stand the typed numbers of the framing lines. New settings go to the end, and a number is never used again. Bytes that an image does not know are kept. Other files of R Mod: `RMOD.CFG` (`--crop-ratio`) and the folder `DCIM/R5SHOTS` (`--screenshot`).

### 8.9 Canon's words that are written

These words of Canon's own memory are changed directly. Everything else goes through Canon's functions or is only read.

| Word | Option | What is written, and when | Put back |
| --- | --- | --- | --- |
| `LIVE_PARAMETERS`, `+0x5C` | `--scopes` | At the opening of the live view the answer of the hook, 1 or 0; a 1 becomes 0 once the unit is open, so that Canon does not wait for it at every picture | No: 0 is what Canon would have there |
| `DIALOG_TABLE` | `--false-color-key`, `--video-menu` | The address of our table, before the first dialog | No, until power off |
| `GUI_COLOURS`, six places | `--false-color-key` | Our colors, see 8.3 | No |
| `DRAW_FRAME_CANVAS`, behind it the palettes | framing lines with `--video-menu` | Two entries, see 8.3 | No |
| `DRAW_FRAME_REQUEST` | framing lines, `--video-menu` | 1: Canon draws its AF frames again | Canon sets it to 0 |
| `MENU_COLOURS` | `--video-menu` | The number of a menu function of the group that the row `Menu Color` names, `0xAE` for orange, while our pages are open. Written again before each page is made and at each key, because Canon's menu behind the pages writes its own (1, red) when a page goes | Yes, if our number still stands there |

The registers of the hardware that the fast modes write stand in `single_pass_canon.h`.

### 8.10 Where two features can meet

| Place | Who | What happens today |
| --- | --- | --- |
| Menu text, `HOOK_MENU_TEXT` | `--scopes` and `--shutter-count` | The build refuses both, unless `--video-menu` is there too: then the hook of the video tools goes on to that of the shutter count. The XPan crop uses this place too, but the video tools are in another profile |
| GUI events, `HOOK_GUI_EVENT` | `--quick-row` and `--screenshot` | Both fit. Only the hook of the screenshot is put in, and it asks the quick row first. The screenshot does not see what the row takes |
| Counter and interrupt `0x1C5` | `--scopes` and `--scopes-fast-modes` | Handled: each looks at who has it, and Canon's opening takes it back |
| Copy channel `1` | `--cie-diagram`, `--playback-scopes`, `--scopes-fast-modes` | They run on the same worker, so never at the same moment. Nobody else uses it in normal use, see 8.2 |
| Range 0 of the level unit | `--false-color` and Canon's highlight alert | Handled: R Mod waits while it is in use |
| Maps and layer of the waveform | `--scopes` and `--histogram`, `--cie-diagram`, `--playback-scopes` | Handled: one of the two ways has them at a time (see [6](#6-map-memory)) |
| SET or Magnify as the button of the row; SET and joystick in the viewfinder | `--quick-row` and any mod that acts on this key | A mod behind the hook sees the short press only at the release, and a long one never |
| Maps in window 2, layer number `998`, objects 9 and 10 | the video tools and any other mod | Nobody checks the first two. For the objects see 8.3 |

**What the build checks.** `feature_contract.py` compares the places of all hooks of an image. Two that overlap end the build with "overlapping feature hook owners". There is also a limit of 44 hooks, or 47 with `--screenshot`. `config/features.json` names options that need each other or exclude each other. For everything else in this chapter (channels, interrupts, palette entries, keys, files, dialog numbers, written words) there is no check: two options that want the same one are built without a word.

[^diagrams]: Diagrams: GPL-2.0-or-later, as the rest of the project.
