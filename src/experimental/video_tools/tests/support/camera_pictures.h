/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The live picture on the display as the camera shows it: display, place and size of the part that is recorded. */
#ifndef VIDEO_TOOLS_CAMERA_PICTURES_H
#define VIDEO_TOOLS_CAMERA_PICTURES_H
extern "C" {
#include "markers.h"
}
struct CameraPicture {
    const char *name;
    bool photo, movie; /* in which mode the camera has it */
    markers_picture place;
};
inline const CameraPicture camera_pictures[] = {
    {"3:2", true, false, {1024u, 682u, 0u, 0u, 1024u, 682u}},
    {"16:9", true, true, {1024u, 682u, 0u, 53u, 1024u, 576u}},
    {"4:3", true, false, {1024u, 682u, 58u, 0u, 908u, 682u}},
    {"1:1", true, false, {1024u, 682u, 171u, 0u, 682u, 682u}},
    {"17:9", false, true, {1024u, 682u, 0u, 71u, 1024u, 540u}},
    {"viewfinder 3:2", true, false, {1600u, 1200u, 0u, 66u, 1600u, 1066u}},
    {"viewfinder 16:9", true, true, {1600u, 1200u, 0u, 150u, 1600u, 900u}},
    {"viewfinder 4:3", true, false, {1600u, 1200u, 90u, 66u, 1420u, 1066u}},
    {"viewfinder 1:1", true, false, {1600u, 1200u, 267u, 66u, 1066u, 1066u}},
    {"viewfinder 17:9", false, true, {1600u, 1200u, 96u, 229u, 1408u, 742u}},
};
#endif
