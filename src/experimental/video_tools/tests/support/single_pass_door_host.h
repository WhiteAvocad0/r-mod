// SPDX-License-Identifier: GPL-2.0-or-later
//
// What a test sees of single_pass_door_driver.c on a PC: which of Canon's services was called, with what, and what it shall answer. See single_pass_door_host.c.
#ifndef SINGLE_PASS_PORT_CAMERA_HOST_H
#define SINGLE_PASS_PORT_CAMERA_HOST_H
#include <stdint.h>

struct door_call {
    const char *name;                     // Canon's name
    uint64_t arguments[8];                // functions and pointers of ours: 1 when there is one
};
extern struct door_call door_calls[64];
extern unsigned door_calls_made;
extern void (*door_on_call)(const struct door_call *call);                   // a camera behind the services: hears of each call before it does its work

// Answers of Canon, all good after door_host_reset()
extern struct door_answers {
    uint32_t bus_window;                  // upper half of the address that Canon gives a buffer of the CPU
    uint32_t core;                        // where the processor says that it runs
    int copy, take, give;                 // 0: good
    int map[3], unmap[3];                 // the same, by direction of the buffer
    uint32_t semaphore;                   // odd: no
    int unknown;                          // 1: Canon's numbers are not known on this firmware
    int breaks_receiver;                  // Canon's service does not put our receiver into its place
} door_answers;
// How often a service was used in a way that stops the camera, or leaves a gap in which it can stop: format with another value than 0 and 1, receivers
// of the writer out with the interrupts on, that of the reader with them off, a semaphore without a handle, a copy with an address in no window, a buffer
// that does not begin or end at a multiple of 32, a piece that is not wholly in "buffer" (then nothing is moved and the answer is -9)
extern unsigned door_camera_stops;
void door_host_misuse(unsigned way);      // 0 to 6: these ways one by one, to show that each is seen
// A small camera with a cache, for copies: the processor sees only what stands in "buffer" (the cache), the copy engine only "behind" and "area" (the
// memory) and "pictures". Begin and end of a buffer move the bytes between the two, by their direction. Empty after door_host_reset(): then nothing is
// moved. With an area Canon's grant gives its place and size, without one numbers made from the handle
extern struct door_memory {
    unsigned char *buffer, *behind;       // the same bytes, as the processor and as the memory have them
    uint32_t buffer_bytes;
    unsigned char *area;
    uint64_t area_address;
    uint32_t area_bytes;
    unsigned char *pictures;              // Canon's live pictures, one behind the other
    uint64_t pictures_address;
    uint32_t pictures_bytes;
    unsigned copies_missed;               // so many copies say "done" and bring nothing
} door_memory;
#define PORT_BUS_LOW 0x4C3E71A0u          /* lower half of the address that Canon gives a buffer of the CPU */
// Reads as this driver once did: one begin, the copy, one end, all with this direction. 0: every service said good
int door_host_one_direction_read(void *buffer, uint64_t source, uint32_t bytes, uint32_t direction);
extern unsigned door_interrupts_off;      // 1: now
extern unsigned door_triggered_with_interrupts_off;
extern uint32_t door_reader_sizes[12];    // of the last call
extern void (*door_granted)(uint32_t argument, uint32_t handle);              // of the last question
extern uint32_t door_granted_argument;
extern void (*door_receiver)(uint32_t argument);                              // of the last registration
uint32_t door_host_own_receiver(void);    // our receiver as Canon keeps it: the same for each part
void door_host_end_deliver(uint32_t which);                                   // the interrupt of a part calls it. which: enum pass_receiver
void door_host_reset(void);
#endif
