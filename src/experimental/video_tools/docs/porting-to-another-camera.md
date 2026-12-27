# Porting the video tools to another camera

This page is for somebody who wants to bring the video tools to another EOS R camera and has such a camera at hand. For the **EOS R6 with firmware 1.9.0** the first part of the work is done: a list of the addresses in Canon's firmware, and of what is different there. The page says what has to change in the code, what the list has and what is missing, and in which order a port goes on from there, so that the camera finds its way back to Canon's firmware at each step.

> [!WARNING]
> **The EOS R6 is not supported. Nothing described here has ever run on one.** All of it was read in Canon's firmware on a PC; what is only concluded from that is marked *concluded*. An image for the EOS R5 must never be used on another camera, whatever version the camera shows: the R5 and the R6 both have a firmware 1.9.0, and they are different programs. What can happen then stands in the [porting guide](../../../../docs/porting.md#newer-firmware-and-other-cameras).

| Chapter | What you find there |
| --- | --- |
| [1. Only one movie mode would show a diagram](#1-only-one-movie-mode-would-show-a-diagram) | The size of the picture, and each place in the code that knows only the sizes of the EOS R5 |
| [2. The smaller screens](#2-the-smaller-screens) | Rear screen and viewfinder, and what depends on their size |
| [3. Two hooks with other bytes, one not found yet](#3-two-hooks-with-other-bytes-one-not-found-yet) | Where Canon's code under a hook is not the same |
| [4. What the EOS R6 does not have](#4-what-the-eos-r6-does-not-have) | What a port leaves out |
| [5. Other numbers in the code](#5-other-numbers-in-the-code) | Dialogs, pictures and settings with another number |
| [6. What is done for the EOS R6](#6-what-is-done-for-the-eos-r6) | How many addresses are found and open, and what does not exist yet |
| [7. The three files with the addresses](#7-the-three-files-with-the-addresses) | How to read them, how to fill in what is open |
| [8. The order of a port](#8-the-order-of-a-port) | Ten steps, each with its proof and its way back |
| [Step a: copy of the firmware](#step-a-copy-of-the-firmware) | The dump of your own camera, and is it the right version |
| [Step b: boot loader and way back](#step-b-boot-loader-and-way-back) | Canon's firmware starts, whatever is wrong with R Mod |
| [Step c: a build that only starts](#step-c-a-build-that-only-starts) | R Mod is in memory and does nothing |
| [Step d: framing lines](#step-d-framing-lines) | The first thing on the screen, by software |
| [Step e: false color](#step-e-false-color) | The first unit of the hardware |
| [Step f: waveform unit](#step-f-waveform-unit) | Read, open, then one diagram |
| [Step g: pages in Canon's menu](#step-g-pages-in-canons-menu) | The settings |
| [Step h: quick row](#step-h-quick-row) | Buttons over the live picture |
| [Step i: the other movie modes](#step-i-the-other-movie-modes) | Each size, rate and curve |
| [Step j: long test](#step-j-long-test) | Heat, recording, many changes |
| [9. Tests on the computer](#9-tests-on-the-computer) | What to run after which change |
| [10. What only a camera can prove](#10-what-only-a-camera-can-prove) | Where a test on the computer says nothing |
| [11. The same way for another model](#11-the-same-way-for-another-model) | Models with and without the waveform unit |

## 1. Only one movie mode would show a diagram

**The waveform, the parade and the vectorscope accept only a live picture that is 2048 or 4096 points wide. The EOS R6 gives 1920 or 3840 in every movie mode but one.** So without a change of the code only 4K without crop would show a diagram. In all other modes the unit is opened together with the live view, but R Mod makes no diagram with it, and the log gives the reason (row `R5SC`, `W=6`).

| Movie mode | Picture on the EOS R6 | On the EOS R5 |
| --- | --- | --- |
| 4K | 4096 x 2160 | 4096 x 2160 |
| 4K with crop | 3840 x 2160 | 4096 x 2160 |
| Full HD, also 100p and 120p, with crop, and HDR movie | 1920 x 1080 | 2048 x 1080, in some modes 1920 x 1080 |

*Concluded:* the sizes stand in Canon's table of the live view modes. That the waveform unit gets the picture in this size was so on the EOS R5; no R6 has shown it.

**The way out:** the unit can widen the picture by itself, 1920 to 2048 and 3840 to 4096; the height stays. This was read in Canon's code and not tried with R Mod. **The check for known sizes has to stay:** with a width that the unit cannot make, Canon's function stops the camera. These are the places in `src/experimental/video_tools/src`:

| Place | What it does today | What a port needs there |
| --- | --- | --- |
| `scopes_plan.c`, `scopes_plan_make()` | refuses each size but 2048 x 1080 and 4096 x 2160. Then it gives the unit the same size twice: `area[2]` and `[3]` is the picture that goes in, `area[4]` and `[5]` the one that is counted | accept 1920 x 1080 and 3840 x 2160 too, by name and nothing between. The picture goes in with its own width, and 2048 or 4096 is counted |
| `scopes_look.c`, `spot()`, with `SCOPES_SPOT_...` in `scopes.h` | the edges of the Spot are columns of a picture 2048 wide, twice as much when `area[2]` is larger than 2048 | first find out on the camera whether the unit takes the edges before or after the widening. If before: columns for 1920 and 3840, or the Spot is not in the middle. The question "larger than 2048" gives the right answer for 3840 too |
| `scopes_marks.c`, `look()` | draws the square of the Spot at the same part of the picture, from the same numbers | the same columns as the unit, or square and trace do not belong together |
| `waveform_driver.c`, where it reads `LIVE_PICTURE_SIZE` | hands the width and height of the live picture on | nothing; read here which size the camera really gives in each mode |
| `scopes.c`, where a changed size makes a new plan | compares the size with the one before | nothing |
| `video_number_page.c`, `video_movie_lines()` | the number of lines for each size of a movie, for Select Line | the heights are the same, so nothing but the place of the setting ([chapter 5](#5-other-numbers-in-the-code)) |

The histogram, the CIE diagram and the diagrams in playback are counted by the processor and do not ask for this size. What they need of the screens stands in [chapter 2](#2-the-smaller-screens).

The tests of these files hold the two sizes too; new sizes get tests of their own beside them, with a width that has to be refused (1919, 1921, 2047).

## 2. The smaller screens

| | EOS R6 | EOS R5 |
| --- | --- | --- |
| Rear screen | 900 x 600 | 1024 x 682 |
| Live picture of a movie on it | 900 x 506, from line 47 on | 1024 x 576, from line 53 on |
| Viewfinder | 1280 x 960 | 1600 x 1200 |
| Live picture of a movie in it | 1280 x 720, or 1124 x 632 from 78, 164 on | the smaller one: 1408 x 792 from 96, 204 on |

Canon's menu counts 720 x 480 steps on the rear screen of both cameras, so pages and buttons there should fit. This depends on the size in points:

| Place | What it holds | Without a change |
| --- | --- | --- |
| `markers.c`, `REAR_WIDTH` and `FINDER_WIDTH` | 1024 and 1600, to tell the two displays from HDMI | no framing lines at all. `markers_plan.c` itself takes the size from the camera |
| `scopes_plan.c`, `SCREEN_WIDTH`, `PICTURE_TOP`, `PICTURE_LINES`, `FREE_AT_RIGHT` | the place of a diagram in a build without the menu | the diagram stands 124 points too far to the right, over Canon's symbols |
| `scopes_look.c`, the table `displays`, and `FREE_LEFT` to `FREE_BOTTOM` | the free columns beside Canon's symbols and the middle of the picture, for both displays, and the limits for a moved diagram | diagrams at a wrong place, partly outside |
| `scopes_look.c`, `waveform_enlarge` | Fullscreen makes the waveform 1024 points wide | **it does not fit on 900 points;** it needs another enlargement or a part of the map. The 512 lines of Fullscreen, of the vectorscope too (`vector_enlarge`), are more than the 506 of the picture. In the viewfinder both fit |
| `scopes_marks.c`, `REAR_WIDTH` and `FINDER_WIDTH` | as in `markers.c` | no square for the Spot and no line for Select Line |
| `quick_drag.c`, `ACROSS`, `DOWN`, `POINTS_ACROSS`, `POINTS_DOWN` | the factors between 1024 x 682 points and the steps of a finger | a moved diagram does not follow the finger |
| `quick_row_items.c`, `FINDER_...`, `quick_hint.c` and `video_panel.h` | places of the buttons, of the hint and of the panel in the viewfinder, in 720 x 540 steps | should fit; look at them on the camera |
| `live_picture.c`, the table `displays` | how large the copy of the live picture in memory can be, for the CIE diagram | on the rear screen the copy of a movie has 1024 x 576 points on the EOS R6 too. The width of the copy for the viewfinder has to be read there; with another one than 1600 or 1408 there is no CIE diagram |

On the EOS R5 a waveform of half the width had narrow gaps when it began at a multiple of 8 columns. Look for them again on the other screen.

## 3. Two hooks with other bytes, one not found yet

At a hook, R Mod takes the place of a few bytes of Canon's, and compares them first. Six of the seven hooks of the video tools have their place on the EOS R6, in functions with the same steps. Nobody has looked for the seventh yet. Four have the same bytes: `HOOK_WAVEFORM_OPEN`, `HOOK_MENU_START`, `HOOK_GUI_EVENT` and `HOOK_MENU_TEXT`. Two have not, because the same step reaches another address. These two and the seventh:

| Hook | On the EOS R6 | What a port needs |
| --- | --- | --- |
| `HOOK_DRAW_FRAME`, the loop that draws the AF frames | `0xE0808B7E`, 10 bytes | its bytes as `BYTES_DRAW_FRAME`, from your own dump; `markers_hook.S` does Canon's steps again behind the hook, so compare them there too |
| `HOOK_MEMORY_LISTS`, the word with the address of Canon's lists of memory users | `0xE04A4154`, 4 bytes | the address that stands there, and the checksum over the lists. Their content is the same, but `memory_right_driver.c` has to find it so on your camera |
| `HOOK_LISTS_LOAD`, where Canon gives these lists to the hardware | open, 8 bytes | its place and its bytes. On the EOS R5 with `2.2.1` it stands `0x140` before `HOOK_MEMORY_LISTS`; the function has the number of the lists in `r4` and the list for window 2 in `r6` there, which `memory_right_hook.S` needs |

## 4. What the EOS R6 does not have

| Not there | What it means for a port |
| --- | --- |
| 8K, 4K at 100p and 120p, 17:9 | leave out what is only for them. The live view has one picture in every mode, `LIVE_PATH` is 0 or 1 |
| a live view with two outputs, and the word `LIVE_PORT_USE` that Canon keeps for it | the option `--scopes-fast-modes` has nothing to do there, so leave it out: `FAST_MODES_KNOWN` and `MEMORY_AREA_LAST_REGION` stay `OPEN`. The list keeps its other addresses, for a port to a similar camera that has such a live view |
| `AUDIO_ICU_CACHE` and `AUDIO_AK_PARAMETERS` | the EOS R5 has two ways to give out sound, the EOS R6 one, with `AUDIO_VAIF_PARAMETERS`. `src/r5_221/audio.S` asks for these words before it plays a sound, so this question has to go for the R6. The video tools do not need them |

HDR movie is a case of its own: nobody has looked at a diagram there, on either camera.

## 5. Other numbers in the code

What has a name is in the files of the next chapters. These are no addresses, but numbers of dialogs and pictures and places in Canon's settings. They are others on the EOS R6. Each has a name, and the list of the EOS R6 holds its number.

| What | EOS R6 | EOS R5 | Name |
| --- | --- | --- | --- |
| dialogs that Canon has; those of R Mod come behind them | 592 | 621 | `DIALOG_COUNT` |
| page of the menu that is copied (Zebra settings) | 258 | 272 | `DIALOG_MENU_PAGE` |
| page with a number of three digits | 490 | 511 | `DIALOG_NUMBER_PAGE` |
| page with a line of text | 565 | 592 | `DIALOG_LINE_PAGE` |
| pictures: symbol, cross | `0x622`, `0x74E` | `0x623`, `0x750` | `PICTURE_HISTOGRAM`, `PICTURE_CLOSE` |
| setting: size of the movie | `+0xF5C` | `+0xF60` | `SETTING_MOVIE_SIZE` |
| setting: only basic displays | `+0x1084` | `+0x1088` | `SETTING_ALWAYS_BASIC` |
| setting: Canon's zebra | `+0x2168` | `+0x216C` | `SETTING_ZEBRA` |

**Same number on both cameras, but written in the code,** so compare them once: the mode dial at `+0x1F8` and the choice of movies at `+0x214` (`markers.c`, `false_color.c`, `scopes_view.c`), the kind of Canon's histogram at `+0x520` (`counted_histogram.c`; *concluded*, as Canon's settings are the same up to about `+0xF00`), and the dialog of the histogram, 66 (`live_dialog.h`), from which R Mod's own dialogs are made.

Canon's block of settings is 4 bytes shorter from about `+0xF00` on. The entries of the menu, their texts and the codes of a finger have the same numbers.

**The same on both:** the waveform unit with its driver, all registers that the video tools use, the layer of the AF frames, the free part of memory for the maps (`SCOPE_MAPS`), and the size of Canon's free memory. That the unit is in the chip and counts is *concluded*; Canon's own firmware never switches it on, as on the EOS R5.

## 6. What is done for the EOS R6

| File | Found |
| --- | --- |
| `config/firmware/r6/1.9.0.json` | 328 of 346 numbers, 105 of 283 places of regions, 0 of 423 checksums |
| `config/boot_loader/r6/0.21.json` | 9 of 9 numbers, 2 of 7 places of regions, 0 of 7 checksums |
| `config/camera/r6.json` | the number of the model; its place is expected where the R5 has it, and has to be read in a dump |

- **All numbers that the video tools need on this camera are there,** but for the hook `HOOK_LISTS_LOAD`, the bytes at the hooks, the branches of the start and the checksum over Canon's lists of memory users. These come from your own dump.
- **All places of the regions that the video tools compare are there,** and nearly all of the start code. Open are those of the other options, and 150 of the 158 regions that each build of `extras` compares, most of them for the page tables and the XPan crop. A port first finds out which of these it needs.
- **No checksum is there.** They are made from a dump of your own camera ([next chapter](#7-the-three-files-with-the-addresses)).
- **Not there at all:** code for the R6, a build for it, a test on one. The way back to Canon's firmware is found in this boot loader on a PC, but nobody has tried it on an R6: see [step b](#step-b-boot-loader-and-way-back).

## 7. The three files with the addresses

| File | What it holds |
| --- | --- |
| [`config/firmware/r6/1.9.0.json`](../../../../config/firmware/r6/1.9.0.json) | functions, data and hooks in Canon's main program, and the parts of its code that are compared at the start |
| [`config/boot_loader/r6/0.21.json`](../../../../config/boot_loader/r6/0.21.json) | the same for the boot loader, and under `compared` what it has in common with the one of the R5 |
| [`config/camera/r6.json`](../../../../config/camera/r6.json) | Canon's number of the model, which tells a dump of this camera from others |

They have the form of the files of the EOS R5, which the [porting guide](../../../../docs/porting.md#2-another-firmware-version-of-the-eos-r5) explains key by key, and the same tool completes them. As long as they are only a list, two things are different:

- **`status` is `addresses only, no support`.** The builder stops at a file with this field, and it uses only the folder `r5`. It refuses `--firmware r6`. The version alone does not help: `--firmware 1.9.0` means the one of the EOS R5.
- **What is not known is `OPEN`,** and `why` says what is missing. A checksum has no `why`: each comes from a dump of your own camera. Never put a guess there, and never the number of the R5: a wrong address is called as if it were right, and the camera stops or worse.

**First see whether the list is the one for your camera.** This reads your dump, which stays on your computer, and prints three numbers:

```sh
python3 -c "import struct, sys, zlib; r = open(sys.argv[1], 'rb').read(); p = r[0x100000:0x140000]; print(*('0x%08X' % n for n in (sum(struct.unpack('<65536I', p)) & 0xFFFFFFFF, zlib.crc32(p), zlib.crc32(r[:0x100000]))))" /path/to/your-dump.bin
```

The first one has to be `FIRMWARE_SUM` of the list. If it is another one, no number in the list can be used for your camera. The second one is the `program_crc32` for the firmware, the third one that for the boot loader.

**When all that you need is found, the list becomes a file as those of the R5.** This is part of [step c](#step-c-a-build-that-only-starts):

1. Enter the two `program_crc32`, the `model_address` and the numbers from your dump. Write `0x00000000` for each checksum; the tool puts in the right ones.
2. Take out each row that is still `OPEN`, and `shutter_count_mechanical_english`, which `not_yet` explains. When a chosen option needs a row that is missing, the builder names it.
3. Give `CAMIF_PREPARE` another kind in `config/canon_names.tsv`. It is the only number of the list that has the kind `fixed` and is not the one of the R5, so the tool refuses it until then. With the new kind, every boot loader file of the R5 needs the number too. Then run `python3 tools/canon_names.py`, and after it `python3 tools/firmware_tables.py config/boot_loader/r5/*.json`: it gives the files their new checksum, without which the builder refuses them as damaged. Name all of them in this one command. One alone is refused, because the others are checked with it and still have the old checksum.
4. Take `status` and `why` out of all three files, and run the tool on them together, because each needs the others. Then let it make the checksums from your dump, one file after the other:

```sh
python3 tools/firmware_tables.py config/firmware/r6/1.9.0.json config/boot_loader/r6/0.21.json config/camera/r6.json
python3 tools/firmware_tables.py --rom /path/to/your-dump.bin config/firmware/r6/1.9.0.json
python3 tools/firmware_tables.py --rom /path/to/your-dump.bin config/boot_loader/r6/0.21.json
```

The tool stops when the dump is not the one of `program_crc32`, and when Canon's bytes at a hook are not the expected ones. The first sentence that it writes into each file of a firmware or a boot loader is a fixed text in `ABOUT` in `tools/firmware_tables.py` and says EOS R5 for every camera. A port has to give it the name of the camera there, so that the files of the R5 keep theirs. After all that the builder still makes images for the R5 only, until it learns the second camera in step c.

`RESIDENT_BASE` is not an address of Canon but the choice of R Mod: the first place in the free memory that has the same distance to a border of 16 KiB as on the R5, which the tool asks for.

**To fill in an open number,** find the function in your dump by what it does: which functions it calls, which texts it prints to Canon's log, which registers it uses. The names and what they mean stand in [`config/canon_names.tsv`](../../../../config/canon_names.tsv), the use of the most important ones in the [address list](../../../../docs/addresses.md). Then compare its arguments with the header `..._canon.h` that declares it ([list of the headers](files.md#4-headers-of-the-border-in-inc)): the same name with one more argument is another function.

## 8. The order of a port

Each step needs the one before it. **Go on only when the proof of a step is there on your camera,** and keep the last good image: it is the way back when the next one fails.

| Step | What is new | Proof |
| --- | --- | --- |
| a | nothing runs | two copies of the firmware are equal, and their checksum is the one in the file |
| b | code before Canon's start | Canon's firmware starts with an image that refuses itself on purpose |
| c | R Mod stays in memory | the camera works as always, and Canon's log has the row of R Mod |
| d | software draws | lines over the live picture |
| e | a unit that Canon uses itself | colors come and go with Canon's zebra |
| f | a unit that Canon never opens on this model | one diagram, then opening and closing many times |
| g | Canon's menu | settings are kept after power off |
| h | fingers and keys | each button works, and Canon's touch works beside it |
| i | other paths of the live view | a diagram, or a sentence that says why there is none |
| j | time | a long clip without a fault |

**The way back for all steps:** switch the camera off, take the battery out if the switch does nothing, take the card out, start without it. All that R Mod changes is in memory, so without the card the camera is a plain Canon camera. This was seen on an EOS R5; on another model it is an expectation until step b has shown it. Use a card without anything of value, and no other card in the camera. Do the first tries in photo mode with the lens cap on and the battery full, and never in a job.

### Step a: copy of the firmware

- **What to do:** read [the rules of the porting guide](../../../../docs/porting.md#1-required-target-specific-evidence-for-a-new-port) first. Make a copy of the firmware of your own camera, with `SaveAllRomImageToFile()` as with [Copy camera firmware (optional)](../../../../docs/gui.md#testing-on-another-camera) in the test mode of the app. Do it twice. The copy stays on your computer: never upload it, and take none from somebody else.
- **How you see that it works:** both copies are equal. The version in the camera's menu is the one of the file, and the sum of the copy is `FIRMWARE_SUM` of the list ([chapter 7](#7-the-three-files-with-the-addresses)). The builder refuses the copy with `firmware signature mismatch: expected ..., got ...`, or because its length is another one; that is right, and stays so until step c. The app keeps a copy from another camera without a check. Read in the copy whether the number of the model stands at `0xE3FF9014`.
- **Files:** only `config/camera`, `config/firmware` and `config/boot_loader`.
- **Way back:** nothing was changed in the camera but the setting for the script, which is on the card.

### Step b: boot loader and way back

This is the most important step. A fault later costs a restart; without a way back it costs a dark screen that says nothing.

- **What to do:** Canon's boot loader reads `autoexec.bin` and jumps to it. When R Mod does not want to run, it has to hand over to Canon's firmware as the boot loader would have done: start address for the second core, programs of the CamIF processor, jump. Compare each of these places with your dump. Then build an image that expects a wrong checksum of the firmware on purpose, so that it always takes this way.
- **What is known of the EOS R6:** its boot loader 0.21 hands over in the same way. The function that `CAMIF_PREPARE` calls is the same as in the EOS R5, but its six calls go to other distances, so it has a checksum of its own in `canon_start.c`. With it the code finds every place in this boot loader on a PC; *concluded*: Canon's firmware starts there. Nobody has tried it on an EOS R6, so this step still needs the test below. The code for the screen is another one too: leave the message at the start out until the rest works.
- **How you see that it works:** first on the computer: `canon_start.c` looks for the known steps of the boot loader by itself, and `tests/test_canon_start.py` shows how to call it on a boot loader. It has to find each place exactly once in yours. Then on the camera: with this image Canon's firmware starts as without a card. Take ten photos and a clip, switch off and on ten times.
- **Files:** `src/r5_221/canon_start.c` and `.h` (the way back), `src/r5_221/handoff.S` (what runs first), `src/r5_221/start_message.c` (the message on the screen; it borrows steps of the boot loader and shows nothing when they are not the known ones), `config/boot_loader/r6/0.21.json`.
- **Way back:** card out, battery out. If the camera does not start without the card, stop here and do nothing more.
- BootDisk is a lasting setting of the camera. How it is switched on, and that switching it off was not tried on other models, stands in the [guide for testers](../../../../docs/test-your-camera.md#what-a-test-is-today).

### Step c: a build that only starts

- **What to do:** now the builder has to learn a second camera. Today it knows one: `CAMERA` in `tools/firmware_tables.py`, the start code in `src/r5_221` and the contracts in `config` are for the EOS R5. Names of the kind `fixed` in `config/canon_names.tsv` have the same number on all firmwares of the R5 and are compiled into the code; one that differs on your camera needs another kind. Only when no number is open that this image needs, and all are compared with your own dump, does the file of your firmware become a real one: without `status`, with the fields of the R5 files, written by `tools/firmware_tables.py`. Leave the lists of all other cameras as they are.
- The image has the start code, the changed page tables and the worker, but no option that draws or hooks the live view. R Mod takes its memory from Canon's free memory: read there how much your camera really has left, in photo and in movie mode.
- **How you see that it works:** everything on the camera works as before, and the log of the start has its row ([how to read it](../../../../docs/addresses.md)). Then the opposite: change the checksum of one compared region in the file, run `python3 tools/firmware_tables.py FILE`, so that the file itself counts as whole, build again, and see that the image refuses itself and Canon's firmware starts.
- **Files:** `src/r5_221`, `src/experimental/xpan/resident` (`boot_mmu.c`, `handoff.S`), `src/experimental/xpan/root_plan.c` and `multi_plan.c` (page tables), `config/firmware.json`, `config/target_contract.json`, `config/xpan_target_contract.json`, `config/region_checksums.json`, `tools/build.py`, `tools/no_dump.py`.
- **Way back:** the image of step b.

### Step d: framing lines

- **Why first:** no unit of the hardware is touched. Canon's own task draws the lines on the layer of the AF frames, so a fault is seen as a wrong line.
- **What to do:** build with `--marker-lines center`, look, then `both` and `--marker-frame`. First the widths of [chapter 2](#2-the-smaller-screens), or there are no lines at all, and the bytes of [`HOOK_DRAW_FRAME`](#3-two-hooks-with-other-bytes-one-not-found-yet).
- **How you see that it works:** the cross is on the middle of the picture in each ratio of photos, in movies, on the rear screen and in the viewfinder. The AF frames still come and go. Nothing is in the photo or in the clip.
- **Files:** `markers.c`, `markers_plan.c`, `markers_hook.S`, `tools/markers.py` with `markers-hooks.json`.
- **Way back:** the image of step c.

### Step e: false color

- **Careful:** a unit of a display that is off must not be read or written; that stops the camera. `level_ranges_driver.c` asks `DISPLAY_BLOCK` first, on the core that switches the displays off, with the interrupts off for that moment. Compare in your dump which core this is before you read anything, and read only through the functions of this file.
- **What to do:** first only read: `LEVEL_UNIT` and its eight ranges, with Canon's zebra off, with Zebra 1, Zebra 2 and both. Two of the ranges have to change as on the EOS R5, six have to be free. Only then let the image write the free ones.
- **How you see that it works:** with Canon's zebra on, the colors are over the live picture of a movie; with the zebra off, and in the menu and in playback, they are gone and the ranges are as Canon had them. Film a gray card and compare the levels.
- **Files:** `level_ranges_driver.c` (the only one that works on the unit), `false_color.c`, `false_color_levels.c`, for the key `false_color_key.c` and `live_dialog*.c`, `live_table.c`; `tools/false_color.py`, `tools/false_color_key.py` and their `-guards.json`.
- **Way back:** Canon's zebra off, which takes the colors away; then the image of step d.

### Step f: waveform unit

This is the most dangerous step: **a unit without power must not be read or written, or the camera stops at once.** Do it in three parts, with an image of its own for each.

1. **Read the gate values.** The table `conditions` in `waveform_open_driver.c` says what has to stand in memory before the unit may be opened: Canon's parameters of the live view, the users of the units before it, the two interrupts and their receivers. An image that only writes these values to Canon's log, and opens nothing, shows them on your camera: in photo mode, in movie mode, while recording, after playback. **A value that differs from the table is a finding to be understood, not a line to be deleted.** It reads words in memory only and no register of the unit.
2. **Open the unit** together with the live view and close it with it, without a diagram. `memory_right_driver.c` needs Canon's lists of memory users with their known checksum; on another camera find out first which memory window is free there, and whether `SCOPE_MAPS` is unused in every mode. **Proof:** the live view comes up, row `R5SC` in the log says that the unit was opened with it ([meaning of the row](../../../../docs/addresses.md#14-waveform-and-vectorscope-opt-in---scopes)), and fifty changes between live view, menu and playback pass without a fault.
3. **One diagram:** the waveform, in 4K without crop, the only mode with a picture size that R Mod knows ([chapter 1](#1-only-one-movie-mode-would-show-a-diagram)). **Proof:** with the lens cap on the trace is at the bottom, at a white wall it is at one height and climbs with the exposure, and a dark edge at the left of the picture is at the left of the diagram. Then the parade and the vectorscope.

- **Keep the rule about the cores:** the question whether the unit is open and the call to it stand together on the core that closes it. On the EOS R5 this is core 1. A call to a closed unit stops the camera, so look up on your camera which task closes it.
- **Files:** the four drivers `waveform_open_driver.c`, `memory_right_driver.c`, `waveform_driver.c`, `waveform_layer_driver.c`; `waveform_open_hook.S`, `scopes.c`, `scopes_view.c`, `scopes_plan.c`, `scopes_canon.h`; `tools/scopes.py` with `scopes-hooks.json`.
- **Way back:** an image without `--scopes`, the one of step e; if the camera stops, battery and card out first. Do not rely on the entry Off in the menu: right after the start the choice is not read yet, and in a build with the quick row the unit is opened all the same.

### Step g: pages in Canon's menu

- **What to do:** first the entry with a new name that switches a tool, without a page. Then the first page. Its rows are copied in the camera from descriptions of Canon's (`DIALOG_MENU_PAGE`); compare the numbers of [chapter 5](#5-other-numbers-in-the-code) first. When the pages work, build the diagrams that the processor counts, one after the other: `--histogram`, `--cie-diagram`, `--playback-scopes`. They open no unit, but they read Canon's pictures from memory and use the maps and the layer of step f.
- **How you see that it works:** each row opens, each value is taken and is there after power off, MENU goes back to the right place, and all other pages of Canon's menu are as before. Try it with the keys, the dials and the finger, in two languages of the camera. The histogram has the form of Canon's own.
- **Files:** `video_menu.c`, `video_menu_hook.S`, `video_page.c`, `video_page_form.c`, `video_rows.c`, `video_number_page.c`, `video_number_form.c`, `video_marker_numbers.c`, `video_settings_file.c`, `canon_histogram.c`; `tools/video_menu.py`, `tools/video_page.py` and `video-menu-guards.json`. For the counted diagrams: `counted.c` and `counted_*.c`, `live_picture.c`, `playback_picture.c`, `picture_lines_driver.c` (the one that uses a unit, Canon's copy unit), `tools/counted.py`.
- **Way back:** delete the two settings files on the card, `RMODTOOL.CFG` and `RMODTOO2.CFG`; the tools then start with their first values. Then the image of step f.

### Step h: quick row

- **What to do:** find out which keys your camera has. The EOS R6 is another body than the R5, so a key that opens the row on the R5 may have another number or not exist.
- **How you see that it works:** each button does what it says with the finger and with the keys, the diagram follows the finger, and a tap beside the row still sets Canon's AF point. A moved diagram needs the factors of [chapter 2](#2-the-smaller-screens).
- **Files:** `quick_row.c`, `quick_row_items.c`, `quick_touch.c`, `quick_touch_hook.S`, `quick_keys.c`, `quick_menu.c`, `quick_line.c`, `quick_drag.c`, `quick_tap.c`, `quick_hold.c`, `quick_hint.c`, `video_panel.c`, `video_panel_lines.c`, `video_panel_go.c`; `tools/quick_row.py` with `quick-row-hooks.json` and `quick-row-guards.json`.
- **Way back:** build without `--quick-row`.

### Step i: the other movie modes

- **What to do:** only now the changes of [chapter 1](#1-only-one-movie-mode-would-show-a-diagram) for 1920 and 3840, one width after the other. Then go through every size, frame rate and picture curve that your camera has, also with HDMI connected, with the picture magnified, and in the viewfinder.
- **How you see that it works:** in each mode there is either a diagram or a name of the entry that says why not. Never a black live view, never an old diagram that stands still.
- **Files:** `waveform_open_driver.c`, `scopes_plan.c` (sizes of the picture), `scopes_view.c`.
- **Way back:** a mode that is not understood stays closed: add it to the refused ones, with its reason.

### Step j: long test

- **What to do:** record for as long as the camera allows, with the diagram on, in the mode with the highest data rate and in the one you use most. Change between modes, menu, playback and standby in between, and let the camera get warm.
- **How you see that it works:** the clips play to the end and have no gaps, no row in the log names a fault that did not end by itself, the diagram is still moving at the end, and Canon's warning of heat comes no earlier than without R Mod.
- **Way back:** as in all steps. A fault that comes only sometimes is still a fault: find it before the port is offered to others.

## 9. Tests on the computer

They need neither a dump nor a camera, and no result of them says that a port works.

| After a change in | Run |
| --- | --- |
| one of the three files | `python3 -m unittest tests.test_firmware_tables tests.test_canon_names`, and `python3 tools/firmware_tables.py --check` when they have no `status` any more |
| start code or way back | `python3 -m unittest tests.test_canon_start tests.test_start_message tests.test_no_dump` |
| framing lines, false color | `python3 -m unittest tests.test_markers tests.test_false_color tests.test_false_color_key` |
| waveform unit, menu, quick row | `python3 -m unittest tests.test_scopes tests.test_single_pass tests.test_counted tests.test_video_menu tests.test_video_page tests.test_quick_row` and the [unit tests in C++](../tests/README.md) |
| anything, before a request | all tests: `python3 -m unittest discover -s tests` |

**The images for the EOS R5 have to stay as they are.** Build one before and one after your change and compare them. Only these may differ: the checksum of the tools, which the image has in its log in one long and several short places, and every checksum that is made over it. In every image that is the one at its end. An image with tables for several firmwares also has two at the end of the start part, and the ones in the head and at the end of its table of firmwares.

A change that only another camera needs belongs into files of that camera or behind a number with a name, never into an `if` in a file that the R5 uses too.

## 10. What only a camera can prove

- that the way back starts Canon's firmware, and that the camera starts without the card afterwards;
- that a unit has power when it is opened: in Canon's code this can only be concluded;
- the gate values of step f, the free memory of step c, and that nobody else uses the memory of the diagrams;
- the size of the picture that the unit gets in each movie mode, and that it widens 1920 and 3840;
- how long a call to the unit takes, and that no picture of the live view or of a clip is lost;
- colors, places on the display, keys and touch;
- heat, long recording, and faults that come only sometimes.

Write down for each proof the model, the firmware, the image and what was seen. "Built without an error" is no proof.

## 11. The same way for another model

The same ten steps hold for every model. What changes is where the work is.

| Model | Waveform unit | What is different for a port |
| --- | --- | --- |
| EOS R5 C, R3, R6 Mark III | driver found, as on the EOS R5 | a list of addresses of its own, then steps a to j. The boot loader of the R3 hands over to Canon's firmware in another way, so step b is new start code there |
| EOS R6 Mark II, R7, R8, R10, R50, R50 V | assumed missing: Canon's functions for it are empty | steps a to e, g and h, with new start code. Step f would need a program that counts the points of each live picture itself, which costs processor time all the while. R Mod counts itself only for the histogram, the CIE diagram and the diagrams in playback |
| EOS R1, R5 Mark II and others | not known | first look whether the unit and its functions are there |

Where this was read stands in the [table of the models](../../../../docs/porting.md#which-models-have-a-waveform-unit). A new model gets folders of its own beside `r5` and `r6`, first as a list with the same `status`: the refusal in the builder then holds for it without any other change.
