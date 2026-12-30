# Pictures of the user guide

The program in this folder makes all files in [images](../images). It takes the rows, buttons, lines, places and limits from the C files of the video tools, so the pictures show what the code does.

| Chapter | What you find there |
| --- | --- |
| [Make the pictures](#make-the-pictures) | The command, and when it is needed |
| [How a diagram is calculated](#how-a-diagram-is-calculated) | From a still to the trace |
| [Add a picture](#add-a-picture) | One function, no words in it, a caption with number and license |
| [Translate a change of the guide](#translate-a-change-of-the-guide) | What the test wants to see |
| [Stills: origin and license](#stills-origin-and-license) | The four images in the folder stills |

## Make the pictures

```sh
python3 src/experimental/video_tools/docs/pictures                  # all of them
python3 src/experimental/video_tools/docs/pictures gain waveform    # only these
```

It needs Python and a C compiler. Run it after a change of a menu row, a button, a line or a limit; `tests/test_video_guide.py` fails until the files are up to date.

## How a diagram is calculated

1. `scenes.py` reads a still and turns it into linear light. A gray card, or another area with a known level, sets exposure and white balance.
2. `frame.c` makes a frame of 2048 x 1080 points with 10 bits: exposure in stops, sensor noise, clipping, tone curve. The noise also fills the gaps between the 8 bit levels of a still.
3. `frame.c` counts every point by the rule of the waveform unit. `camera.py` hands the result to the C files of the video tools, which add the trace settings and the scale. The histogram, the CIE diagram and the diagrams in playback are counted by the C files themselves, and they also draw the markers.
4. `pictures.py` puts frame, diagram, buttons and menu pages together, at the places that the C files name.

The tone curve of the normal picture is not Canon's, which is not published. It is the curve of ITU-R BT.709 with a shoulder. HDR PQ is the curve of SMPTE ST 2084, up to the usual clipping level of the camera. The color bars and the wall have no still; they are calculated.

## Add a picture

- Write a function with `@picture` in `pictures.py`, run the program, and use the file in the guide. A new page with rows in the menu gets its picture by itself.
- One set of pictures serves all languages. Only words that stand on the camera's screen may be in a picture. Marks such as A or 1 lead to the caption.
- Right below each picture of the guide stands its caption with the next number, and a footnote that names the license: `**Figure 1.** What it shows.[^scenes]`. The footnote is `[^scenes]` for a picture with one of the four stills, `[^drawings]` for all others. The numbers are the same in all languages.

## Translate a change of the guide

The English guide comes first. Each chapter of a translation begins with a note such as `<!-- en: 1a2b3c4d -->`, the checksum of the English chapter from which it was made. After a change of the English text, `tests/test_video_guide.py` names the chapters that have to follow, and the new checksum. Write it only when the chapter was looked through.

## Stills: origin and license

| File | Shows |
| --- | --- |
| `stills/interview.jpg` | Interview set with a gray card and a practical |
| `stills/skin-tones.jpg` | Three people with light, medium and dark skin |
| `stills/night.jpg` | Courtyard at night with small lights |
| `stills/green-screen.jpg` | Green cloth, lit unevenly |

**AI-generated with OpenAI image generation** in December 2026, for this guide. They show no real persons and no real places. They were cropped to 16:9 and saved as JPEG without metadata. Gray card and light in them are not measured values; the program sets the levels.

**License of the four stills:** dedicated to the public domain under [CC0 1.0 Universal](https://creativecommons.org/publicdomain/zero/1.0/) (`CC0-1.0`). The program and the finished pictures in `images` are `GPL-2.0-or-later`, like the rest of the module.

A new still has to be a baseline JPEG file with 4:4:4 colors.
