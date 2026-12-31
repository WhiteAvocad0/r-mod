# Calm Edges

IS stands for image stabilizer: Calm Edges is an alternative to Canon's Digital IS `Enhanced` on the EOS R5, for movies in the hand with a wide lens: the edges wobble less. You choose it in the camera beside `Off`, `On` and `Enhanced`, which stay as Canon made them. It is an option of a build, `--calm-edges`, and off by default. How to use it, how to compare it with Canon's picture and its limits: [guide](docs/calm-edges.md). Why it works, what was measured, how it works inside and all tests: [technical report](docs/report.md).

| Chapter | What you find there |
| --- | --- |
| [Files](#files) | what each file is for |
| [Where it is joined into R Mod](#where-it-is-joined-into-r-mod) | the lines outside of this folder |
| [What it uses of the XPan folder](#what-it-uses-of-the-xpan-folder) | one header |
| [Tests](#tests) | where they are, how to run them |

## Files

| File | What it does |
| --- | --- |
| `src/calm_edges.h`, `calm_edges.c`, `calm_edges_angle.c`, `calm_edges_limit.c`, `calm_edges_part.h` | the calculation: whole numbers only, no Canon |
| `src/calm_edges_camera.h` | start here: how the parts below work together |
| `src/calm_edges_hooks.S`, `calm_edges_hook.c` | for each picture, on Canon's task EIS: takes the angle, works out the two numbers, puts them into Canon's 12 |
| `src/calm_edges_worker.c` | every 20 ms: lens, movie mode, setting; what the line says |
| `src/calm_edges_choice.h`, `calm_edges_choice.c` | the choice Calm Edges, and what is asked before anything of it is shown |
| `src/calm_edges_list.c`, `calm_edges_quick.c`, `calm_edges_overview.c` | the fourth line in Canon's menu, the fourth button in the quick control, the fourth choice on the overview page and in the page behind its entry |
| `src/calm_edges_dials.c` | the fourth choice on the screen behind the M-Fn button |
| `src/calm_edges_symbol.c`, `calm_edges_keep.c` | its symbol, made in the camera; the file on the card that keeps the choice |
| `src/calm_edges_screen.c` | the line, a dialog of Canon's window system |
| `src/calm_edges_log.c` | `log` only: the text file and the turns |
| `inc/calm_edges_entry.h` | the only header that other code of R Mod includes |
| `inc/calm_edges_canon.h`, `calm_edges_screen_canon.h`, `calm_edges_log_canon.h`, `calm_edges_choice_canon.h` | what is Canon's: the words that are read, and the functions for dialogs, for the card, and for menu, quick control, overview page and the screen behind the M-Fn button |
| `tools/calm_edges.py`, `calm-edges-hooks.json` | the choices, the fourteen hooks, and the checks on the built image |
| `tests/` | the tests of the C files, with a small invented camera |

## Where it is joined into R Mod

It shares the resident worker, the table of the hooks and the build of `--profile extras` with the other options. These lie in `src/experimental/xpan`, but Calm Edges has nothing to do with the XPan crop, and no build has both.

| Place | What is there |
| --- | --- |
| `xpan/resident/sound_worker.c` | the call every 20 ms |
| `xpan/feature_pages.c` | the names of the fourteen hooks |
| `xpan/root_native.c`, `root_native.h` | `root_mod_active()` is in these builds too |
| `xpan/tools/xpan_build.py` | the option in the build |
| `tools/build.py`, `contracts.py`, `no_dump.py`, `gui/`, `config/` | the option for the user, and the pages of Canon's code that are compared |

## What it uses of the XPan folder

Only `root_native.h`, for the question whether R Mod is active after this start (`root_mod_active()`); `calm_edges_worker.c` and `calm_edges_choice.c` ask it. The name of the build in the test log comes from `observer-source.h`, which the build writes.

## Tests

`tests/test_calm_edges_code.py` and `test_calm_edges_choice.py` run the C files on a computer, without a camera, its firmware or a compiler for it. `tests/test_calm_edges.py` of the repository has the build side and brings these tests with it, so the usual command runs both:

```sh
python3 -m unittest discover -s tests
```

`tests/test_calm_edges_layout.py` of the repository watches over the border: which header other code may include, which one comes from `xpan`, and that an image is made from exactly these files.
