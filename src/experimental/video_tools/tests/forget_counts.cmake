# SPDX-License-Identifier: GPL-2.0-or-later
# Runs after a test program is linked: what gcov counted for the program before it no longer counts, or a case that is gone would still cover its lines.
file(GLOB_RECURSE counts "${FOLDER}/*.gcda")
if(counts)
  file(REMOVE ${counts})
endif()
