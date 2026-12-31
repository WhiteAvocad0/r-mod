# Video tools: test results

This page lists the unit tests and camera tests of the video tools, their results, and what is still open. **Unit test** means the C code on a PC, with mocks of Canon's functions, and **camera test** means an EOS R5.

| Chapter | What you find there |
| --- | --- |
| [1. How the camera test works](#1-how-the-camera-test-works) | Camera, firmware, state of the code, and when a mode counts as good |
| [2. Features](#2-features) | Each tool: unit tests, camera test, what is open |
| [3. Movie modes](#3-movie-modes) | 16 modes and what worked in each |
| [Long clips](#long-clips) | Three clips of 25, 15 and 5 minutes: the last minutes against the first ones |
| [Movie Digital IS On, and what was open before](#movie-digital-is-on-and-what-was-open-before) | Clips of 5, 3 and 3 minutes with the enlarged picture; tabs, Magnify, CIE in 4K at 120p, playback |
| [Menu colors, sizes and places](#menu-colors-sizes-and-places) | Colors of the pages, words on the button CIE, where each diagram stands, moving one, Digital IS `Enhanced` |
| [Memory of the diagrams, and writing the settings](#memory-of-the-diagrams-and-writing-the-settings) | Whether Canon uses that memory, when Canon's memory lists have the waveform unit, when the settings go to the card |
| [4. Speed and processor time](#4-speed-and-processor-time) | New diagrams a second, and what they cost |
| [5. Firmware versions](#5-firmware-versions) | Which version was tested, which are prepared, which are left out |
| [6. Earlier states of the code](#6-earlier-states-of-the-code) | Longer clips, more closings of the live view, normal use |
| [7. Not tested on a camera](#7-not-tested-on-a-camera) | What nobody has seen yet |

## 1. How the camera test works

| | |
| --- | --- |
| Camera | one Canon EOS R5, firmware `2.2.1`, video system NTSC |
| Code | all options of the video tools, with `--scopes-fast-modes`. An earlier state of this code; after it the main dial, the color of the open tab in the menu and the measurement of the CIE diagram were repaired. The [long clips](#long-clips) and the run with [Movie Digital IS On](#movie-digital-is-on-and-what-was-open-before) have these repairs. The [run after them](#menu-colors-sizes-and-places) has the colors of the menu pages too. Two changes came after all of these: when the settings are written to the card, and that Canon's memory lists have the waveform unit only while it is needed. They have a [run of their own](#memory-of-the-diagrams-and-writing-the-settings), with fewer options |
| Test | a program in the image itself. It sets each mode, presses the keys, reads what is on the screen and writes a log. It is not part of R Mod |

In each movie mode it shows the waveform, the RGB parade and the vectorscope one after the other: 10 seconds in standby and 15 seconds while a clip is recorded. False color is on the whole time, the framing lines while the waveform is there. Then it closes and opens the live view 8 times. A mode is good when each tool was on the screen for the time asked for, new diagrams kept coming, the clip was recorded and ended, and the diagram came back each time the live view was reopened. Histogram and CIE diagram have a test of their own and do not count for it.

The test counts diagrams; it does not judge whether they are right. That is compared in the unit tests.

## 2. Features

The unit tests are 1,556 test cases in 91 files. [What they try for each C file, and how much of the code has to be run](../tests/README.md#what-is-tested-and-how) stands beside them; the coverage of each file is in the summary of the GitHub job `video-tools-unit-tests`. The numbers of the modes are those of [chapter 3](#3-movie-modes). The results are those of the run of chapter 1; what was seen with an earlier state of the code is named so and stands in [chapter 6](#6-earlier-states-of-the-code).

| Feature | Unit test cases (PC) | Edge cases among them | Camera test: checked | Camera test: result | Still open |
| --- | ---: | --- | --- | --- | --- |
| **Waveform, RGB parade, vectorscope** | 172 | each function of Canon's fails once; each value read from Canon wrong, then right again; the live view ends at any moment | in the 14 modes that use the unit directly | **passed**, 14 of 14, with clips of 15 seconds; Full HD with [clips of 25 and 15 minutes](#long-clips); 4K with a [clip of 3 minutes](#movie-digital-is-on-and-what-was-open-before); clips up to 4 minutes in the other modes with an earlier state of the code | clips over 4 minutes in 4K |
| **The same in 8K MP4 and fast 4K** | 329 | each signal of the hardware missing, late or twice; Canon takes a part during a count | modes 14 and 15 | **passed**, 2 of 2; 8K MP4 with a [clip of 5 minutes](#long-clips), waveform | long clips in 4K at 120p |
| **Spot, Select Line, Attack, Persistence, PQ and zebra lines** | 109 | first and last line of each movie size; each digit at 0 and 9; all 256 counts | Select Line; time with Attack `Max` and Persistence `Long`; spot of waveform and vectorscope, a minute each in a [long clip](#long-clips) | **passed**; the spot is [the middle of the picture](#menu-colors-sizes-and-places) | PQ and zebra lines; the page for the line number |
| **Histogram, CIE, playback** | 187 | codes 0 and 1023; images of 128 and 4096 lines; another picture during a count | live view in modes 1, 5, 6, 14, 15, in 5 and 6 (Canon Log 3, HDR PQ) in standby only; playback: five diagrams over the start image of a clip and over a photo, next image, a paused clip, INFO page | **passed**; CIE and recording in mode 15 [after a repair](#movie-digital-is-on-and-what-was-open-before) | CIE colors against a reference; the viewfinder |
| **False color and its key** | 73 | curves against their published formulas; six ranges and the numbers beside them | false color in all 16 modes | **passed**, 16 of 16 | the key; levels against a gray card |
| **Framing lines** | 105 | each choice beside its ends; odd and even sizes; pictures of one point | all 16 modes | **passed**, 16 of 16 | aspect ratios of photos |
| **Menu pages, settings on the card** | 237 | files of 0, 511, 512 and 513 bytes; power lost between any two calls | six pages, opened with the camera's buttons; both dials change the tab; all seven [menu colors](#menu-colors-sizes-and-places); [when the settings are written](#memory-of-the-diagrams-and-writing-the-settings) | **passed** [after a repair](#movie-digital-is-on-and-what-was-open-before) of the main dial | the other pages; REC or a power off in the middle of a write |
| **Quick row, panel, dragging a diagram** | 290 | edges of each button; five fingers; key releases that are lost | SET or Magnify as its button; joystick in the viewfinder; row and panel opened and closed in a [long clip](#long-clips); [dragging](#menu-colors-sizes-and-places): locked, free, beyond the border | **passed**; Magnify [after a repair of the test](#movie-digital-is-on-and-what-was-open-before) | touch by an automatic test |
| **Dialogs over the picture, Canon's histogram** | 54 | 8/9 and 30/31 free timers; a dialog table that Canon puts back | only as part of the others | – | – |

**Open** is what could not be judged or did not run. In the run of chapter 1 five steps failed or could not be judged. All five were tried again in a [later run](#movie-digital-is-on-and-what-was-open-before) and passed, the short press of Magnify in one more:

- **Menu pages:** the main dial did not change the tab. That was a fault of the tools, repaired since.
- **Magnify as the button of the quick row:** the step failed by a fault of the test itself. Repaired, and passed since.
- **CIE diagram in 4K at 120p:** no measurement was finished within 10 seconds. An answer about the live picture that was different for a moment began the measurement anew each time. Repaired since; which answer it is there is not known.
- **Histogram in 4K at 120p while recording:** new diagrams came, but the test could not read a whole one.
- **Photo and paused clip in playback:** the test had only the start image of a clip on the screen.

## 3. Movie modes

| # | Size | Rate | Format | Area | Curve | Waveform | Parade | Vectorscope | Histogram | CIE | False color | Framing lines | Clip | Live view reopened | Result |
| ---: | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | Full HD 16:9 | 30p | MP4 | normal | normal | yes | yes | yes | yes | yes | yes | yes | yes | 8 of 8 | good |
| 2 | Full HD 16:9 | 60p | MP4 | normal | normal | yes | yes | yes | – | – | yes | yes | yes | 8 of 8 | good |
| 3 | Full HD 16:9 | 120p | MP4 | normal | normal | yes | yes | yes | – | – | yes | yes | yes | 8 of 8 | good |
| 4 | Full HD 16:9 | 30p | MP4 | cropped | normal | yes | yes | yes | – | – | yes | yes | yes | 8 of 8 | good |
| 5 | Full HD 16:9 | 30p | MP4 | normal | Canon Log 3 | yes | yes | yes | standby | standby | yes | yes | yes | 8 of 8 | good |
| 6 | Full HD 16:9 | 30p | MP4 | normal | HDR PQ | yes | yes | yes | standby | standby | yes | yes | yes | 8 of 8 | good |
| 7 | Full HD 16:9 | 25p | MP4 | normal | normal | yes | yes | yes | – | – | yes | yes | yes | 8 of 8 | good |
| 8 | 4K 16:9 | 30p | MP4 | normal | normal | yes | yes | yes | – | – | yes | yes | yes | 8 of 8 | good |
| 9 | 4K 16:9 | 60p | MP4 | normal | normal | yes | yes | yes | – | – | yes | yes | yes | 8 of 8 | good |
| 10 | 4K HQ 16:9 | 30p | MP4 | normal | normal | yes | yes | yes | – | – | yes | yes | yes | 8 of 8 | good |
| 11 | 4K 17:9 | 30p | MP4 | normal | normal | yes | yes | yes | – | – | yes | yes | yes | 8 of 8 | good |
| 12 | 4K 17:9 | 60p | MP4 | normal | normal | yes | yes | yes | – | – | yes | yes | yes | 8 of 8 | good |
| 13 | 4K HQ 17:9 | 30p | MP4 | normal | normal | yes | yes | yes | – | – | yes | yes | yes | 8 of 8 | good |
| 14 | 8K 17:9 | 30p † | MP4 | normal | normal | yes | yes | yes | yes | yes | yes | yes | yes | 8 of 8 | good |
| 15 | 4K 17:9 | 120p † | MP4 | normal | normal | yes | yes | yes | yes ‡ | yes ‡ | yes | yes | yes | 8 of 8 | good |
| 16 | 8K 17:9 | 30p | RAW | normal | normal | yes | yes | yes | – | – | yes | yes | yes | 8 of 8 | good |

**yes**: shown the whole time asked for, in standby and while recording. **standby**: shown in standby, while recording not checked. **‡**: failed or not proven in this run, passed in a [later one](#movie-digital-is-on-and-what-was-open-before) with the repaired code. **–**: not checked in this mode. **†**: with `--scopes-fast-modes`. **Clip**: recorded for 15 seconds and ended by the test. **Live view reopened**: how often the diagram came back after the live view was closed and opened, 4 times through playback and 4 times through another movie mode.

- **Sizes:** Full HD is 1920 x 1080, 4K is 3840 x 2160 (16:9) or 4096 x 2160 (17:9), 8K is 8192 x 4320. HQ is Canon's 4K from the whole 8K sensor. On a camera set to PAL the rates are 25p, 50p and 100p.
- **Clips:** the length of the files was not compared in this run; [an earlier one](#6-earlier-states-of-the-code) did that.
- **After the live view was closed** the diagram was back within 1.4 to 2.0 seconds, the time for Canon's screens included.
- No opening of the waveform unit was refused, and no fault was counted.

### Long clips

Do the tools still work after a long time, and does R Mod take more and more memory or time? One start of the camera, three clips one after the other, 45 minutes of recording. Same camera and firmware as in chapter 1, all options, the present state of the code, Movie Digital IS `Off`.

| Clip | Length | What was on the screen | Result |
| --- | ---: | --- | --- |
| **Full HD 16:9 30p, used like a filmer does** | 25 min | waveform for 15 minutes without a change, vectorscope 3, RGB parade 2, waveform 5 | **passed** |
| **Full HD 16:9 30p, all looks** | 15 min | a new one each minute: parade; vectorscope; histogram; CIE; waveform at 2x, at Fullscreen; vectorscope at 2x; waveform on the left, at another place, of a spot; vectorscope of a spot; vectorscope with the quick row opened; parade with the panel opened; YPbPr with a slow trace; waveform at 2x in the viewfinder | **passed**, 15 of 15 |
| **8K 17:9 30p MP4** | 5 min | waveform | **passed** |

| First minutes against the last ones | Full HD, first 5 | Full HD, last 5 | 8K, first | 8K, last |
| --- | ---: | ---: | ---: | ---: |
| New diagrams in this time | 6,009 | 5,999 | 667 | 667 |
| Longest time without a new one | 49 ms | 49 ms | 81 ms | 80 ms |
| R Mod's task for one diagram, average | 1.3 ms | 1.3 ms | 13.8 ms | 13.8 ms |
| Free memory of Canon | 5,830 KB | 5,830 KB | 5,828 KB | 5,828 KB |

- **The files** are as long as the recording, and no picture is missing: 44,974, 26,992 and 9,011 pictures.
- **Temperatures** at the end: 46 °C memory and 48 °C processor after 40 minutes of Full HD, then 65 °C and 58 °C after 5 minutes of 8K. The camera ended no clip by itself.
- **No fault** of the waveform unit was counted, and no opening was refused.
- **Not judged by the test:** whether size, place and spot are right, and what the diagram says. It checks that the right kind of diagram is there and that new ones keep coming; the CIE diagram measures once and then stands.

### Movie Digital IS On, and what was open before

With Movie Digital IS the camera enlarges the picture and shifts it against shake. Do the diagrams run there as well? One start of the camera, 13 minutes, with the setting `On`; the test read it at the begin, after each part and at the end. Same camera and firmware as in chapter 1, all options.

| Clip with Digital IS On | Length | What was on the screen | New diagrams a minute | Longest time without a new one | Result |
| --- | ---: | --- | ---: | ---: | --- |
| **Full HD 16:9 30p** | 5 min | waveform 3 minutes, vectorscope 1, histogram 1 | 1,202 and 1,192, histogram 743 | 47 ms, histogram 80 ms | **passed** |
| **4K 16:9 30p** | 3 min | waveform | 1,202 | 47 ms | **passed** |
| **8K 17:9 30p MP4** | 3 min | waveform | 667 | 82 ms | **passed** |

These are the same numbers as with Digital IS `Off`. No fault was counted, and Canon's free memory was the same in the last minute as in the first one. Temperatures at the end: 55 °C memory, 47 °C processor.

| What was open before | What the test did | Result |
| --- | --- | --- |
| **Tabs of the menu** | quick control dial 2 and the main dial, each in both directions | **passed** |
| **Magnify as the button of the quick row** | held for a second, the row opens; a short press goes on to Canon | **passed**, the short press in one more run: 1x, 6x, 15x and back, and the first step is the same as without R Mod. For that the test set the AF method to 1-point, because Canon does not magnify in face tracking |
| **CIE diagram in 4K 17:9 at 120p** | measured once in standby and once while recording, then again by a press | **passed**, but slow while recording: 1.6 seconds in standby, 4.4 while recording |
| **Histogram in 4K 17:9 at 120p** | standby and recording | **passed**, about 12 new ones a second |
| **Playback, a paused clip** | goes while the clip plays, comes back at the pause | **passed**; waveform there after 0.3 to 0.6 seconds, CIE after 0.4 |
| **Playback, a photo** | waveform, parade, vectorscope, histogram, CIE | **passed**, each within 0.3 to 0.6 seconds |

**Not judged by the test:** whether the diagram shows the enlarged picture or the whole one.

**The files** are as long as the recording, and no picture is missing: 9,010, 5,413 and 5,414 pictures, and 1,734 in the clip in 4K at 120p.

### Menu colors, sizes and places

One more start of the camera, 18 minutes, with Movie Digital IS `On` and for the last clip `Enhanced`. Same camera and firmware, all options.

| Step | What the test did | Result |
| --- | --- | --- |
| **Colors of the menu pages** | changed the tab with both dials, opened four more pages on top of each other and closed them again; read the group of colors of Canon's menu each time | **passed**: orange on every page, Canon's own again after the menu |
| **Row `Menu Color`** | chose each of the seven colors and read the color of the open tab | **passed**, 7 of 7 |
| **Words on the button CIE** | measured twice by a press | **passed**: `Measuring` after 0.1 and 0.3 seconds, `Measure again` when the diagram stood |
| **Size and place** | waveform on the right, on the left, moved, at 2x, at Fullscreen, of a spot; vectorscope at 2x, of a spot; compared where the display shows the diagram with where it should be | **passed**, 8 of 8, to the pixel; the spot is the middle of the picture |
| **Dragging a diagram** | three moves as a finger makes them: with the place locked, free, and beyond the border | **passed**: stays, follows, stops at the border |
| **Clips with Digital IS** | `On`: Full HD 5 minutes, 4K 3, 8K MP4 3; `Enhanced`: Full HD 2 | **passed**; with `Enhanced` 1,202 new diagrams a minute, at most 49 ms without a new one |
| **4K 17:9 at 120p, playback** | histogram and CIE; a paused clip and a photo | **passed** again |

No fault was counted, and no picture is missing in the files: 9,009, 5,413, 5,414 and 3,615 pictures, 1,678 in 4K at 120p. At most 58 °C memory and 50 °C processor.

The fingers came from the test, not from the touch screen. After this run two small things were repaired: the list of `Menu Color` in builds without the quick row, and a tap that waited for a row which was not on the screen. The unit tests cover both.

### Memory of the diagrams, and writing the settings

Three questions, answered in one start of the camera with five short clips. Same camera and firmware as in chapter 1. The build had the diagrams, the menu pages and `--scopes-fast-modes`, but no quick row, histogram, CIE diagram or playback: with `--quick-row` Canon always gets the memory list with the waveform unit, and here the choice of a diagram had to decide.

| Question | What the test did | Result |
| --- | --- | --- |
| **Does Canon use the memory of the diagrams,** `0x60060000` to `0x600E2000`? | all diagrams off since the start; 8K 17:9 30p MP4, 4K 17:9 120p and 4K 16:9 30p, each 15 seconds in standby and 15 seconds in a clip; the whole memory compared 22 times each time, in blocks of 8 KB | **passed**: no block changed, not between the modes either |
| **Do Canon's memory lists have the waveform unit only while a diagram is chosen?** | 4K 16:9 30p: diagram off, on, and off again; each time playback opened and closed, so that Canon loads its lists anew | **passed**: Canon's own list, the one with the unit, Canon's own again. The diagram was there, also in a clip of 10 seconds with 200 new ones, and no fault was counted |
| **When are the settings written?** | one setting changed with the menu page open, just before it closed, and while a clip was recorded; both files read back each time | **passed**: 2.0 seconds after the change, 0.2 seconds after the page had closed, and after the clip but not in it. Both files held the new value |

- **Not seen by this test:** a write of the same content into that memory, or one that is changed back between two looks 0.7 seconds apart.
- **Not pressed:** the test changed the setting through the function behind the row of the menu, not with SET.
- **Not tried:** REC or a power off in the middle of a write. Nor the one file with a copy that a build without the menu pages has.

## 4. Speed and processor time

| # | Mode | New diagrams a second | Longest time without a new one | R Mod's task for one diagram, standby | The same while recording | Longest |
| ---: | --- | ---: | ---: | ---: | ---: | ---: |
| 1 | Full HD 16:9 30p | 20 | 66 ms | 1.2 to 1.8 ms | 1.2 to 1.4 ms | 17.6 ms |
| 2 | Full HD 16:9 60p | 25 | 54 ms | 1.5 to 1.8 ms | 1.7 to 2.0 ms | 6.1 ms |
| 3 | Full HD 16:9 120p | 25 | 67 ms | 1.4 to 1.9 ms | 3.1 to 3.9 ms | 9.9 ms |
| 4 | Full HD 16:9 30p, cropped | 20 | 66 ms | 1.0 to 1.3 ms | 1.0 to 1.3 ms | 3.3 ms |
| 5 | Full HD 16:9 30p, Canon Log 3 | 20 | 64 ms | 1.2 to 1.3 ms | 1.3 to 1.4 ms | 3.2 ms |
| 6 | Full HD 16:9 30p, HDR PQ | 20 | 64 ms | 1.2 to 1.3 ms | 1.3 ms | 3.0 ms |
| 7 | Full HD 16:9 25p | 25 | 47 ms | 1.7 to 1.9 ms | 2.0 to 2.3 ms | 2.6 ms |
| 8 | 4K 16:9 30p | 20 | 65 ms | 1.2 to 1.3 ms | 1.2 to 1.5 ms | 2.9 ms |
| 9 | 4K 16:9 60p | 25 | 53 ms | 1.7 to 2.0 ms | 1.7 to 2.0 ms | 6.6 ms |
| 10 | 4K HQ 16:9 30p | 20 | 71 ms | 1.2 to 1.6 ms | 1.2 to 1.5 ms | 3.7 ms |
| 11 | 4K 17:9 30p | 20 | 68 ms | 1.0 to 1.3 ms | 1.2 to 1.4 ms | 2.9 ms |
| 12 | 4K 17:9 60p | 25 | 54 ms | 1.6 to 1.9 ms | 1.8 to 2.0 ms | 5.4 ms |
| 13 | 4K HQ 17:9 30p | 20 | 64 ms | 1.1 to 1.6 ms | 1.1 to 1.5 ms | 3.7 ms |
| 14 | 8K 17:9 30p | 11 to 12 | 102 ms | 8.7 to 12.3 ms | 9.0 to 14.0 ms | 16.7 ms |
| 15 | 4K 17:9 120p | 9 to 11 | 136 ms | 12.3 to 15.9 ms | 22.7 to 32.4 ms | 39.3 ms |
| 16 | 8K 17:9 30p RAW | 20 | 71 ms | 1.2 to 2.8 ms | 1.3 to 1.5 ms | 18.3 ms |

The times are averages for the waveform, the parade and the vectorscope, from the smallest to the largest of the three; "longest" is one single diagram. Waiting for the hardware is included. In modes 14 and 15 the hardware only counts, and the processor makes the diagram out of the count, so they take longer.

"Longest time without a new one" is counted while one diagram stands on the screen. In modes 14 and 15 it was also counted over the whole test of the mode, with each change of the diagram, both ends of the clip and the reopenings: 660 ms and 480 ms at most.

| Other work, in Full HD | Time |
| --- | --- |
| Attack `Max` and Persistence `Long` | 9.4 ms more for each diagram, 12.4 ms at most |
| Histogram | 3.1 ms for a diagram, about 12 a second |
| CIE diagram | 0.2 s of work for one measurement, in small portions; there after about 0.6 s in standby and 1.0 s while recording; with Canon Log 3 and HDR PQ checked in standby only |
| Diagrams in playback, start image of a clip | there 0.4 to 0.9 s after the choice |
| Interrupts of one core off, for a call of the waveform unit | 0.12 ms at most |

## 5. Firmware versions

| Firmware of the EOS R5 | Options | State |
| --- | --- | --- |
| `2.2.1` | all | **tested** on one camera |
| `2.2.0`, `2.1.0`, `2.0.0`, `1.9.0`, `1.8.1` | all | prepared, not run on a camera yet |
| `1.7.0` and older | none | left out by the builder |

How a version is chosen, and what the camera does with an image for another one: [usage page](../../../../docs/usage.md#firmware-versions).

## 6. Earlier states of the code

These runs are older than the one of [chapter 1](#1-how-the-camera-test-works). They were made with earlier states of the code and were not repeated with the present one.

- **Longer clips.** The code had no menu pages, no quick row and no fast modes yet; same camera model and firmware: one clip in each of the 16 modes, 17.6 minutes in all, the longest 4 minutes. Waveform 9.6 minutes, parade 5.3 and vectorscope 5.3 in the 14 modes that had them then; framing lines 10.2 and false color 11.6 minutes in all 16. No fault, no opening of the unit refused. All files were closed and as long as the recording. Canon's free memory was the same after the clips as before. Highest temperatures: processor 61 °C, memory 60 °C, screen 31 °C.
- **Closings of the live view.** 16 in each mode, 256 in all, all good, and the camera never stopped.
- **Normal use by a person.** Diagrams, menu pages, quick row, a dragged diagram, the sizes Normal, 2x and Fullscreen, and images with spot and Select Line. They worked, but were not checked one by one.

## 7. Not tested on a camera

- Every firmware but `2.2.1`, and every other model.
- 4K at 100p, 4K cropped, ALL-I, IPB Light, HDR movies, and Canon Log 3 or HDR PQ in 4K and 8K.
- Whether the diagram shows the picture as Movie Digital IS enlarges it, or the whole one. The diagrams ran with `On` and `Enhanced`, but nobody has compared them.
- Clips longer than 25 minutes in Full HD and 5 minutes in 8K MP4. In the other modes the longest clip had 4 minutes, and most were shorter. Nobody has looked at the pictures of the clips one by one.
- The memory of the diagrams in other modes than 8K MP4 at 30p, 4K at 120p and 4K at 30p, and Canon's memory lists with a change of the choice in other modes than 4K at 30p.
- REC or a power off in the middle of a write of the settings, and the file of a build without the menu pages.
- Accuracy against a gray card, color bars or an external monitor.
- What the column "Still open" of [chapter 2](#2-features) names.
