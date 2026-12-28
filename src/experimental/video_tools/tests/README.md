# Unit tests of the video tools

Each C file of the video tools has tests here, in GoogleTest and gmock. They run on a PC: the file is compiled as it is, and Canon's functions and memory are replaced by mocks, so no ROM and no compiler for the camera is needed.

| Chapter | What you find there |
| --- | --- |
| [Run the tests](#run-the-tests) | the packages and the four commands |
| [What is tested and how](#what-is-tested-and-how) | each C file: what it does, which cases are tried, and in which test file |
| [Look for missing limits](#look-for-missing-limits) | the steps with which the limits of a new or changed file are found and tested |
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

## What is tested and how

A line that has run is not a line that is right, so the tests do more than reach each line. For each file there are, as far as it has them:

- **normal use:** what the user sees or what Canon's functions get;
- **limits:** the last value that is good and the first one that is not, the smallest and the largest number, an empty and a full list, counts that go over their end;
- **wrong values of Canon's:** each word that is read, once wrong for ever and once right again;
- **the way back:** after a fault everything works again without a restart of the camera;
- **interruptions:** Canon does something else between two steps.

Each test file begins with what is real in it, what is a mock, and which limits it covers. Several files together are tested in `test_scopes_camera.cpp` (the diagram with a small camera below it), `test_quick_row.cpp` (the whole quick row), `test_counted_handover.cpp` (the unit and the processor take turns), `test_single_pass_diagram.cpp` (8K from the menu to the screen), `test_select_line.cpp` and `test_size_and_gain.cpp` (from the choice to the display).

| File | What it does | What is tried, beside the normal use | Tests |
| --- | --- | --- | --- |
| `canon_histogram.c` | hides Canon's histogram while a diagram is there | goes and comes back; pauses of less than 10 ticks; Canon's dialog with wrong addresses, for ever and right again; Canon refuses; the live view ends in the middle | [test_canon_histogram.cpp](test_canon_histogram.cpp) |
| `counted.c` | when a diagram that the processor makes has the maps and the layer | the last picture of the unit, however long it takes; half a second without numbers; 5 s after a refusal; the way back after a fault; Canon goes to the other display in between | [test_counted.cpp](test_counted.cpp), [test_counted_handover.cpp](test_counted_handover.cpp) |
| `counted_cie.c` | the arithmetic of the CIE diagram | each coding against the published formulas; nine codes from 0 to 1023 for each part of a colour; an unknown coding; black; the end of a count | [test_counted_cie.cpp](test_counted_cie.cpp) |
| `counted_histogram.c` | the histogram over the live picture and in playback | 1/32 of the points and one beside it; codes 0 and 1023; the end of a count; numbers of two pictures; each word of Canon's record wrong and right again | [test_counted_histogram.cpp](test_counted_histogram.cpp) |
| `counted_measure.c` | counts the lines of a picture, a few milliseconds in each tick | 8 ms, and 4 ms in a clip, with one portion more at most; a tick without any time; a timer that stands, jumps or runs over; three equal ticks before the beginning; 300 lines; images of 128 and 4096 lines; another picture at each stage; words of the live picture that are wrong again and again, for ever, or guessed; three and four ticks of another picture, and 25 without the right one; eight wrong looks in a tick | [test_counted_measure.cpp](test_counted_measure.cpp) |
| `counted_unit.c` | waveform, parade and vectorscope of an image in playback | brightness from the lowest to the highest code; each gain with each first level; pictures of several sizes; the highest light; both codings of the colours | [test_counted_unit.cpp](test_counted_unit.cpp) |
| `false_color.c` | when the colours of false color are on a display | both displays; words of Canon's wrong and right again; five refusals and the pause after them; a display that changes, a clearing that fails, the highlight alert; a display that goes off at any moment | [test_false_color.cpp](test_false_color.cpp), [test_false_color_page.cpp](test_false_color_page.cpp) |
| `false_color_key.c` | the key to the colours | its six places; Canon's table of colours at both ends of the memory, or in use; it goes when a display goes | [test_false_color_key.cpp](test_false_color_key.cpp) |
| `false_color_levels.c` | which brightness gets which colour | the Log curves against their published formulas, PQ against fixed levels; codes 612/613 and 1023/1024; each speed of Canon Log 3; an unknown curve | [test_false_color_levels.cpp](test_false_color_levels.cpp) |
| `level_ranges_driver.c` | sets the ranges of Canon's level unit | six ranges and the numbers beside them; levels 0 and 4095; each single call refused; the display goes off between two calls | [test_level_ranges_driver.cpp](test_level_ranges_driver.cpp) |
| `live_dialog.c` | makes and removes a dialog over the live picture | order of Canon's calls; 8/9 and 30/31 free timers; the pauses between two tries; each refusal, for ever and once; a dialog that is not ours any more; a call that comes too late | [test_live_dialog.cpp](test_live_dialog.cpp) |
| `live_dialog_items.c` | writes the description of such a dialog | each kind of item; words of 0, 6, 7 and 8 letters; no item; a room one byte too small; Canon's model with another form | [test_live_dialog_items.cpp](test_live_dialog_items.cpp), [test_live_text.cpp](test_live_text.cpp), [test_video_panel_lines.cpp](test_video_panel_lines.cpp) |
| `live_picture.c` | which live picture the processor can count | parts of 256 columns and lines, and less; groups of 8 columns; the highest place below 4 GB; words that change between two looks; memory that can sleep | [test_live_picture.cpp](test_live_picture.cpp), [test_picture_windows.cpp](test_picture_windows.cpp) |
| `live_table.c` | the table in which Canon finds our dialogs | first and last of Canon's 621 dialogs and of ours; a table with one dialog less or more; Canon puts its own table back; when Canon can see which word | [test_live_table.cpp](test_live_table.cpp), [test_live_table_608.cpp](test_live_table_608.cpp) |
| `markers.c` | framing lines over the live picture | both displays; sizes and ratios beside the limits; the ten objects of Canon's table; wrong records, for ever and right again; the counter of a list that is being written | [test_markers.cpp](test_markers.cpp) |
| `markers_choices.c` | gives the framing lines what the menu says | each list and each number in the word with its name; both ends of each; the start values of each build | [test_marker_numbers.cpp](test_marker_numbers.cpp), [test_markers_plan.cpp](test_markers_plan.cpp) |
| `markers_plan.c` | where the framing lines go | each kind of lines; odd and even sizes; pictures of one point; the shapes of a picture where one ends and the next begins; each choice of the menu beside its ends; a list that is full | [test_markers_plan.cpp](test_markers_plan.cpp) |
| `memory_right_driver.c` | the right of the waveform unit to write into memory | a pair in the first, in the last and in no place; one bit of the sum wrong; Canon takes the right away, and it comes back | [test_memory_right_driver.cpp](test_memory_right_driver.cpp) |
| `picture_lines_driver.c` | copies a line of the picture with Canon's copy unit | each place in a group of 32 bytes that a word can have; the longest line; a line that ends just below 4 GB; a busy channel; wrong addresses, widths and parts of the memory | [test_picture_lines_driver.cpp](test_picture_lines_driver.cpp), [test_picture_windows.cpp](test_picture_windows.cpp) |
| `playback_picture.c` | which image playback shows, and where it lies | 256 columns and 128 lines, and less; the largest image; black sides; the words that decide wrong for long and then right again; the next image between two looks | [test_playback_picture.cpp](test_playback_picture.cpp), [test_picture_windows.cpp](test_picture_windows.cpp) |
| `quick_drag.c` | a diagram follows a finger | 8 and 9 steps in each direction; the corners of the picture; a finger from before; the row is locked in the middle | [test_quick_drag.cpp](test_quick_drag.cpp) |
| `quick_hint.c` | the hint in the viewfinder | the first tick of the hint, and three seconds in all; five looks and the sixth; a look that is too short; off and on again | [test_quick_hint.cpp](test_quick_hint.cpp) |
| `quick_hold.c` | SET or Magnify as the button of the quick row | 49 and 50 ticks; the number of the presses through 0; displays 0 and 1 and higher ones; releases that are lost or come alone; a clip that begins in between | [test_quick_hold.cpp](test_quick_hold.cpp) |
| `quick_keys.c` | SET, joystick and dials as keys of the open row, and the depth-of-field button | every code beside ours; a full list; each dial both ways, also mixed in one tick; a step of a dial and SET at the same moment; counts through 0; 49 and 50 ticks; a release that is lost; an unreadable record | [test_quick_keys.cpp](test_quick_keys.cpp), [test_quick_dof_button.cpp](test_quick_dof_button.cpp) |
| `quick_line.c` | buttons that move the line of Select Line | each movie size; first and last line; ten lines and the ways beside it; 25 and 26 ticks; another movie size in the middle of a step | [test_quick_line.cpp](test_quick_line.cpp) |
| `quick_menu.c` | the button Menu | order of the steps; the last tick in which each step may come; a user who is faster; steps that never come | [test_quick_menu.cpp](test_quick_menu.cpp) |
| `quick_row.c` | when the quick row is there, and what its buttons do | each button; the edges of the buttons and of the symbol, and one step beside them; 24/25 and 399/400 ticks; Canon refuses, or puts something over it; presses that are not torn apart | [test_quick_row.cpp](test_quick_row.cpp) |
| `quick_row_items.c` | which button stands where, and how it looks | every combination of rows, marks and focus; each place and one behind the last; the fullest row | [test_quick_row_items.cpp](test_quick_row_items.cpp), [test_counted_row.cpp](test_counted_row.cpp) |
| `quick_tap.c` | a tap on the diagram changes its size | a finger that moves or stays too long; a second tap before the new size is there; a diagram that is away; damaged settings; the buttons of Canon's below it | [test_quick_tap.cpp](test_quick_tap.cpp) |
| `quick_touch.c` | which finger is ours | edges of a field and of the screen; 28/29 steps; 49/50 ticks; five fingers; records at both ends of the memory and wrong ones; releases that are lost | [test_quick_touch.cpp](test_quick_touch.cpp) |
| `scopes.c` | from the open unit to the diagram, and back after a fault | two pictures and not one; counts through 0; pauses of 2, 5 and 10 s; each refusal; pictures that do not come; the live view ends at any moment | [test_scopes.cpp](test_scopes.cpp), [test_scopes_camera.cpp](test_scopes_camera.cpp), [test_unit_stops.cpp](test_unit_stops.cpp), [test_lines_of_a_map.cpp](test_lines_of_a_map.cpp) |
| `scopes_lines.c` | lines, numbers and letters in a diagram | first and last line and column; cells over the end of a word; each first level and gain; words before and behind the map; numbers that never touch | [test_scopes_lines.cpp](test_scopes_lines.cpp), [test_scale_numbers.cpp](test_scale_numbers.cpp), [test_unknown_letter.cpp](test_unknown_letter.cpp), [test_zebra_lines.cpp](test_zebra_lines.cpp) |
| `scopes_look.c` | size, place, opacity and levels of a diagram | each value of each setting; both displays; the edges for a finger; damaged places | [test_scopes_look.cpp](test_scopes_look.cpp), [test_size_and_gain.cpp](test_size_and_gain.cpp) |
| `scopes_marks.c` | the square of Spot and the line of Select Line in the live picture | both displays; first and last line; tiny pictures; Canon's table is made anew; an object that does not go; each word wrong and right again | [test_scopes_marks.cpp](test_scopes_marks.cpp), [test_select_line.cpp](test_select_line.cpp) |
| `scopes_plan.c` | the words for the waveform unit | each diagram; the two sizes that the unit can scale and all sizes beside them; an unknown diagram | [test_scopes_plan.cpp](test_scopes_plan.cpp), [test_select_line.cpp](test_select_line.cpp) |
| `scopes_trace.c` | Attack and Persistence | each of the 256 counts in each place of a word; first and last cell of a piece; choices above the last one; the timer through 0 | [test_scopes_trace.cpp](test_scopes_trace.cpp) |
| `scopes_view.c` | may the unit be open, and is the live picture free | words of Canon's with neighbouring values; records at both ends of the memory; the order of the reasons, and the end of those that come from the camera; the buffer of the recorder at 75 %; the levels of Canon's zebra | [test_scopes_view.cpp](test_scopes_view.cpp), [test_zebra_lines.cpp](test_zebra_lines.cpp) |
| `single_pass_area.c` | the memory that a count borrows from Canon | the last place that fits; an old answer with the handle of today; a border that is painted over; one word that is left; a picture that goes on in each copy | [test_single_pass_area.cpp](test_single_pass_area.cpp) |
| `single_pass_diagram.c` | the diagrams in 8K and in 4K at 100p and 120p, from the choice to the screen | the four signals of a count missing for ever, once and late; another mode at calls spread over a count; a clip that begins in one; a reader that never answers; a count that takes too long | [test_single_pass_diagram.cpp](test_single_pass_diagram.cpp), [test_single_pass_counted.cpp](test_single_pass_counted.cpp) |
| `single_pass_door_driver.c` | the calls of Canon's functions for a count | the calls in their order; each step of a copy refused; the windows of the copy engine and the numbers beside them; no answer in time; somebody else has the unit | [test_single_pass_door.cpp](test_single_pass_door.cpp), [test_single_pass_live_count.cpp](test_single_pass_live_count.cpp) |
| `single_pass_fetch.c` | one piece out of the borrowed memory | two bad tries and a good one, three bad ones; each word of a piece that has not arrived; a picture that looks like the marks | [test_single_pass_fetch.cpp](test_single_pass_fetch.cpp) |
| `single_pass_look.c` | may a count begin now | each fault of a table in the first look, in the second and in both; users of a unit around the fewest, and 255 and 256; the words that must not decide | [test_single_pass_look.cpp](test_single_pass_look.cpp) |
| `single_pass_machine.c` | which step of a count comes next, and what is still open | every state with every event; faults that come back; back to the beginning from everywhere once the cause is gone | [test_single_pass_machine.cpp](test_single_pass_machine.cpp) |
| `single_pass_map.c` | makes a map for the layer out of a count | each cell of each kind calculated once more; pieces of 1, 3, 8 and 128 rows; a full line is nearly as bright as can be | [test_single_pass_map.cpp](test_single_pass_map.cpp) |
| `single_pass_marks.c` | the red trace of a spot, and the line of Select Line, in such a map | the marks of the vectorscope lie only where the unit has counted, those of the waveform mostly; pieces of 1, 4, 5 and 72 lines; a ramp of brightness | [test_single_pass_map.cpp](test_single_pass_map.cpp) |
| `single_pass_plan.c` | the numbers for the hardware | every register calculated a second way; each byte of the map that is used written once; each first level of a window; orders that the unit cannot do | [test_single_pass_plan.cpp](test_single_pass_plan.cpp), [test_single_pass_invented_unit.cpp](test_single_pass_invented_unit.cpp) |
| `single_pass_read_driver.c` | reads the words of a look | each place alone, but for power and clocks, which have tests of their own; pointers that are none; no register of a unit that may have no clock; the power goes just before; the last part of the borrowed memory on 2.2.1 and on 2.1.0 and older | [test_single_pass_read.cpp](test_single_pass_read.cpp), [test_single_pass_door.cpp](test_single_pass_door.cpp) |
| `single_pass_run.c` | one count from the order to the map | each answer never, late and twice; Canon takes a part at calls spread over the count; the camera switches off at each call; everything goes back, and the next count is good | [test_single_pass_run.cpp](test_single_pass_run.cpp), [test_single_pass_live_count.cpp](test_single_pass_live_count.cpp) |
| `single_pass_units_driver.c` | opens, starts, stops and closes the parts of the hardware | words that show that a part is not ours; numbers that would hurt; answers and events that nobody serves; a second close; a reader that stays open | [test_single_pass_units.cpp](test_single_pass_units.cpp) |
| `video_choice.c` | the choice and its file, in an image without R Mod's pages | each pause; failed writes; a clip that begins in each step of a write | [test_video_choice.cpp](test_video_choice.cpp) |
| `video_file.inc` | reads and writes one file of 512 bytes | a file one byte short; a file that cannot be made, written or read; one that is not what was written; Canon's own file numbers | [test_video_choice.cpp](test_video_choice.cpp), [test_video_settings_file.cpp](test_video_settings_file.cpp) |
| `video_line.c` | line numbers, and how a digit changes a number | every line that can be chosen in each movie size there and back; each digit at 0 and 9; steps of one and two; the last step before each end; numbers below 0 | [test_video_line.cpp](test_video_line.cpp) |
| `video_marker_numbers.c` | sizes and places of the framing lines that the user types | the lowest and the highest number of each kind, and the ones beside them; every good value of the file, and many others; numbers that cannot be | [test_marker_numbers.cpp](test_marker_numbers.cpp), [test_marker_pages.cpp](test_marker_pages.cpp) |
| `video_menu.c` | entries of Canon's menu without R Mod's pages | all numbers beside ours; first and last row; each reason why there is no diagram and unknown ones | [test_video_menu.cpp](test_video_menu.cpp) |
| `video_number_form.c` | the description of the page for a number | its room exactly, one word less and one more; items of 40 and 41 words; the words of Canon's pages wrong and right again | [test_video_number_form.cpp](test_video_number_form.cpp) |
| `video_number_page.c` | the page on which a number is set digit by digit | each key and the codes beside it; first and last line of each movie size; numbers with a sign or a point; unknown answers; touch switched off; Canon closes the page | [test_video_number_page.cpp](test_video_number_page.cpp) |
| `video_page.c` | R Mod's pages in Canon's menu | order of the steps; first and last item, and the value behind the last one of each list; lists that need a page of their own; six pages one above the other; Canon makes no page, or takes one away without a word | [test_video_page.cpp](test_video_page.cpp), [test_marker_pages.cpp](test_marker_pages.cpp), [test_page_life.cpp](test_page_life.cpp) |
| `video_page_form.c` | the descriptions of these pages | each room from 0 to one word more; the words of Canon's page wrong and right again; a page at both ends of the ROM | [test_video_page_form.cpp](test_video_page_form.cpp), [test_page_words.cpp](test_page_words.cpp) |
| `video_panel.c` | the settings as a panel over the live picture | two seconds for a reason; eight seconds without a key; a tap and SET while a clip begins or ends; lines that change below a finger | [test_quick_panel.cpp](test_quick_panel.cpp) |
| `video_panel_go.c` | the way through the pages of the panel | first and last line, and around; pages with five lines or fewer; the deepest way; a page that is not there; lines that go below the focus | [test_video_panel_go.cpp](test_video_panel_go.cpp), [test_video_panel_lines.cpp](test_video_panel_lines.cpp) |
| `video_panel_lines.c` | the lines of the panel | the largest dialog; lists of 3, 4 and 17 values; a reason whose first line has 16 to 40 letters; one line behind the last screen; a row that goes between two looks | [test_video_panel_lines.cpp](test_video_panel_lines.cpp) |
| `video_rows.c` | rows, words and why a row is grey | a word for each value; eight rows at most; rows that are grey, and the end of that | [test_video_rows.cpp](test_video_rows.cpp), [test_page_words.cpp](test_page_words.cpp), [test_page_room.cpp](test_page_room.cpp), [test_marker_pages.cpp](test_marker_pages.cpp) |
| `video_settings.c` | what was chosen, and what counts | first and last value of each setting and the ones above; each size of the vectorscope with each gain; files with fewer and more settings, or damaged; files of older and newer images | [test_video_settings.cpp](test_video_settings.cpp), [test_types_in_file.cpp](test_types_in_file.cpp), [test_size_and_gain.cpp](test_size_and_gain.cpp), [test_settings_in_file.cpp](test_settings_in_file.cpp), [test_counted_settings.cpp](test_counted_settings.cpp) |
| `video_settings_file.c` | the settings on the card, in two files | files of 0, 511, 512 and 513 bytes; their numbers through 0; files that cannot be read for a while or for ever; the power goes between any two calls | [test_video_settings_file.cpp](test_video_settings_file.cpp) |
| `waveform_driver.c` | calls the open waveform unit | one strip and more; first and last map; Canon closes the unit at each single step; the wrong core | [test_waveform_driver.cpp](test_waveform_driver.cpp), [test_unit_closes.cpp](test_unit_closes.cpp) |
| `waveform_layer_driver.c` | shows a diagram on the display | order of the calls; the refusals of the three functions that can refuse; both displays; first and last map | [test_waveform_layer_driver.cpp](test_waveform_layer_driver.cpp) |
| `waveform_open_driver.c` | may the unit open with this live view | each word wrong, for long and only between two looks; the numbers of the openings through 0; a count in 8K at work | [test_waveform_open_driver.cpp](test_waveform_open_driver.cpp), [test_single_pass_opening.cpp](test_single_pass_opening.cpp) |

`tests/test_video_tools_folder.py` checks that each C file has its row here, that each test file stands in the table, and that each begins with the words `Real:` and `Limits:`.

## Look for missing limits

For a new file, and for each function that was changed:

1. Write down every input: arguments, Canon's words, settings, words of a file, counts of ticks and pictures. Take the ranges from the code and from `docs/`, not from the tests: a test can only repeat what its writer thought of.
2. For each of them, the values: just below, at and just above each limit; 0; the smallest and the largest number of the type; for an `enum` also one below its first and one above its last value.
3. Sums, products and shifts: can the largest input run over? Counts: what happens at 0xFFFFFFFF, and in the step after it?
4. Lists and buffers: empty, one entry, full, one more than full; the first and the last place; the words before and behind them stay as they are. Files: one byte short, exact, one byte too long.
5. Pictures: the first and the last line, column and level, odd and even sizes, every movie size, both displays.
6. Combine two limits only where they meet in one condition.
7. Look for each value in the tests. It counts only when the test checks what comes out of it. What is missing gets a test; a table of values goes into one test with a loop, or into `TEST_P` when each row needs its own name.
8. An expected number is written with its reason, or calculated in the test in another way than in the code.
9. When the code does not hold a limit: first the test that shows it, then the repair, in a commit of its own.
10. Bring the head of the test file and the row in the table above up to date.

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
