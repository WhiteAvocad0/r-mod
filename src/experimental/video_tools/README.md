# Video tools

Waveform, RGB parade, vectorscope, histogram, CIE diagram, false color and markers over the live picture of the EOS R5, and the diagrams in playback too. They are on the camera's own screens and never in the recording. Each is an option of a build and off by default.

**User guide:** [English](docs/user-guide.md) · [简体中文](docs/user-guide.zh_CN.md) · [Español](docs/user-guide.es.md) · [Deutsch](docs/user-guide.de.md) · [Français](docs/user-guide.fr.md)

| Chapter | What you find there |
| --- | --- |
| [The tools](#the-tools) | Each tool, its build option, and what does the work |
| [Requirements and safety](#requirements-and-safety) | Camera, firmware, risks |
| [Beside other mods](#beside-other-mods) | What the tools take of the camera, for authors of other mods |
| [Build and test](#build-and-test) | The commands |
| [Folders](#folders) | Where the code, tools, tests and documents are |
| [Documents](#documents) | Files, architecture, tests, options, porting |

![Live picture with a waveform, framing lines and the button of the quick row](docs/images/overview.jpg)

## The tools

| Tool | Build option | Who does the work |
| --- | --- | --- |
| Waveform, RGB parade, vectorscope | `--scopes` | **Camera hardware** counts the picture, the processor adds lines and numbers |
| The same diagrams in 8K MP4 and in 4K at 100p and 120p | `--scopes-fast-modes` | **Camera hardware** counts a small copy of the picture about 12 times a second, the processor adds the spot and makes the diagram of a single line |
| Histogram, larger than Canon's | `--histogram` | Canon counts, the processor draws |
| CIE diagram: which colors the picture has | `--cie-diagram` | Processor, from the lines of one picture |
| The chosen diagram over a photo or a clip that stands in playback | `--playback-scopes` | Processor, from the lines of the image |
| False color | `--false-color` | **Camera hardware**, the unit of Canon's zebra |
| Key to the colors | `--false-color-key` | Processor, through Canon's window system |
| Markers: lines, frames and masks for composition | `--marker-lines`, `--marker-frame` | Processor, through Canon's drawing of the AF frames |
| Pages in Canon's menu | `--video-menu` | Processor, through Canon's menus |
| Row of buttons over the live picture, a panel with the settings while a clip runs, moving a diagram by finger | `--quick-row` | Processor, through Canon's window system |

The fast modes, the quick row, the histogram, the CIE diagram and playback need `--video-menu`, which needs `--scopes`. The key needs `--false-color`.

## Requirements and safety

- An original **EOS R5**. Firmware `2.2.1` is the only one on which the tools have run. They can also be built for `2.2.0`, `2.1.0`, `2.0.0`, `1.9.0` and `1.8.1`: prepared, [not run on a camera yet](../../../docs/usage.md#firmware-versions).
- **Movie mode.** Only the markers work for photos as well, and the diagrams in playback for photos and clips.
- **A spare card and a backup of your photos.** This is experimental: it can freeze the camera or lose files on the card. Read [Before you start](../../../README.md#before-you-start) and the [known limits](../../../docs/usage.md#7-disclaimer-known-limits-and-recovery) first.

## Beside other mods

For the author of another mod or of another option of R Mod. This is what the video tools take of the camera, and what the user notices when two mods want the same thing. The complete list, with names, numbers and how each part is given back, is the chapter [What the video tools use of the camera](docs/architecture.md#8-what-the-video-tools-use-of-the-camera). An image without an option takes nothing for it.

| What is taken | When | What the user notices if two mods want it |
| --- | --- | --- |
| Six places in Canon's code (hooks) | From the start on | The build of R Mod stops with an error, or both share the place, as `--quick-row` and `--screenshot` do. R Mod compares these places of Canon's code before it changes them, and does not start when another mod has changed them first. A mod that changes them later is not noticed |
| The waveform unit, its DMA writer and two interrupts | In the live view of a movie | No diagram; the camera and the recording go on |
| In 8K MP4 and in 4K at 100p and 120p: a memory reader, a counter, a writer, and work memory of Canon's | About 12 times a second, for a few milliseconds | The diagram pauses and comes back |
| The level unit of Canon's zebra, ranges 0 to 5 of 8 | While false color is shown | Wrong colors. The zebra has its own two ranges |
| Canon's copy unit, channel 1 | While a CIE diagram or a diagram in playback is made | Both wait for each other; in normal use nobody else copies there |
| 520 KiB of memory for the maps, at a fixed address | Always with `--scopes` | Dirt in the diagram, or damaged data of the other mod. **Nobody checks this** |
| 76 to about 220 KiB of Canon's free memory | From the start on | An option inside R Mod gets its own place. Two separate mods cannot both take the beginning of this memory |
| The depth-of-field button, or SET or Magnify if the user chooses so, held for a second; in the viewfinder also the joystick, the dials and SET | Held: over the live picture of a movie. The others: only while the quick row or its panel is open | The other mod does not see the key, or both act at once |
| Touches on our buttons and on a diagram that can be moved | While they are on the rear screen | The touch does nothing for the other mod |
| The entry "Battery info." of the Setup menu, without `--video-menu` "Manual/software URL" and "Certification Logo Display" | Always | The entry has another name and opens another page |
| Six GUI colors, two entries in the palettes of the AF frames, two marks among them | From their first use until power off | The key to the colors, a dark mask or the mark of a spot is missing or looks different |
| `RMODTOOL.CFG` and `RMODTOO2.CFG` on the card, without `--video-menu` `RMODTOOL.CFG` and `RMODCOPY.CFG` | Written when the menu has closed, or two seconds after a change | The settings are back at their start values |

## Build and test

Run these in the main folder of the repository. An image with all of the tools:

```sh
python3 tools/build.py --profile extras --firmware 2.2.1 \
  --toolchain /path/to/arm-none-eabi-15.2.1/bin \
  --scopes on --video-menu on --quick-row on \
  --histogram on --cie-diagram on --playback-scopes on --scopes-fast-modes on \
  --false-color both --false-color-key on --marker-lines both \
  --output build/r5-video-tools
```

The unit tests of the C code, on a PC, without a camera or its firmware:

```sh
cmake -S src/experimental/video_tools/tests -B build/video-tools-tests
cmake --build build/video-tools-tests --parallel 4
ctest --test-dir build/video-tools-tests --output-on-failure
```

## Folders

```text
video_tools/
├── src/     the code that runs in the camera
├── inc/     the border to the outside: video_tools.h for R Mod's code, *_canon.h for Canon's functions
├── tools/   the build side of each option
├── tests/   the unit tests in GoogleTest
└── docs/    the guide, its images, how these are made, and the pages for developers
```

## Documents

- [Files](docs/files.md): what each source file is for, and which work on the hardware
- [Architecture](docs/architecture.md): parts, dependencies and sequences, as diagrams
- [Unit tests](tests/README.md): how they are built and what they cover
- [Test results](docs/tested.md): what worked on a camera, in which movie modes, and what is open
- [Pictures of the guide](docs/pictures/README.md): the program that makes them, and the license of the stills
- [Options](../../../docs/usage.md#extras-without-xpan---profile-extras): all options of a build, their limits, and what was seen on a camera
- [Porting guide](../../../docs/porting.md): another camera or firmware
- [Porting the video tools to another camera](docs/porting-to-another-camera.md): the order of the work, with the addresses of the EOS R6
