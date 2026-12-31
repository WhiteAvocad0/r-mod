# Calm Edges (`--calm-edges`)

When you film in the hand with a wide lens, the middle of the picture is calm but the edges and corners can wobble. Calm Edges makes that less. It is a first prototype for the EOS R5 with firmware `2.2.1`, for lenses from 14 to 50 mm. It is off by default.

| Chapter | What you find there |
| --- | --- |
| [Use it](#use-it) | how to build it, how to switch it, what the camera says |
| [What it changes](#what-it-changes) | why the edges wobble, and the difference to Canon's own Digital IS |
| [Compare it with Canon](#compare-it-with-canon---calm-edges-log) | the test log: how it works, what is in the file and what is not |
| [Limits](#limits) | what it cannot do, and what has not been tried |

How it works inside, what was measured, and the tests: [technical report](report.md).

## Use it

```sh
python3 tools/build.py --profile extras \
  --calm-edges on \
  --toolchain /path/to/arm-none-eabi-15.2.1/bin \
  --output build/r5-calm-edges
```

It works with the other options of `extras`, not together with XPan or custom sounds.

**Calm Edges is a choice of its own beside Canon's.** `Off`, `On` and `Enhanced` stay as Canon made them. You find it in movie mode at four places:

- In the menu row **Digital IS**, as the fourth line `Calm Edges` below `Enhanced`. In some languages Canon's help below the list is longer; there the list still shows three lines, and you scroll down to the fourth.
- In the quick control (**Q**), as the fourth button of Digital IS. Its symbol is Canon's hand and camera with four corners around them.
- On the black overview page with all settings, at the entry Digital IS: with the dial, or with SET in the page behind it, which has a button for each choice.
- Behind the **M-Fn** button, as the fourth symbol of Digital IS. For that, Digital IS has to be one of the settings of this button for movies: menu **Customize buttons**, M-Fn.

Photo mode has only `Off` and `On`, as before; your choice comes back with movie mode. It is also there after power off: a small file on the SD card keeps it, `CALMEDGE.CFG`. Without the file, or with a damaged one, you have Canon's `Enhanced`. Canon's own setting stands on `Enhanced` while Calm Edges is chosen, so without the card the camera has Canon's `Enhanced`.

In a build with `--calm-edges on`, nothing is calculated for the movie pictures while `Off`, `On` or `Enhanced` is chosen.

A line over the live picture says for five seconds what is going on, after you choose `Calm Edges` and when something changes. It is not in the clip. It does not show in menus, and not while an HDMI cable is in.

| Line | Meaning |
| --- | --- |
| `Calm Edges on` | RF35mm F1.8, whose strength was measured |
| `Calm Edges on (calculated)` | another lens from 14 to 50 mm; its strength was worked out on a computer |
| `Calm Edges off: below 14 mm`, `above 50 mm` | you get Canon's own Enhanced |
| `Calm Edges off:` and a reason | the same, for example `IS switch of lens is off`, `A fisheye bends lines`, `Not in this movie mode` |

## What it changes

- **Lens and sensor hold the middle of the picture.** When the camera turns, the edges of a wide picture move further than the middle, and no shift of lens or sensor can cure that.
- **Canon's Digital IS on `Enhanced` bends each picture against it.** But it uses the angle that also steers the sensor, and that angle runs back when the sensor nears the end of its travel. Then the edges move.
- **Calm Edges only changes how far each picture is bent.** Canon describes each movie picture with 12 numbers. R Mod works out two of them by itself, the bending left/right and up/down.

| | Canon's Enhanced | Calm Edges |
| --- | --- | --- |
| Angle it follows | the one that also steers the sensor | its own, added up from the turning rate |
| Back to straight | much quicker in a pan or near the end of the sensor's travel | equally slow, 0.08 Hz; quicker only near the furthest bend |
| Wanted turns | the angle is forgotten faster | taken off first: partly from 5°/s, wholly from 10°/s |
| Furthest bend | 2.8° at 35 mm, then a hard stop | 4.8° with the RF35mm F1.8; with every other lens no further than Canon. It slows down before it |
| Strength | full | 0.7 for the RF35mm F1.8, 0.8 from 14 to 28 mm, falling to 0.5 at 50 mm |

Crop, shift and roll of the picture, the motors of lens and sensor and all stored settings stay Canon's. With a value that is missing or cannot be right, the picture gets Canon's own numbers. The corners of each picture are checked, so that no empty edge shows.

## Compare it with Canon (`--calm-edges log`)

With this build the clips that you make while Calm Edges is chosen take turns: the first one after the start has **Canon's** picture, the next one Calm Edges, and so on. The line says before each clip which one comes (`Next clip: Canon, Calm Edges off`). The choice stays the same for a whole clip.

After each clip the camera writes a small text file to the SD card: `CEDGE001.CSV`, `CEDGE002.CSV` and so on. **Leave the camera on, and wait with the next clip, until it says `Log saved`.** It keeps the first 1560 pictures of a clip, 52 seconds at 30 pictures a second and 26 at 60. A clip that is too short (less than a second) or whose log could not be saved does not use up its turn. An older file is never written over.

The clips are counted from the start of the camera, and the line and the file name the number:

| Line | Meaning |
| --- | --- |
| `Log saved: CEDGE001.CSV, clip 1` | all of it is on the card |
| `No log, clip 2` | this clip began before the log of the one before was saved, so it gets none. The one before is still saved, after this clip |
| `No log for 2 clips, the last is clip 5` | the same for several clips, begun while the line said something else |
| `No log, too short, clip 3` | less than a second |
| `Log not saved:` and a reason, `clip 4` | for example `SD card taken out` |
| `Log waits: no SD card` | put a card in, and it is saved |

For a good comparison film the same movement twice, 15 to 25 seconds each, with something far away in the picture: hold still, turn slowly, turn fast, walk a few steps. Keep a zoom lens at the same focal length for both clips, for example at 15 mm. Leave Canon's **Distortion correction** on `Enable`. **Wait for `Log saved` after each clip,** and leave the camera on until then.

**Look at the clips, too:** the file holds the movement and the bending, not the picture. With a lens that nobody has tried, compare the corners and straight lines near the edge in both clips.

**In the file:** version of R Mod, camera model and firmware, Canon's number of the lens model, focal length, stabilizer of the lens (on, off, none), movie mode of the clip and the one before it (of the standby, when the camera changes it at REC), movie cropping, size of the picture, limits and strength; whether this REC changed the movie mode (none, accepted, refused or waiting), and when and why Calm Edges had to begin anew the last time. For each picture: time from the begin of the clip, turning rate, angle of the stabilizer, share of the body, position of the stabilizer in the lens, Canon's bending and ours, which one is in the picture, and why. And for developers: the number of the clip since the start of the camera, the time from picture to picture before and in the clip, how long the calculation took at most, for how many pictures it took more than 200 µs, how long after the angle the last word was ready at the latest, how much stack Canon's task had left, how many seconds before the clip Calm Edges started, and whether the camera has slept since then. After a new start, also after an auto power off, the number of the clip begins at 1 again.

**Not in the file:** serial numbers, names, position, network data, date and time of day, file names of photos and clips, factory adjustment of the camera, pictures or sound. It is plain text; look into it before you send it to anybody.

The build with `--calm-edges on` writes no log and never takes turns.

## Limits

- **Experimental.** It ran on one R5 with one lens, the RF35mm F1.8, in 4K and 4K HQ at 30 and in 4K and Full HD at 60 pictures a second; the code of this version ran once, in Full HD at 60; [what was tried, step by step](report.md#8-tests-over-the-whole-development). Waking up from sleep during use has not been tried.
- **No lens wider than 35 mm has been tried.** For all other lenses the strength is only calculated. So with them no picture is bent further than Canon's own limit for that focal length, for example 4.0° at 15 mm and 3.4° at 24 mm. The check of the corners knows how much room the picture has, but not how the lens draws its corners.
- **Not everywhere in the camera:** the display on top of the camera shows Enhanced also for Calm Edges, and so does the crossed sign while the stabilizer switch is off. The page behind the overview has no help text for Calm Edges.
- The choice goes to the card half a second after the last change. Without power before that, you have the choice of before. When a clip begins just while it is written, that goes on after the clip; without power before its end the camera starts with Canon's `Enhanced`.
- **The price:** straight lines at the edge lean a little more while you turn, at most 0.9° (Canon 0.5°), in fast tilts 1.6° (Canon 1.0°). Shortly after a quick turn back the edges are no calmer than with Canon, sometimes less. In medium turns, 14 to 20°/s, it is nearly level with Canon.
- Worked out on a computer, not filmed: in a slow pan of about 5°/s a little more of a small shake can be left than with Canon, and walking with 14 to 16 mm may be less calm.
- Firmware `2.2.1` only. The builder refuses other versions, because Canon's code and the memory of the motion sensors have not been compared there.
- Up to 60 pictures a second, not in high frame rate movies. Not with fisheye lenses, tilt-shift lenses, lenses for 3D, and lenses that correct the edges by themselves.
- **Test log:** do not change the SD card while the camera says that it saves. When a new clip begins during that, nobody can look at the card until it ends. So the unfinished file is given up and stays on the card without its end (its last line would be `# end of the clip`), and the whole log goes into a new file afterwards. No file that is there already is opened, on no card.
