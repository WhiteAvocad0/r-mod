# Calm Edges: technical report

How Calm Edges keeps the edges of a handheld movie calmer than Canon's Digital IS "Enhanced", why it works, what was measured and what is still open. For developers and testers. How to build and use it: [guide](calm-edges.md).

| Chapter | What you find there |
| --- | --- |
| [1. In short](#1-in-short) | the whole report in five lines |
| [2. The problem](#2-the-problem) | why the edges wobble although the middle is still |
| [3. Why Canon's Enhanced leaves some of it](#3-why-canons-enhanced-leaves-some-of-it) | three causes |
| [4. The solution](#4-the-solution) | where Calm Edges joins in, what is different and what stays Canon's |
| [5. The calculation, step by step](#5-the-calculation-step-by-step) | signal chain and all parameters |
| [6. Results](#6-results) | one movement replayed, 20 clips, 30p and 60p, the price |
| [7. How it was measured](#7-how-it-was-measured) | method, and how far to trust the numbers |
| [8. Tests over the whole development](#8-tests-over-the-whole-development) | 34 camera runs, unit tests with coverage, faults found and repaired |
| [9. When Canon's own numbers come back](#9-when-canons-own-numbers-come-back) | states and reasons |
| [10. Inside the camera](#10-inside-the-camera) | memory, stack, time, card, in detail |
| [11. Open points](#11-open-points) | what nobody has tried yet |

## 1. In short

- **Problem:** lens and sensor hold only the middle of a wide picture. The edges need a bend of the picture, and Canon's bend follows an angle that was made for the sensor.
- **Solution:** Calm Edges is an alternative that you can choose beside Enhanced. It adds up its own angle from the turning rate of the camera. While it is chosen, two of the 12 numbers that describe each movie picture come from it.
- **Result, RF35mm F1.8:** about half of Enhanced's wobble left/right is left while walking, shaking and in jerks, 77 to 87 % in turns; up/down 59 to 76 %.
- **Price:** straight lines at the edge lean a little more during a turn, at most 0.9° instead of 0.5°.
- **Not touched:** motors of lens and sensor, their control loops, stored settings.

## 2. The problem

![Animation: a shaking camera. Without stabilizer everything moves, with lens and sensor stabilizer the middle is still and the corners swing, with an ideal Digital IS all is still.](images/problem.gif)

When the camera turns by a small angle *a*, a point at the distance *x* from the middle moves by *a* · (*f* + *x*²/*f*) in the picture. Lens and sensor can only shift the whole picture, so they take off *a* · *f*. **What is left at the edge is *a* · *x*²/*f*: it grows with the square of the distance, and the shorter the focal length, the more.** No stabilizer that shifts something can remove it, however good it is.

| Focal length | Edge, compared with the shift of the middle |
| --- | --- |
| 15 mm | 144 % |
| 24 mm | 56 % |
| 35 mm | 26 % |
| 50 mm | 13 % |

Ideal lens on a sensor 36 mm wide, left/right.

## 3. Why Canon's Enhanced leaves some of it

Canon bends each picture against this movement. But the angle behind the bend is the one that also steers the sensor, and the sensor has other needs than the picture:

1. **The sensor must come back.** Near the end of its travel and in a pan the angle is forgotten quickly. The sensor needs that, but the bend goes back with it, and the edges move.
2. **After a fast turn the angle swings to the other side.** A slow filter in front of the angle answers to the end of a turn with a turn back that never happened.
3. **The bend ends hard**, at 2.8° with 35 mm, and it goes in whole steps.

![Four curves over time: how far the picture is bent with Canon and with Calm Edges, for a turn that stays, a slow pan, a fast pan and a gyro that is off by 0.2 degree a second](images/response.png)

*Calculated, both with the same input. In the fast pan Canon's bend stops at its limit and then goes as far to the other side; ours goes further and comes back once.*

## 4. The solution

![Block diagram: the control loops of body and lens hold the middle of the picture. Calm Edges, in yellow, takes the turning rate from the gyro of the body, works out its own angle and bends the picture.](images/control-loop.png)

**Both control loops are Canon's and stay as they are; only the yellow part is ours.** It is feedforward: the turn is measured, and the picture is bent against it. Nothing goes back into the loops.

| | Canon's Enhanced | Calm Edges |
| --- | --- | --- |
| Angle it follows | the one that also steers the sensor | its own, added up from the turning rate |
| Back to straight | much quicker in a pan or near the end of the sensor's travel | equally slow, 0.08 Hz; quicker only near the furthest bend |
| Wanted turns | the angle is forgotten faster | taken off first: partly from 5°/s, wholly from 10°/s |
| Furthest bend | 2.8° at 35 mm, then a hard stop | 4.8° with the RF35mm F1.8; with every other lens no further than Canon. It slows down before it |
| Strength | full | 0.7 for the RF35mm F1.8, 0.8 from 14 to 28 mm, falling to 0.5 at 50 mm |

Crop, shift and roll of the picture stay Canon's: the other ten of the 12 numbers are not touched.

**Calm Edges is a choice of its own** beside Off, On and Enhanced. These three stay exactly as Canon made them, wherever they are chosen.

| Where you choose it | What is there |
| --- | --- |
| Menu row *Digital IS* | a fourth line in the list |
| Quick control (Q) | a fourth button with its own symbol: hand, camera and four corners |
| Black overview page | the entry *Digital IS* with the dial, and the page behind it with a fourth button |
| Screen behind the M-Fn button | a fourth symbol at *Digital IS*, when Digital IS is one of the settings of this button for movies |

The sign on the live picture shows the four corners too. In playback the sign of Enhanced stays Canon's, because it speaks of a clip that is on the card already.

## 5. The calculation, step by step

```mermaid
flowchart LR
  G["Turning rate<br>mean of one picture"] --> Z["1 Zero point<br>taken off"]
  Z --> P["2 Pan or shake?<br>pan taken off"]
  P --> A["3 Own angle<br>leaks at 0.08 Hz"]
  A --> S["4 Strength<br>of the lens"]
  S --> L["5 Soft limit<br>from 3/4 on"]
  L --> C["6 Corners<br>checked"]
  C --> W["Two numbers<br>left/right, up/down"]
```

It runs once for each picture and direction, in whole numbers only.

| Step | What it does | Values |
| --- | --- | --- |
| Turn | mean turning rate × time since the picture before. A picture without a good rate gets the middle of its neighbors | 24 to 60 pictures a second |
| 1 Zero point | takes off Canon's calibrated zero point, then learns the small rest while the camera is nearly still | mean of 0.04 Hz; a turn faster than 1°/s counts less, from 2°/s on hardly at all |
| 2 Pan or shake | a slow mean of the turn is the pan, and it is taken off. A picture that stays bent to one side counts as a slow pan | mean of 0.3 Hz; from 5°/s partly, from 10°/s wholly; held bent: mean of 0.1 Hz, from 0.37° partly, from 1.37° wholly |
| 3 Own angle | adds up what is left and slowly forgets it. Canon's slow filter, the cause of the swing after a turn, is not in it | 0.08 Hz, also in a pan |
| 4 Strength | the bend that suits the lens | see the table above |
| 5 Soft limit | slows down before the furthest bend, no corner in the movement. The own angle is forgotten a little faster there | from 3/4 of the limit on; 4.8° with the RF35mm F1.8, with every other lens Canon's own limit for its focal length: 3.5° at 14 mm, 4.0° at 15 mm, 3.4° at 24 mm; at the limit 0.1 Hz more |
| 6 Corners | crop, shift, roll and bend together must not show an empty edge | 1/8 of the room is kept free |

![Three diagrams: wobble that is left over frequency for a small and a large shake, and during a pan of different speeds](images/frequency.png)

*Calculated. Left and middle: Calm Edges leaves less from about 0.2 Hz on, which is where a hand shakes. Right: the weak spot, pans of 3 to 8°/s, where a shake and a wanted turn look alike.*

## 6. Results

### One movement, corrected twice

![Animation: a grid with the movement that Canon's Enhanced leaves at the edges, beside it the grid with Calm Edges, and the curves of both below](images/replay.gif)

*Five seconds of a shaking camera out of a test log. The section was chosen because it lies near the result of all clips (56 % here, 51 % there), not because it looks best.*

### All clips

![Bar chart: edge wobble that is left with Calm Edges, Canon's Enhanced is 100 %, left/right and up/down for five kinds of movement](images/results.png)

*The thin line is the range: 5 to 95 % when whole clips are drawn again.*

| Movement | Wobble left (range) | Pixels at the edge in 4K: Canon → ours | Clips calmer |
| --- | --- | --- | --- |
| **Left/right** | | | |
| walking, shaking | **51 %** (48 to 55) | 5.7 → 2.9 | 17 of 17 |
| jerks | **52 %** (45 to 58) | 17.0 → 8.8 | 12 of 12 |
| slow turn, 4 to 14°/s | **77 %** (71 to 85) | 5.2 → 4.0 | 12 of 13 |
| medium turn, 14 to 20°/s | 87 % (79 to 98) | 9.1 → 7.9 | 7 of 12 |
| fast turn, over 20°/s | **81 %** (78 to 83) | 20.3 → 16.4 | 6 of 7 |
| **Up/down** | | | |
| walking, shaking | **70 %** (61 to 79) | 1.0 → 0.7 | 17 of 18 |
| jerks | **59 %** (54 to 67) | 3.5 → 2.1 | 13 of 13 |
| slow tilt, 4 to 10°/s | **65 %** (59 to 82) | 1.4 → 0.9 | 5 of 6 |
| fast tilt, over 10°/s | **76 %** (73 to 77) | 5.1 → 3.9 | 4 of 4 |

**30 and 60 pictures a second are alike.** In one run with both, left/right: shaking 47 % at 30 and 55 % at 60, jerks 47 % and 45 %.

### The price, and the weak spots

- **Straight lines at the edge lean more during a turn:** at most 0.9° (Canon 0.5°), in fast tilts 1.6° (Canon 1.0°).
- **After a quick turn back** the first half second is calmer, the next is level with Canon or worse.
- **Medium turns** are nearly level: calmer in 7 of 12 clips.

## 7. How it was measured

- **Clips:** 20, filmed in the hand with one EOS R5 and the RF35mm F1.8, in 4K at 30 and 60 pictures a second.
- **Edges:** some hundred points in each picture are followed to the next one. How much further they move at the edge than in the middle gives the bend that is in the film.
- **The same movement for both:** no hand repeats a movement exactly. The log knows both bends for each picture, so for each clip the other one was calculated onto the same film. Each number compares the two for the same movement.
- **What counts as wobble:** movement of 0.5 to 5 Hz. Slower is framing.
- **The film confirms the log:** the bend that the log names is in the film with 0.85 to 0.97 of its size.
- **Calculated, not filmed:** the curves in chapters 3 and 5, and the replay in chapter 6. The replay uses the log alone. Over all sections of walking and shaking the log alone makes Calm Edges look better than the film does, so the numbers in the table come from the film.

## 8. Tests over the whole development

### On the camera: 34 runs

All with one EOS R5, firmware 2.2.1: first look, then measure, then change the picture, and only then build it into R Mod.

| Step | Runs | What was done | What came out |
| --- | --- | --- | --- |
| 1. Understand Canon | 10 | read only: gyro, lens and sensor while filming and at rest, Digital IS Off, On and Enhanced; RF35mm F1.8 and RF50mm F1.2 | which angle bends the picture, and how lens and sensor share the turn |
| 2. Measure, change nothing | 4 | an automatic test calculates our bend beside Canon's and compares 12 conditions for each picture | the last run: 1435 of 1435 pictures complete, 11 of 12 conditions good, the twelfth a false alarm of the test |
| 3. Change the picture | 10 | the same test, Canon and Calm Edges in turns within one clip, indoors and outdoors; with the RF50mm and in one run outdoors only measured | calmer edges; the choice of the strength 0.7 out of two that ran side by side. One run counted as failed, because the camera was held still where it should move |
| 4. Guided by the camera | 2 | 15 clips: slow, medium and fast turns and tilts, shaking, jerks | numbers for chapter 6. In the first run 23 of 32 parts were done, mostly because its instructions did not show in the viewfinder; the second run did the open parts |
| 5. Inside R Mod | 5 | 17 clips with the test log, 4K and 4K HQ at 30, 4K and Full HD at 60 pictures a second | the last two runs without a fault. The newest one was made with the code of this version, 31 December 2026 |
| 6. A choice of its own | 3 | menu list and quick control in our own test build: 21 openings of the list with four lines, 34 choices, power off and on, photo mode and back | Off, On and Enhanced chosen in the list or the quick control are Canon's, and the choice survives power off. The overview page did not know our choice yet, see below |

More than 40,000 movie pictures of steps 2, 3 and 5 were logged and checked one by one.

**The code of this version ran once on a camera:** four clips, one of them with our bend (Full HD, 60 pictures a second, 15.7 seconds, turns up to 25°/s). In all 940 pictures of it our bend was used, none was missing, and Canon's was never needed. What was seen on the camera, and what was not:

| Part | Ran on the camera | Not yet |
| --- | --- | --- |
| Bend of the picture and test log | in R Mod, step 5; in the newest run with the choice of its own, before that switched with Canon's *Enhanced* | the limit for lenses that were not measured, and the rest while Calm Edges is not chosen |
| Choice in the menu and the quick control, its symbol, power off and on | in our own test build, step 6 | in R Mod, one by one |
| Choice on the overview page and the page behind it | without our button | with it |
| Choice on the screen behind the M-Fn button | in R Mod, it works | the size of its symbol, compared with Canon's |

### Faults that only the camera showed

| Fault | Repair |
| --- | --- |
| After a very fast turn the picture swung back for seconds | the turn comes from the turning rate, not from Canon's angle |
| The turning rate was refused in every picture | the check was wrong, not the rate; accepted in 95 % of the pictures since then |
| Ours, then Canon's picture for a second, then ours at the begin of a clip | the change of the movie mode by REC is recognized |
| The first turns of a clip at 60 pictures a second were bent too far | the hook measures the time from picture to picture itself |
| The black overview page still showed Enhanced and had only Canon's three buttons | Calm Edges has its own button there too, and its own symbol behind the M-Fn button. The one behind the M-Fn button works on the camera, the overview page is tested on the computer only |

### On the computer

| What | Tests | Covered |
| --- | --- | --- |
| Calm Edges in R Mod | 172 | all 277 C functions, 97 % of the lines, 89 % of the branches (gcov, both builds `on` and `log` together) |
| Whole project R Mod | 1135, 23 of them skipped | all pass on Ubuntu with Python 3.11 and 3.13 |
| Our test builds before R Mod | 439 | calculation, camera part, checks, menu and quick control |

- **How they work:** the C files run against a small invented camera with its own memory, clock, windows and card. So a test can take the card out during a write, change the lens in a clip, or give a turning rate that is wrong for ever.
- **What a computer cannot show:** the assembly part of the hooks, Canon's real timing, and how calm the film is. That is what the camera runs are for.
- **Not run:** four optional tests that need a real firmware file, and macOS.

## 9. When Canon's own numbers come back

```mermaid
stateDiagram-v2
  direction LR
  Canon: Canon's numbers
  Ours: Calm Edges
  Fade: fading to Canon
  [*] --> Canon
  Canon --> Ours: lens, movie mode and sensor data good for 2 s
  Ours --> Fade: value missing, other lens
  Fade --> Ours: good again within half a second
  Fade --> Canon: after about 1 s
  Ours --> Canon: other setting or picture size, at once
```

**In doubt the picture is Canon's,** and it comes back to Calm Edges by itself; no restart is needed.

| Reason | Examples |
| --- | --- |
| Lens | below 14 or above 50 mm, fisheye, tilt-shift, 3D, a lens that corrects its edges itself, stabilizer switch off |
| Movie mode | above 60 pictures a second, movie cropping changed, unknown mode |
| Data | turning rate missing or read too late, angle missing |
| A sensor that is wrong | faster than a hand can be, or bent for longer than a movement can do it |
| Our own side | the worker stands still for half a second, too little stack |

## 10. Inside the camera

Fourteen places in Canon's code are hooked: two on the task that works out the bend, twelve on the task of the menus. A worker looks at lens, mode and setting every 20 ms. **While Calm Edges is not chosen, it rests:** two seconds after the choice has gone, when the picture is Canon's again, both hooks for the picture return at once, and the worker only looks at the choice. The twelve hooks of the menus are called only when Canon opens or uses one of these pages, and they have to stay, because they add the choice. A build with the test log does not rest, because its hooks count every recording. The files, and where they are joined into R Mod: [README](../README.md). Addresses: [addresses.md](../../../../docs/addresses.md#12-calm-edges-opt-in---calm-edges).

- **It writes few words of Canon's memory.** Beside the two numbers, and the words for the choice (next point), that is the address of the table of dialogs, because Canon's code finds a dialog only by that table. **From the first line on until the camera is switched off** it leads to a copy with one more dialog, the line's. So Canon finds its own dialogs through the copy too; for each of them it leads to the same place as before. No order goes to lens, sensor unit or stabilizer. The builder refuses an image that holds the address of a function that could change the motion sensors.
- **The choice.** Canon tells the lines of a list and the buttons of a page apart by numbers. Calm Edges has one that no list of Canon's has (`0x102`), and it never gets into a setting: Canon stores `Enhanced`, and R Mod remembers beside it that Calm Edges was meant. Twelve hooks add it to the menu, the quick control, the overview page and the screen behind the M-Fn button, and take the choice. Before anything is added, Canon's own lines, buttons, task, stack and texts are compared with what is known; one difference, and you have Canon's own list or buttons. The menu needs at most 112 bytes of stack there; the builder allows 300, and the camera asks for 2048 free ones.
- **The screen behind the M-Fn button** asks Canon for the values of a setting and for the one that is set, and each step of the dial sets the next one at once. From the moment it opens it keeps the place of the values in a row of its own. Our four are given only for the row of Digital IS, and as long as that row has them; otherwise the screen keeps Canon's three, and ours come when Canon asks for the values of this row anew, normally at the next opening. A step of the dial does not ask for the pictures again, so two more picture numbers that Canon has deleted always show the same symbol there: `Enhanced` has Canon's in every case.
- **What is written for the choice:** the lines, buttons and lists of the open page, which Canon fills anew each time; which button is marked, and whether a finger taps it a second time; the number that Canon has drawn last, so that it draws again; the addresses of two texts, one that Canon has deleted and the word Enhanced above the buttons; and the address of the function that says where Canon's table of pictures is.
- **Its symbol** is made in the camera out of the camera's own symbol of `Enhanced`: the outlines of the two bars are replaced by four corners. Neither a picture, a table nor a text of Canon's is in R Mod; whether the camera's own symbol and lines are the known ones is told by checksums.
- **The file `CALMEDGE.CFG`** keeps the choice. It is written half a second after the last change, and only while no clip runs and no photo is being saved. That is asked anew right before each step on the card. When a clip begins in between, the file is closed after it and written anew.
- **The memory of the motion sensors is read only while Canon has it switched on.** Outside of that a read would stop the camera.
- **The way back to Canon.** When the lens changes or a value is missing, the numbers go back to Canon's within about a second. When the setting changes, or the movie mode to one with another part of the picture, at once, because the room at the edges is another one then. With *Standby: Low res.* the camera shows normal 4K and goes to 4K HQ only when a clip begins. The part of the picture is the same, so ours goes on. That holds only for the two modes of the same format, for a change that REC makes, and at the same picture rate (24 to 30 a second). The corners are checked with the larger of both pictures. Canon makes that change in steps: the recorder, then the movie mode, then the sensor stops for a few pictures, and its time from picture to picture is wrong for that long. So the worker waits up to half a second until a recording runs and the rate is the old one. What the rate was is told by our own measurement: a number of Canon's that was wrong before the change already does not prove itself. If either is missing then, it was no change by REC, and Canon's numbers come back softly. If more than three pictures in a row have another rate, they come back at once, and so they do for every other movie mode and for movie cropping. A reason that lasts less than half a second lets the numbers fade out and in; after a longer one, or another lens or picture, they wait for two seconds more. All hard conditions are looked at before the soft ones. If the worker stands still for half a second, Canon's numbers come back too.
- **How far the camera has turned** since the picture before is the mean turning rate of the picture times the time between both, at 24 to 60 pictures a second. Above that nobody has shown that the rate still belongs to its picture, so there the turn comes from Canon's angle. A clip at 60 often begins out of a standby at 30, and both can have the same movie mode. The worker needs eight pictures to measure the new time. Until then the hook asks for every picture with which number its own clock agrees, Canon's or the old one. When it agrees with none, Canon has read the angle a little early or late, and the clock itself counts: what it says too much for one picture it says too little for the next. Without this the first turns would count twice as much as they were. A wrong number of Canon's alone changes nothing. A turning rate that is read so late that the next one may stand there already does not count; in doubt the shorter picture time decides that.
- **A sensor that is wrong.** No hand turns a camera by more than 200°/s, or by more than 75°/s to one side and in the next picture by as much to the other. After the third or fourth such picture in a row (with good ones in between a few later) Canon's numbers come back, for 5 to 30 seconds and at least until a second after the last one. One or two of them change nothing. The quickest recorded hand reached 147°/s. Also, held far bent to one side for 6 seconds, or to both sides in turns for much of a minute, is what no hand does. Then Canon's numbers come back for the same time. In all these cases the log says `Bent too far for too long`. Quick turns to and fro up to 81°/s do not count as that; a test holds it with made-up turns of that size.
- **Stack.** Canon's task EIS has 1 KB. The builder adds up the deepest way through the code and refuses more than 280 bytes. In the camera the hook first only tells how deep the stack is there. Nothing is calculated before the worker has found room for these 280 bytes and 256 more, else the line says `Task has too little stack`. That permission names the task and the lowest address, and each call compares both with its own before it calculates. A clip that began without it gets no log.
- **The card (`log`).** Right before each call that opens, writes, closes or flushes, the worker asks whether the camera is idle and the card is there. When the clock says that nobody could look for half a second, the open file is given up and all of it goes into a new one, at most three times. The time counts from the last moment at which the card did what it was asked. This is only a clock: it does not know one card from another. The memory with the clip has one owner at a time: the worker says that the clip is over, and takes it only when the hook has said that its last call is done.

## 11. Open points

- The parts of this version that no camera run has shown yet ([table](#on-the-camera-34-runs)).
- **Lenses wider than 35 mm.** That is where the edges move most, and no such lens has been tried; the strength is only calculated.
- Other bodies of the same model, and 24, 25 and 50 pictures a second.
- Waking up from sleep during use.
- A slow pan of about 5°/s with a small shake, and walking with 14 to 16 mm: by calculation Calm Edges may be less calm than Canon there.

**You can help with a wide lens:** [guide, Compare it with Canon](calm-edges.md#compare-it-with-canon---calm-edges-log).
