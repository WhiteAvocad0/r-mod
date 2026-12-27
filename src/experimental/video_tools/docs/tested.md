# Video tools: test results

This page lists the unit tests and camera tests of the video tools, their results, and what is still open. **Unit test** means the C code on a PC, with mocks of Canon's functions, and **camera test** means an EOS R5.

| Chapter | What you find there |
| --- | --- |
| [1. How the camera test works](#1-how-the-camera-test-works) | Camera, firmware, state of the code, and when a mode counts as good |
| [2. Features](#2-features) | Each tool: unit tests, camera test, what is open |
| [3. Movie modes](#3-movie-modes) | 16 modes and what worked in each |
| [4. Speed and processor time](#4-speed-and-processor-time) | New diagrams a second, and what they cost |
| [5. Firmware versions](#5-firmware-versions) | Which version was tested, which are prepared, which are left out |
| [6. Earlier states of the code](#6-earlier-states-of-the-code) | Longer clips, more closings of the live view, normal use |
| [7. Not tested on a camera](#7-not-tested-on-a-camera) | What nobody has seen yet |

## 1. How the camera test works

| | |
| --- | --- |
| Camera | one Canon EOS R5, firmware `2.2.1`, video system NTSC |
| Code | all options of the video tools, with `--scopes-fast-modes`. An earlier state of this code; after it the main dial, the color of the open tab in the menu and the measurement of the CIE diagram were repaired. The camera has not run these repairs yet |
| Test | a program in the image itself. It sets each mode, presses the keys, reads what is on the screen and writes a log. It is not part of R Mod |

In each movie mode it shows the waveform, the RGB parade and the vectorscope one after the other: 10 seconds in standby and 15 seconds while a clip is recorded. False color is on the whole time, the framing lines while the waveform is there. Then it closes and opens the live view 8 times. A mode is good when each tool was on the screen for the time asked for, new diagrams kept coming, the clip was recorded and ended, and the diagram came back each time the live view was reopened. Histogram and CIE diagram have a test of their own and do not count for it.

The test counts diagrams; it does not judge whether they are right. That is compared in the unit tests.

## 2. Features

The unit tests are 1,528 test cases in 91 files. [What they try for each C file, and how much of the code has to be run](../tests/README.md#what-is-tested-and-how) stands beside them; the coverage of each file is in the summary of the GitHub job `video-tools-unit-tests`. The numbers of the modes are those of [chapter 3](#3-movie-modes). The results are those of the run of chapter 1; what was seen with an earlier state of the code is named so and stands in [chapter 6](#6-earlier-states-of-the-code).

| Feature | Unit test cases (PC) | Edge cases among them | Camera test: checked | Camera test: result | Still open |
| --- | ---: | --- | --- | --- | --- |
| **Waveform, RGB parade, vectorscope** | 168 | each function of Canon's fails once; each value read from Canon wrong, then right again; the live view ends at any moment | in the 14 modes that use the unit directly | **passed**, 14 of 14, with clips of 15 seconds; clips up to 4 minutes with an earlier state of the code | clips over 4 minutes |
| **The same in 8K MP4 and fast 4K** | 329 | each signal of the hardware missing, late or twice; Canon takes a part during a count | modes 14 and 15 | **passed**, 2 of 2 | HDR movies in these modes |
| **Spot, Select Line, Attack, Persistence, PQ and zebra lines** | 109 | first and last line of each movie size; each digit at 0 and 9; all 256 counts | Select Line; time with Attack `Max` and Persistence `Long` | **passed** | spot; PQ and zebra lines; the page for the line number |
| **Histogram, CIE, playback** | 187 | codes 0 and 1023; images of 128 and 4096 lines; another picture during a count | live view in modes 1, 5, 6, 14, 15, in 5 and 6 (Canon Log 3, HDR PQ) in standby only; playback: five diagrams over the start image of a clip, next image, INFO page | **passed** but for CIE and recording in mode 15 | CIE in 4K 120p (no diagram came; repaired since, new run open), histogram while recording there; photos and a paused clip in playback (not tested); CIE colors against a reference |
| **False color and its key** | 73 | curves against their published formulas; six ranges and the numbers beside them | false color in all 16 modes | **passed**, 16 of 16 | the key; levels against a gray card |
| **Framing lines** | 105 | each choice beside its ends; odd and even sizes; pictures of one point | all 16 modes | **passed**, 16 of 16 | aspect ratios of photos |
| **Menu pages, settings on the card** | 225 | files of 0, 511, 512 and 513 bytes; power lost between any two calls | the pages, opened with the camera's buttons | **failed, repaired since:** the main dial did not change the tab | a new run with the repair; all pages |
| **Quick row, panel, dragging a diagram** | 278 | edges of each button; five fingers; key releases that are lost | SET or Magnify as its button; joystick in the viewfinder | SET, joystick **passed**; Magnify **not known:** a fault of the test itself | Magnify, with the test corrected; touch by an automatic test; the panel in a clip |
| **Dialogs over the picture, Canon's histogram** | 54 | 8/9 and 30/31 free timers; a dialog table that Canon puts back | only as part of the others | – | – |

**Open** is what failed, could not be judged or did not run. The two repairs have unit tests; the camera has not run them yet:

- **Menu pages, failed, repaired since:** the test turned the main dial to change the tab, and the tab did not change. That was a fault of the tools. With an earlier state of the code a person opened and used the pages.
- **Magnify as the button of the quick row, not known:** the step failed by a fault of the test itself. A short press keeps Canon's function (unit tests; on a camera not proven yet).
- **CIE diagram in 4K at 120p, failed:** no measurement was finished within 10 seconds, neither in standby nor while recording. An answer about the live picture that was different for a moment began the measurement anew each time. Repaired since; which answer it is there is not known.
- **Histogram in 4K at 120p while recording, not proven:** new diagrams came, but the test could not read a whole one.
- **Photo and paused clip in playback, not tested:** the test had only the start image of a clip on the screen.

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
| 15 | 4K 17:9 | 120p † | MP4 | normal | normal | yes | yes | yes | standby | **open** | yes | yes | yes | 8 of 8 | good, but for histogram and CIE |
| 16 | 8K 17:9 | 30p | RAW | normal | normal | yes | yes | yes | – | – | yes | yes | yes | 8 of 8 | good |

**yes**: shown the whole time asked for, in standby and while recording. **standby**: shown in standby, while recording not checked, in mode 15 not proven. **open**: no diagram came in the test; repaired since, not yet shown on a camera. **–**: not checked in this mode. **†**: with `--scopes-fast-modes`. **Clip**: recorded for 15 seconds and ended by the test. **Live view reopened**: how often the diagram came back after the live view was closed and opened, 4 times through playback and 4 times through another movie mode.

- **Sizes:** Full HD is 1920 x 1080, 4K is 3840 x 2160 (16:9) or 4096 x 2160 (17:9), 8K is 8192 x 4320. HQ is Canon's 4K from the whole 8K sensor. On a camera set to PAL the rates are 25p, 50p and 100p.
- **Clips:** the length of the files was not compared in this run; [an earlier one](#6-earlier-states-of-the-code) did that.
- **After the live view was closed** the diagram was back within 1.4 to 2.0 seconds, the time for Canon's screens included.
- No opening of the waveform unit was refused, and no fault was counted.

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
- Clips longer than 4 minutes. Nobody has looked at the pictures of the clips one by one.
- Accuracy against a gray card, color bars or an external monitor.
- What the column "Still open" of [chapter 2](#2-features) names.
