# SPDX-License-Identifier: GPL-2.0-or-later
# Unit tests of the video tools (src/experimental/video_tools) for a PC: GoogleTest and gmock, no ROM and no compiler for the camera.
#
#   cmake -S src/experimental/video_tools/tests -B build/video-tools-tests
#   cmake --build build/video-tools-tests --parallel 4
#   ctest --test-dir build/video-tools-tests --output-on-failure
#   python3 src/experimental/video_tools/tests/coverage.py build/video-tools-tests
#
# On Ubuntu the packages are libgtest-dev and libgmock-dev, on macOS it is googletest from Homebrew. The coverage needs gcc and gcov; with another
# compiler the tests run without it. -DVIDEO_TOOLS_SANITIZE=ON looks for wrong memory accesses and undefined behaviour too; use a build folder of its
# own for that.
cmake_minimum_required(VERSION 3.22)
project(video_tools_tests C CXX)

find_package(GTest REQUIRED)
if(NOT TARGET GTest::gmock_main)
  message(FATAL_ERROR "gmock is missing (Ubuntu: libgmock-dev, Homebrew: googletest)")
endif()
option(VIDEO_TOOLS_SANITIZE "Build with the address and undefined behaviour sanitizers" OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON) # for tidy.py: how each file is compiled
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
get_filename_component(VIDEO_TOOLS "${CMAKE_CURRENT_SOURCE_DIR}/../src" ABSOLUTE)          # the C files
get_filename_component(VIDEO_TOOLS_BORDER "${CMAKE_CURRENT_SOURCE_DIR}/../inc" ABSOLUTE)   # the tables of Canon's functions, which the tests replace
enable_testing()

# What the compiler and the linker get for each program and library. -g1 has the lines for a stack trace and is built faster than -g; with
# -DCMAKE_BUILD_TYPE=Debug a debugger sees the variables too.
function(video_tools_options target)
  target_include_directories(${target} PRIVATE "${VIDEO_TOOLS}" "${VIDEO_TOOLS_BORDER}" "${CMAKE_CURRENT_SOURCE_DIR}")
  target_compile_options(${target} PRIVATE -Wall -Wextra $<$<NOT:$<CONFIG:Debug>>:-g1> -O0)
  if(CMAKE_C_COMPILER_ID STREQUAL "GNU")
    target_compile_options(${target} PRIVATE -Werror $<$<COMPILE_LANGUAGE:C>:--coverage> $<$<COMPILE_LANGUAGE:C>:-fprofile-abs-path>)
    target_link_options(${target} PRIVATE --coverage)
  endif()
  if(VIDEO_TOOLS_SANITIZE)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
  endif()
endfunction()

# What all test programs share, compiled once and not in each of them: the headers of GoogleTest, gmock and C++ (precompiled), and Canon's memory
add_library(video_tools_frame STATIC support/headers.cpp support/canon_memory.cpp)
target_precompile_headers(video_tools_frame PRIVATE <gmock/gmock.h> <gtest/gtest.h> <algorithm> <functional> <map> <memory> <set> <string> <vector>)
set_source_files_properties(support/canon_memory.cpp PROPERTIES COMPILE_OPTIONS -O2 SKIP_PRECOMPILE_HEADERS ON)
video_tools_options(video_tools_frame)
target_link_libraries(video_tools_frame PUBLIC GTest::gmock_main)

# And the large mock of the waveform unit: once for the images with the menu, whose table of Canon's functions is longer, and once for the others
foreach(mocks video_tools_mocks video_tools_mocks_menu)
  add_library(${mocks} STATIC support/scopes_canon.cpp)
  video_tools_options(${mocks})
  target_precompile_headers(${mocks} REUSE_FROM video_tools_frame)
  target_link_libraries(${mocks} PUBLIC video_tools_frame)
endforeach()
target_compile_definitions(video_tools_mocks_menu PRIVATE R5_VIDEO_MENU=1)

# One test program.
#   video_tools_test(<name> CODE <C files of src>... [TEST <file>] [ACCESS <C files of access/>...] [SUPPORT <files of support/>...] [DEFINES <option>...])
# The test file is test_<name>.cpp unless TEST names another one, so that one file can test the code of several images. DEFINES are the options of
# the image, as the build of the camera gives them. A file in ACCESS includes a C file to reach a static variable of it; then that one is not in CODE.
function(video_tools_test name)
  cmake_parse_arguments(ARG "" "TEST" "CODE;ACCESS;SUPPORT;DEFINES" ${ARGN})
  if(ARG_UNPARSED_ARGUMENTS)
    message(FATAL_ERROR "video_tools_test(${name}): unknown words ${ARG_UNPARSED_ARGUMENTS}")
  endif()
  if(NOT ARG_TEST)
    set(ARG_TEST test_${name}.cpp)
  endif()
  list(TRANSFORM ARG_CODE PREPEND "${VIDEO_TOOLS}/")
  list(TRANSFORM ARG_ACCESS PREPEND "access/")
  list(TRANSFORM ARG_SUPPORT PREPEND "support/")
  set_source_files_properties(${ARG_CODE} ${ARG_ACCESS} ${ARG_SUPPORT} PROPERTIES SKIP_PRECOMPILE_HEADERS ON) # the precompiled header is C++
  add_executable(${name} ${ARG_TEST} ${ARG_CODE} ${ARG_ACCESS} ${ARG_SUPPORT})
  target_compile_definitions(${name} PRIVATE ${ARG_DEFINES})
  video_tools_options(${name})
  target_precompile_headers(${name} REUSE_FROM video_tools_frame)
  if("R5_VIDEO_MENU=1" IN_LIST ARG_DEFINES)
    target_link_libraries(${name} PRIVATE video_tools_mocks_menu)
  else()
    target_link_libraries(${name} PRIVATE video_tools_mocks)
  endif()
  if(CMAKE_C_COMPILER_ID STREQUAL "GNU")
    add_custom_command(TARGET ${name} POST_BUILD VERBATIM
                       COMMAND "${CMAKE_COMMAND}" "-DFOLDER=${CMAKE_CURRENT_BINARY_DIR}/CMakeFiles/${name}.dir" -P "${CMAKE_CURRENT_SOURCE_DIR}/forget_counts.cmake")
  endif()
  add_test(NAME ${name} COMMAND ${name})
endfunction()

# ---- framing lines ----
# The calculator with the real choices of each image. With neither bit nor frame, the examples start with a clear picture.
function(marker_plan_test name lines frame)
  video_tools_test(${name} TEST test_markers_plan.cpp CODE markers_plan.c markers_choices.c
    DEFINES R5_MARKERS=1 R5_MARKER_LINES=${lines} R5_MARKER_FRAME=${frame})
endfunction()
marker_plan_test(markers_plan 0 0)
marker_plan_test(markers_center 1 0)
marker_plan_test(markers_grid 2 0)
marker_plan_test(markers_both 3 2390)
marker_plan_test(markers_flat 0 1850)
marker_plan_test(markers_square 0 1000)
marker_plan_test(markers_portrait 0 800)
marker_plan_test(markers_vertical 0 562)

# The worker with choices that the test can change between looks.
video_tools_test(markers CODE markers.c markers_plan.c DEFINES R5_MARKERS=1 R5_MARKER_LINES=1 R5_MARKER_FRAME=2390)
video_tools_test(markers_with_menu TEST test_markers.cpp CODE markers.c markers_plan.c
  DEFINES R5_MARKERS=1 R5_MARKER_LINES=1 R5_MARKER_FRAME=2390 R5_SCOPES=1 R5_VIDEO_MENU=1)

# What the pages of the menu choose for them
foreach(build "3 2390" "2 0" "1 800")
  separate_arguments(build)
  list(GET build 0 lines)
  list(GET build 1 frame)
  video_tools_test(marker_numbers_${lines}_${frame} TEST test_marker_numbers.cpp
    CODE markers_choices.c markers_plan.c video_marker_numbers.c video_settings.c video_marker_numbers.c video_line.c
    DEFINES R5_MARKERS=1 R5_MARKER_LINES=${lines} R5_MARKER_FRAME=${frame} R5_SCOPES=1 R5_VIDEO_MENU=1)
endforeach()

# ---- false color ----
video_tools_test(level_ranges_driver CODE level_ranges_driver.c)
video_tools_test(false_color_levels CODE false_color_levels.c)
foreach(displays 1 2 3)
  video_tools_test(false_color_${displays} TEST test_false_color.cpp CODE false_color.c false_color_levels.c level_ranges_driver.c
                   DEFINES R5_FALSE_COLOR=${displays})
endforeach()
video_tools_test(false_color_key CODE false_color_key.c live_dialog.c live_dialog_items.c DEFINES R5_FALSE_COLOR=3 R5_FALSE_COLOR_KEY=1)
video_tools_test(false_color_key_menu TEST test_false_color_key.cpp CODE false_color_key.c live_dialog.c live_dialog_items.c
                 DEFINES R5_FALSE_COLOR=3 R5_FALSE_COLOR_KEY=1 R5_VIDEO_MENU=1)
foreach(displays 1 3)
  video_tools_test(false_color_page_${displays} TEST test_false_color_page.cpp
    CODE false_color.c false_color_levels.c level_ranges_driver.c video_rows.c video_settings.c video_marker_numbers.c
    DEFINES R5_SCOPES=1 R5_VIDEO_MENU=1 R5_FALSE_COLOR=${displays} R5_FALSE_COLOR_KEY=1)
endforeach()

# ---- waveform and vectorscope ----
video_tools_test(waveform_driver CODE waveform_driver.c)
video_tools_test(waveform_driver_menu TEST test_waveform_driver.cpp CODE waveform_driver.c DEFINES R5_VIDEO_MENU=1)
video_tools_test(unit_closes CODE waveform_driver.c)
video_tools_test(unit_closes_with_pages TEST test_unit_closes.cpp CODE waveform_driver.c DEFINES R5_VIDEO_MENU=1)
video_tools_test(unit_stops CODE scopes.c waveform_driver.c)
video_tools_test(waveform_open_driver CODE waveform_open_driver.c)
video_tools_test(waveform_open_driver_quick TEST test_waveform_open_driver.cpp CODE waveform_open_driver.c DEFINES R5_VIDEO_MENU=1 R5_QUICK_ROW=1)
video_tools_test(memory_right_driver CODE memory_right_driver.c)
video_tools_test(scopes_plan CODE scopes_plan.c)
video_tools_test(scopes_look CODE scopes_look.c video_line.c DEFINES R5_VIDEO_MENU=1)
video_tools_test(scopes_look_quick TEST test_scopes_look.cpp CODE scopes_look.c video_line.c DEFINES R5_VIDEO_MENU=1 R5_QUICK_ROW=1)
video_tools_test(waveform_layer_driver CODE waveform_layer_driver.c)
video_tools_test(waveform_layer_driver_menu TEST test_waveform_layer_driver.cpp CODE waveform_layer_driver.c DEFINES R5_VIDEO_MENU=1)
video_tools_test(scopes_lines CODE scopes_lines.c scopes_plan.c)
video_tools_test(scopes_lines_menu TEST test_scopes_lines.cpp CODE scopes_lines.c scopes_plan.c scopes_look.c video_line.c DEFINES R5_VIDEO_MENU=1)
video_tools_test(scopes_trace CODE scopes_trace.c DEFINES R5_VIDEO_MENU=1)
video_tools_test(scopes_marks CODE scopes_marks.c DEFINES R5_VIDEO_MENU=1)
video_tools_test(unknown_letter ACCESS scopes_lines.c)
video_tools_test(scopes CODE scopes.c)
video_tools_test(scopes_menu TEST test_scopes.cpp CODE scopes.c DEFINES R5_VIDEO_MENU=1)
video_tools_test(scopes_quick TEST test_scopes.cpp CODE scopes.c DEFINES R5_VIDEO_MENU=1 R5_QUICK_ROW=1)
video_tools_test(scopes_view CODE scopes_view.c)
video_tools_test(scopes_view_menu TEST test_scopes_view.cpp CODE scopes_view.c DEFINES R5_VIDEO_MENU=1)
video_tools_test(scopes_view_quick TEST test_scopes_view.cpp CODE scopes_view.c DEFINES R5_VIDEO_MENU=1 R5_QUICK_ROW=1)
set(SCOPES_CAMERA scopes.c scopes_view.c scopes_plan.c scopes_lines.c waveform_driver.c waveform_layer_driver.c waveform_open_driver.c)
video_tools_test(scopes_camera CODE ${SCOPES_CAMERA})
video_tools_test(scopes_camera_menu TEST test_scopes_camera.cpp CODE ${SCOPES_CAMERA} scopes_look.c scopes_trace.c video_line.c DEFINES R5_VIDEO_MENU=1)

# ---- the single pass: one small live picture counted beside live view, for 8K and 4K at 100 and 120 pictures a second ----
# Behind the door to the camera stands an invented unit that knows the rules of the camera ...
set(SINGLE_PASS single_pass_plan.c single_pass_look.c single_pass_machine.c single_pass_fetch.c single_pass_area.c single_pass_units_driver.c single_pass_run.c)
set_source_files_properties(support/single_pass_invented_unit.cpp support/single_pass_live_camera.cpp PROPERTIES COMPILE_OPTIONS -O2) # they count every pixel
foreach(part plan look machine fetch area units run invented_unit)
  video_tools_test(single_pass_${part} CODE ${SINGLE_PASS} SUPPORT single_pass_invented_unit.cpp DEFINES R5_SINGLE_PASS=1)
endforeach()
video_tools_test(single_pass_read CODE single_pass_read_driver.c single_pass_look.c SUPPORT single_pass_memory.c DEFINES R5_SINGLE_PASS=1 LAST_REGION=224)
video_tools_test(single_pass_read_223 TEST test_single_pass_read.cpp CODE single_pass_look.c ACCESS single_pass_read_driver.c SUPPORT single_pass_memory.c
  DEFINES R5_SINGLE_PASS=1 LAST_REGION=223) # firmware 2.1.0 and older
# ... or the door itself, with Canon's functions as functions of the test
video_tools_test(single_pass_door CODE ${SINGLE_PASS} single_pass_read_driver.c ACCESS single_pass_door_host.c SUPPORT single_pass_memory.c DEFINES R5_SINGLE_PASS=1)
video_tools_test(single_pass_live_count CODE ${SINGLE_PASS} single_pass_read_driver.c ACCESS single_pass_door_host.c
  SUPPORT single_pass_live_camera.cpp single_pass_memory.c DEFINES R5_SINGLE_PASS=1)
# From the count to the screen
video_tools_test(single_pass_map CODE ${SINGLE_PASS} single_pass_map.c single_pass_marks.c SUPPORT single_pass_invented_unit.cpp
  DEFINES R5_SCOPES=1 R5_VIDEO_MENU=1 R5_SINGLE_PASS=1)
video_tools_test(single_pass_diagram CODE ${SINGLE_PASS} single_pass_map.c single_pass_marks.c single_pass_diagram.c scopes.c scopes_plan.c scopes_look.c
  scopes_trace.c waveform_driver.c waveform_layer_driver.c waveform_open_driver.c video_settings.c video_marker_numbers.c video_line.c video_rows.c SUPPORT single_pass_invented_unit.cpp
  DEFINES R5_SCOPES=1 R5_VIDEO_MENU=1 R5_SINGLE_PASS=1)
video_tools_test(single_pass_opening CODE waveform_open_driver.c DEFINES R5_SCOPES=1 R5_VIDEO_MENU=1 R5_SINGLE_PASS=1)
video_tools_test(single_pass_counted CODE ${SINGLE_PASS} single_pass_map.c single_pass_marks.c single_pass_diagram.c scopes.c scopes_plan.c scopes_look.c
  scopes_trace.c waveform_driver.c waveform_layer_driver.c waveform_open_driver.c video_settings.c video_marker_numbers.c video_line.c video_rows.c
  SUPPORT single_pass_invented_unit.cpp DEFINES R5_SCOPES=1 R5_VIDEO_MENU=1 R5_SINGLE_PASS=1 R5_COUNTED=1 R5_HISTOGRAM=1 R5_CIE=1)
video_tools_test(single_pass_counted_playback TEST test_single_pass_counted.cpp CODE ${SINGLE_PASS} single_pass_map.c single_pass_marks.c single_pass_diagram.c scopes.c scopes_plan.c scopes_look.c
  scopes_trace.c waveform_driver.c waveform_layer_driver.c waveform_open_driver.c video_settings.c video_marker_numbers.c video_line.c video_rows.c
  SUPPORT single_pass_invented_unit.cpp DEFINES R5_SCOPES=1 R5_VIDEO_MENU=1 R5_SINGLE_PASS=1 R5_COUNTED=1 R5_HISTOGRAM=1 R5_CIE=1 R5_PLAYBACK=1)

video_tools_test(lines_of_a_map CODE scopes.c waveform_driver.c video_settings.c video_marker_numbers.c video_line.c scopes_look.c
  DEFINES R5_SCOPES=1 R5_VIDEO_MENU=1)
video_tools_test(zebra_lines CODE scopes_view.c scopes_lines.c video_settings.c video_marker_numbers.c video_line.c scopes_plan.c scopes_look.c
  DEFINES R5_SCOPES=1 R5_VIDEO_MENU=1)

# ---- dialogs over the live picture ----
video_tools_test(live_dialog CODE live_dialog.c)
video_tools_test(live_dialog_items CODE live_dialog_items.c)
video_tools_test(live_dialog_items_quick TEST test_live_dialog_items.cpp CODE live_dialog_items.c DEFINES R5_VIDEO_MENU=1 R5_QUICK_ROW=1)
video_tools_test(live_table ACCESS live_table.c DEFINES R5_VIDEO_MENU=1 R5_QUICK_ROW=1)
video_tools_test(live_table_608 ACCESS live_table_608.c DEFINES R5_SCOPES=1 R5_VIDEO_MENU=1) # a firmware with fewer dialogs
video_tools_test(canon_histogram CODE canon_histogram.c live_dialog.c DEFINES R5_VIDEO_MENU=1)

# ---- menu and settings ----
video_tools_test(video_settings CODE video_settings.c video_marker_numbers.c DEFINES R5_VIDEO_MENU=1)
video_tools_test(video_settings_quick TEST test_video_settings.cpp CODE video_settings.c video_marker_numbers.c DEFINES R5_VIDEO_MENU=1 R5_QUICK_ROW=1)
video_tools_test(video_choice CODE video_choice.c)
video_tools_test(video_settings_file CODE video_settings_file.c video_settings.c video_marker_numbers.c DEFINES R5_VIDEO_MENU=1)
video_tools_test(video_settings_file_quick TEST test_video_settings_file.cpp CODE video_settings_file.c video_settings.c video_marker_numbers.c
                 DEFINES R5_VIDEO_MENU=1 R5_QUICK_ROW=1)
video_tools_test(video_settings_file_counted TEST test_video_settings_file.cpp CODE video_settings_file.c video_settings.c video_marker_numbers.c
                 DEFINES R5_VIDEO_MENU=1 R5_COUNTED=1 R5_HISTOGRAM=1 R5_CIE=1)
video_tools_test(video_menu CODE video_menu.c)
video_tools_test(video_menu_markers TEST test_video_menu.cpp CODE video_menu.c DEFINES R5_MARKERS=1)
video_tools_test(video_rows CODE video_rows.c video_settings.c video_marker_numbers.c DEFINES R5_VIDEO_MENU=1)
video_tools_test(video_rows_all TEST test_video_rows.cpp CODE video_rows.c video_settings.c video_marker_numbers.c
                 DEFINES R5_VIDEO_MENU=1 R5_QUICK_ROW=1 R5_FALSE_COLOR=3 R5_FALSE_COLOR_KEY=1 R5_MARKERS=1)
video_tools_test(video_page_form ACCESS video_page_form.c CODE video_rows.c video_settings.c video_marker_numbers.c DEFINES R5_VIDEO_MENU=1)
video_tools_test(video_page_form_all TEST test_video_page_form.cpp ACCESS video_page_form.c CODE video_rows.c video_settings.c video_marker_numbers.c
                 DEFINES R5_VIDEO_MENU=1 R5_QUICK_ROW=1 R5_FALSE_COLOR=3 R5_FALSE_COLOR_KEY=1 R5_MARKERS=1)
video_tools_test(page_words CODE video_page_form.c video_rows.c video_settings.c video_marker_numbers.c video_line.c
                 DEFINES R5_SCOPES=1 R5_VIDEO_MENU=1 R5_QUICK_ROW=1 R5_FALSE_COLOR=3 R5_FALSE_COLOR_KEY=1 R5_MARKERS=1)
video_tools_test(video_page CODE video_page.c video_page_form.c video_rows.c video_settings.c video_marker_numbers.c live_table.c video_line.c
                 DEFINES R5_VIDEO_MENU=1 R5_FALSE_COLOR=3 R5_FALSE_COLOR_KEY=1 R5_MARKERS=1)
video_tools_test(video_page_quick TEST test_video_page.cpp CODE video_page.c video_page_form.c video_rows.c video_settings.c video_marker_numbers.c live_table.c video_line.c
                 DEFINES R5_VIDEO_MENU=1 R5_FALSE_COLOR=3 R5_FALSE_COLOR_KEY=1 R5_MARKERS=1 R5_QUICK_ROW=1)
video_tools_test(size_and_gain CODE video_settings.c video_marker_numbers.c video_rows.c video_line.c scopes_plan.c scopes_look.c DEFINES R5_SCOPES=1 R5_VIDEO_MENU=1)
video_tools_test(scale_numbers CODE scopes_lines.c video_settings.c video_marker_numbers.c video_line.c scopes_plan.c scopes_look.c DEFINES R5_SCOPES=1 R5_VIDEO_MENU=1)
video_tools_test(settings_in_file CODE video_settings.c video_marker_numbers.c DEFINES R5_SCOPES=1 R5_VIDEO_MENU=1)
video_tools_test(types_in_file CODE video_settings.c video_marker_numbers.c DEFINES R5_SCOPES=1 R5_VIDEO_MENU=1)

video_tools_test(page_life CODE video_page.c video_number_page.c video_rows.c video_settings.c video_marker_numbers.c video_line.c
  DEFINES R5_SCOPES=1 R5_VIDEO_MENU=1 R5_MARKERS=1 R5_MARKER_LINES=0 R5_MARKER_FRAME=0)
function(page_room_test name)
  video_tools_test(${name} TEST test_page_room.cpp CODE video_rows.c video_settings.c video_marker_numbers.c video_line.c
    DEFINES R5_SCOPES=1 R5_VIDEO_MENU=1 ${ARGN})
endfunction()
page_room_test(page_room)
page_room_test(page_room_row R5_QUICK_ROW=1)
page_room_test(page_room_colours R5_FALSE_COLOR=1)
page_room_test(page_room_markers R5_MARKERS=1)
page_room_test(page_room_all R5_QUICK_ROW=1 R5_FALSE_COLOR=3 R5_FALSE_COLOR_KEY=1 R5_MARKERS=1)
video_tools_test(marker_pages CODE video_page.c video_rows.c video_settings.c video_marker_numbers.c video_line.c
  DEFINES R5_SCOPES=1 R5_VIDEO_MENU=1 R5_MARKERS=1 R5_MARKER_LINES=0 R5_MARKER_FRAME=0)
video_tools_test(settings_in_file_with_markers TEST test_settings_in_file.cpp CODE video_settings.c video_marker_numbers.c
  DEFINES R5_SCOPES=1 R5_VIDEO_MENU=1 R5_MARKERS=1)

# ---- Select Line ----
video_tools_test(video_line CODE video_line.c)
video_tools_test(video_number_form CODE video_number_form.c DEFINES R5_VIDEO_MENU=1)
video_tools_test(video_number_form_with_markers TEST test_video_number_form.cpp CODE video_number_form.c DEFINES R5_VIDEO_MENU=1 R5_MARKERS=1)
video_tools_test(video_number_page CODE video_number_page.c video_line.c DEFINES R5_SCOPES=1 R5_VIDEO_MENU=1)
video_tools_test(video_number_page_with_markers TEST test_video_number_page.cpp CODE video_number_page.c video_line.c video_marker_numbers.c
  DEFINES R5_SCOPES=1 R5_VIDEO_MENU=1 R5_MARKERS=1)
video_tools_test(select_line CODE video_settings.c video_marker_numbers.c video_line.c scopes_plan.c scopes_look.c scopes_marks.c DEFINES R5_SCOPES=1 R5_VIDEO_MENU=1)

# ---- quick row ----
set(ROW_FILES quick_row.c quick_row_items.c quick_line.c quick_hint.c video_line.c video_settings.c video_marker_numbers.c video_rows.c video_panel.c video_panel_go.c
    video_panel_lines.c)
set(ROW_OPTIONS R5_SCOPES=1 R5_VIDEO_MENU=1 R5_QUICK_ROW=1)
video_tools_test(quick_line CODE ${ROW_FILES} DEFINES ${ROW_OPTIONS})
video_tools_test(quick_touch CODE quick_touch.c quick_hold.c quick_keys.c DEFINES R5_VIDEO_MENU=1 R5_QUICK_ROW=1)
video_tools_test(quick_keys CODE quick_keys.c quick_hold.c quick_touch.c DEFINES R5_QUICK_ROW=1)
video_tools_test(quick_dof_button CODE quick_keys.c quick_hold.c quick_touch.c DEFINES R5_QUICK_ROW=1)
video_tools_test(quick_hold CODE quick_hold.c quick_touch.c DEFINES R5_QUICK_ROW=1)
video_tools_test(quick_hint CODE quick_hint.c video_settings.c video_marker_numbers.c video_line.c DEFINES R5_SCOPES=1 R5_VIDEO_MENU=1 R5_QUICK_ROW=1)
video_tools_test(live_text CODE live_dialog_items.c DEFINES R5_QUICK_ROW=1)
video_tools_test(quick_tap CODE quick_tap.c quick_hold.c quick_touch.c quick_drag.c scopes_plan.c scopes_look.c ${ROW_FILES} DEFINES ${ROW_OPTIONS})
video_tools_test(quick_panel CODE ${ROW_FILES} DEFINES ${ROW_OPTIONS})
# And with the diagrams of the processor, which stand in the windows of the waveform and of the vectorscope
set(ROW_WITH_COUNTED ${ROW_OPTIONS} R5_COUNTED=1 R5_HISTOGRAM=1 R5_CIE=1)
video_tools_test(quick_tap_counted TEST test_quick_tap.cpp CODE quick_tap.c quick_hold.c quick_touch.c quick_drag.c scopes_plan.c scopes_look.c ${ROW_FILES}
                 DEFINES ${ROW_WITH_COUNTED})
video_tools_test(quick_panel_counted TEST test_quick_panel.cpp CODE ${ROW_FILES} DEFINES ${ROW_WITH_COUNTED})
set(PANEL_OPTIONS ${ROW_OPTIONS} R5_FALSE_COLOR=3 R5_FALSE_COLOR_KEY=1 R5_MARKERS=1)
video_tools_test(video_panel_lines CODE video_panel_lines.c live_dialog_items.c video_rows.c video_settings.c video_marker_numbers.c video_line.c
                 DEFINES ${PANEL_OPTIONS})
video_tools_test(video_panel_go CODE video_panel_go.c video_panel_lines.c video_rows.c video_settings.c video_marker_numbers.c video_line.c
                 DEFINES ${PANEL_OPTIONS})
# The same with rows that have the longest words and lists, and a list of exactly four
video_tools_test(video_panel_limits TEST test_video_panel_lines.cpp CODE video_panel_go.c video_panel_lines.c live_dialog_items.c video_line.c
                 DEFINES ${PANEL_OPTIONS} PANEL_LIMITS=1)
video_tools_test(quick_menu CODE quick_menu.c live_dialog.c DEFINES R5_VIDEO_MENU=1 R5_QUICK_ROW=1)
video_tools_test(quick_drag CODE quick_drag.c scopes_look.c scopes_plan.c video_settings.c video_marker_numbers.c video_line.c DEFINES R5_SCOPES=1 R5_VIDEO_MENU=1 R5_QUICK_ROW=1)
foreach(marks 0 1)
  video_tools_test(quick_row_items_${marks} TEST test_quick_row_items.cpp CODE quick_row_items.c video_line.c DEFINES R5_VIDEO_MENU=1 R5_QUICK_ROW=1 R5_MARKERS=${marks})
endforeach()
video_tools_test(quick_row CODE ${ROW_FILES} quick_touch.c quick_drag.c quick_keys.c quick_hold.c quick_tap.c quick_menu.c live_dialog.c live_dialog_items.c
                 scopes_look.c scopes_plan.c DEFINES ${ROW_OPTIONS} R5_MARKERS=1)

# ---- the diagrams of the processor ----
set(COUNTED R5_VIDEO_MENU=1 R5_COUNTED=1 R5_HISTOGRAM=1 R5_CIE=1 R5_PLAYBACK=1)
video_tools_test(counted CODE counted.c DEFINES ${COUNTED} R5_QUICK_ROW=1)
video_tools_test(counted_histogram CODE counted_histogram.c scopes_plan.c scopes_look.c video_line.c DEFINES ${COUNTED})
video_tools_test(counted_handover
  CODE counted.c counted_histogram.c counted_cie.c counted_unit.c counted_measure.c scopes.c scopes_plan.c scopes_look.c video_line.c waveform_layer_driver.c video_settings.c video_marker_numbers.c
       video_rows.c
  DEFINES ${COUNTED})
video_tools_test(picture_windows
  CODE counted.c counted_histogram.c counted_cie.c counted_unit.c counted_measure.c live_picture.c playback_picture.c picture_lines_driver.c scopes_plan.c scopes_look.c
       video_line.c video_settings.c video_marker_numbers.c
  DEFINES ${COUNTED})
video_tools_test(counted_cie CODE counted_cie.c scopes_plan.c scopes_look.c video_line.c DEFINES ${COUNTED})
video_tools_test(counted_measure CODE counted_measure.c DEFINES ${COUNTED})
video_tools_test(counted_unit CODE counted_unit.c scopes_plan.c scopes_look.c video_line.c DEFINES ${COUNTED})
video_tools_test(playback_picture CODE playback_picture.c DEFINES ${COUNTED})
video_tools_test(live_picture CODE live_picture.c DEFINES ${COUNTED})
video_tools_test(picture_lines_driver CODE picture_lines_driver.c DEFINES ${COUNTED})
video_tools_test(counted_settings CODE video_settings.c video_marker_numbers.c video_line.c video_rows.c DEFINES R5_VIDEO_MENU=1 R5_COUNTED=1 R5_CIE=1)
video_tools_test(counted_row CODE ${ROW_FILES} DEFINES ${COUNTED} R5_QUICK_ROW=1 R5_MARKERS=1)
