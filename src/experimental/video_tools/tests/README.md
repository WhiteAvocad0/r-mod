# Unit tests of the video tools

Each C file of the video tools has tests here, in GoogleTest and gmock. They run on a PC: the file is compiled as it is, and Canon's functions and memory are replaced by mocks, so no ROM and no compiler for the camera is needed.

| Chapter | What you find there |
| --- | --- |
| [Run the tests](#run-the-tests) | the packages and the four commands |
| [Coverage goals](#coverage-goals) | how much of each file has to be run, and when the check fails |
| [What a PC cannot reach](#what-a-pc-cannot-reach) | the few places without a test here, and what checks them instead |
| [Clang-tidy](#clang-tidy) | a second look at the code by a program, for information only |
| [Tests on GitHub](#tests-on-github) | when the tests run there, and on which systems |
| [Add tests for a file](#add-tests-for-a-file) | eight steps, from the test file to the coverage |
| [Mocks and access files](#mocks-and-access-files) | what lies in `support/` and `access/` |

## Run the tests

On Ubuntu they need the packages `cmake`, `g++`, `libgtest-dev` and `libgmock-dev`; on macOS `googletest` from Homebrew. From the top folder of the repository:

```sh
cmake -S src/experimental/video_tools/tests -B build/video-tools-tests
cmake --build build/video-tools-tests --parallel 4
ctest --test-dir build/video-tools-tests --output-on-failure
python3 src/experimental/video_tools/tests/coverage.py build/video-tools-tests
```

With `-DVIDEO_TOOLS_SANITIZE=ON` at the first command, and a build folder of its own, the tests also find wrong memory accesses and undefined behaviour.

## Coverage goals

The last command prints how much of each file the tests have run: all functions, all lines, and at least 90 % of the ways out of the conditions. It fails when a file is below its goal, or when no test compiles it. It needs gcc, so on macOS it is left out.

## What a PC cannot reach

| Place | Why | What checks it |
| --- | --- | --- |
| `*_hook.S` | machine code between two instructions of Canon's | the builder compares each byte of it in the finished image |
| the parts for the camera (`#ifdef OBSERVER_FIRMWARE`): the tables with the addresses of Canon's functions, direct reads and writes of memory, the lock against interrupts, the number of the core, and whether the camera is idle | they are Canon's addresses and instructions of its processor; the tests put mocks in their place | the builder compares the tables in the finished image |
| two tasks of Canon's that run at the same moment, and an exception of the processor | a test runs in one thread; what another task does is played between two reads or calls | the camera |

## Clang-tidy

Clang-tidy is a program that reads code without running it and points to places that are often a mistake: a number that loses bits, a pointer that can be null, a function that is hard to follow. So it also finds what no test asks for. **It only informs.** A finding is a hint to look at the place, not an error, and nothing has to be changed because of it.

On Ubuntu it needs the package `clang-tidy` (version 17 or newer) beside those of the tests. It uses the first of the four commands above, and nothing has to be built:

```sh
cmake -S src/experimental/video_tools/tests -B build/video-tools-tests
python3 src/experimental/video_tools/tests/tidy.py build/video-tools-tests
```

It prints how often each check found something, and then each place with file and line. With names of files at the end, such as `scopes.c test_scopes.cpp`, only these are read. With `--since COMMIT` only the files are read that changed after that commit, and those that include them. The exit code is 0 with findings too; it is 1 only when a file could not be read, because then findings can be missing.

Each C file of `src/` is read twice: as the tests compile it, and as the builder compiles it for the camera. So the parts in `#ifdef OBSERVER_FIRMWARE`, which [no test reaches](#what-a-pc-cannot-reach), are looked at too.

The checks stand in two files: [`../.clang-tidy`](../.clang-tidy) for the C files and [`.clang-tidy`](.clang-tidy) for the tests. A check that does not fit this code is switched off there, with its reason beside it, and not with a comment at each place in the code.

## Tests on GitHub

The job `video-tools-unit-tests` runs them for each pull request and after each merge, on Ubuntu and on macOS. The coverage is measured on Ubuntu and stands in the summary of the job.

The job `video-tools-clang-tidy` writes the findings of clang-tidy into its summary, on Ubuntu. It reads only what the pull request or the push has changed, because all files take a quarter of an hour; a change of the rules, of `tidy.py` or of `CMakeLists.txt` reads all of them. It stays green with findings; if it could not read everything, it shows a warning.

## Add tests for a file

1. Write `test_NAME.cpp` here for `src/NAME.c`. Include the C headers inside `extern "C" { }`.
2. Add one line to `CMakeLists.txt`, in the chapter of the feature. `DEFINES` are the options of the image that has this file:

   ```cmake
   video_tools_test(NAME CODE NAME.c DEFINES R5_VIDEO_MENU=1)
   ```
3. For Canon's memory include `support/canon_memory.h`: `canon_memory()[ADDRESS] = 5u;`. For Canon's functions include the mock of their table from `support/` and make it a member of the test class: the table leads to the mock as long as it exists.
4. Functions of other files of the video tools: name these files after `CODE` too, or define the functions in the test.
5. A file that is different in several images gets one more line for each, with a name of its own and `TEST test_NAME.cpp`.
6. For each value that Canon can have wrong: a test with a value that is wrong for ever, and one in which it is right again later.
7. Tell CMake about the new line and build and run only this program: `cmake build/video-tools-tests && cmake --build build/video-tools-tests --target NAME && build/video-tools-tests/NAME`.
8. Then run all four commands above. `coverage.py --missing` names the lines of which not each way out was taken.

## Mocks and access files

- `support/NAME_canon.h`: the mocks of Canon's functions, one header for each `inc/NAME_canon.h`, with the same name. It stands for exactly the table of functions that is declared there. For three tables the mock comes with a small model of the camera and has the name of that: `level_unit.h` (`false_color_canon.h`), `number_screen.h` (`video_number_canon.h`), and `canon_unit.h`, a waveform unit that Canon can close at any moment, beside the plain mock in `scopes_canon.h`.
- the other headers in `support/`: Canon's memory (`canon_memory.h`), small models of what stands behind the functions, such as Canon's menu pages or a finger on the screen, and the words and colours that several tests expect.
- `support/*.cpp`: what is compiled once for all programs, because that is faster: the precompiled header with GoogleTest and gmock, Canon's memory, and the mock of the waveform unit. `CMakeLists.txt` links them to each program by itself.
- `access/`: small C files that include a C file of the video tools, to reach what is `static` in it. Such a file stands after `ACCESS` in `CMakeLists.txt`, and the C file then not after `CODE`.

No image and no guard page takes a file from this folder; `tests/test_video_tools_folder.py` checks that.