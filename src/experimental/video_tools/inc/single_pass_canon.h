/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_SINGLE_PASS_CANON_H
#define R5_SINGLE_PASS_CANON_H
#include <stdint.h>
#include "../../../r5_221/canon_names.h"
/* Declarations, no hardware.
 * What comes from outside for the diagrams in the movie modes whose live view feeds no waveform unit (8K, 4K at 100 and 120 pictures a second): the
 * parts that count one small live picture, Canon's functions for them, and the words that say whether Canon needs one of them.
 *
 * The picture goes through a chain: memory reader, port, cutter, scaler, counter, writer. The names of the registers and words say what is known of
 * them. "Value" beside a register: always this one, with a meaning nobody knows; it was read, not thought out.
 *
 * The camera's table is in single_pass_door_driver.c; a test puts in its own. */
struct single_pass_api {
    uint32_t (*read)(uint32_t address);   /* the tests only: in the camera WORD() of single_pass_words.h is the word itself */
    void (*write)(uint32_t address, uint32_t value);
    uint32_t (*core)(void);               /* which core of the processor runs this: 0 or 1 */
    void (*to_core)(uint32_t core);       /* binds the task that calls it to a core. Only from a task, with the interrupts on */
    uint32_t (*quiet)(void);              /* no interrupts on this core, for a few us; the answer is for loud() */
    void (*loud)(uint32_t before);
    void (*sleep)(uint32_t ms);
    uint32_t (*semaphore_make)(const char *name, uint32_t full); /* odd: Canon has none for us */
    int (*semaphore_take)(uint32_t semaphore, uint32_t ms); /* 0: it is ours. ms 0 would wait for ever */
    int (*semaphore_give)(uint32_t semaphore); /* 0: good */
    /* Memory that Canon lends and wants back: the answer comes later, in a task of Canon's */
    void (*area_ask)(uint32_t area, void (*granted)(uint32_t argument, uint32_t handle), uint32_t argument);
    void (*area_return)(uint32_t handle, void (*returned)(uint32_t argument), uint32_t argument);
    uint64_t (*area_address)(uint32_t handle, uint32_t part, uint32_t wanted_bytes);
    uint32_t (*area_size)(uint32_t handle, uint32_t part);
    /* The copy engine, and a buffer of the processor for it. 0: good */
    int32_t (*copy)(uint32_t to_low, uint32_t to_high, uint32_t from_low, uint32_t from_high, uint32_t bytes, uint32_t channel, uint32_t mode);
    int32_t (*buffer_begin)(uint32_t address_of_bus[2], uint32_t address, uint32_t bytes, uint32_t operation, uint32_t mode);
    int32_t (*buffer_end)(uint32_t address, uint32_t bytes, uint32_t operation, uint32_t mode);
    void (*users_add)(const uint32_t *units); /* so that the units keep their clock */
    void (*users_remove)(const uint32_t *units);
    /* The memory reader. Each function takes the number of the reader first */
    void (*reader_prepare)(uint32_t channel);
    void (*reader_address)(uint32_t channel, uint32_t zero, uint32_t low, uint32_t window);
    void (*reader_sizes)(uint32_t channel, uint32_t format, uint32_t columns, const uint32_t *sizes);
    void (*reader_mode)(uint32_t channel, uint32_t mode);
    void (*reader_format)(uint32_t channel, uint32_t format, uint32_t neutral);
    void (*reader_reset)(uint32_t channel);
    void (*reader_start)(uint32_t channel);
    void (*reader_after_end)(uint32_t channel);
    void (*reader_stop)(uint32_t channel, void (*receiver)(uint32_t argument), uint32_t argument);
    void (*reader_control_off)(uint32_t channel);
    void (*reader_end_receiver_set)(uint32_t channel, void (*receiver)(uint32_t argument), uint32_t argument);
    void (*reader_receivers_remove)(uint32_t channel);
    /* Who is told what writer and counter have done */
    void (*writer_receiver_set)(uint32_t unit, uint32_t events, void (*receiver)(uint32_t argument), uint32_t argument);
    void (*writer_receiver_remove)(uint32_t unit, uint32_t events);
    void (*counter_receiver_set)(uint32_t unit, uint32_t bit, uint32_t function, uint32_t argument);
    /* 1: all numbers above and below are those of this firmware. 0: some are not known on it, and nothing else of this table may be used */
    uint32_t (*numbers_known)(void);
};
extern const struct single_pass_api single_pass_api;

/* --- Canon's small live picture: two bytes a pixel in the order Cb Y Cr Y, colours with a sign, no gap between the lines --- */
#define LIVE_PICTURE_WIDTH 640u
#define LIVE_PICTURE_LINES 360u
#define LIVE_PICTURE_LINES_WIDE 338u /* in the modes 17:9 */
#define LIVE_PICTURE_PIXEL_BYTES 2u
#define LIVE_PICTURE_CONTEXT CANON_LIVE_RING /* pointer to the context */
#define LIVE_PICTURE_NEXT CANON_LIVE_RING_NEXT /* in the context: bits 16 to 23 = the buffer that is filled next */
#define LIVE_PICTURE_RECORDS 0x40u /* in the context: the first record */
#define LIVE_PICTURE_BUFFERS 4u /* the newest one that is surely whole is two before the next one */

struct live_picture_record {
    uint32_t whole;                       /* 1: the picture is complete */
    uint32_t frame;                       /* number of the frame */
    uint32_t unknown_before[2];
    uint32_t address_low, address_high;
    uint32_t width, width_again;
    uint32_t lines;
    uint32_t unknown_behind[31];
};
_Static_assert(sizeof(struct live_picture_record) == 0xA0u, "distance of the records");

/* --- Each of the four units has these eight: CLOCK 1 = on. PULSE takes 80000000 at opening and closing. RESET: 0, then 80000000 = released.
 * HOLD while the reset is pulsed. TRIGGER 0 = none from outside. CONTROL, lowest two bits: 2 closed, 0 runs with the data, 3 waits for Canon's
 * trigger. INPUT_MODE 0. SOURCE: who feeds the unit, 0 = nobody; a source over another one stops the camera --- */
#define UNIT_PULSE 0x80000000u /* for PULSE and RESET */
#define UNIT_CONTROL_BITS 3u
#define UNIT_CONTROL_RUNS 0u
#define UNIT_CONTROL_CLOSED 2u

/* Cutter */
#define CUTTER_CLOCK (CANON_ENGINE_REGISTERS + 0x64u)
#define CUTTER_PULSE (CANON_CUTTER_REGISTERS + 0x8u)
#define CUTTER_RESET (CANON_ENGINE_REGISTERS + 0x184u)
#define CUTTER_HOLD (CANON_CUTTER_REGISTERS + 0xCu) /* 1 during the reset, 0 after it */
#define CUTTER_TRIGGER (CANON_ENGINE_REGISTERS + 0x26Cu)
#define CUTTER_CONTROL (CANON_ENGINE_REGISTERS + 0x56Cu)
#define CUTTER_INPUT_MODE (CANON_ENGINE_REGISTERS + 0x3DCu)
#define CUTTER_SOURCE (CANON_ENGINE_REGISTERS + 0x3D8u)
#define CUTTER_SOURCE_PORT 2u
#define CUTTER_SETTING (CANON_CUTTER_REGISTERS + 0x10u) /* value 1 */
#define CUTTER_SETTING_VALUE 1u
#define CUTTER_SIZE (CANON_CUTTER_REGISTERS + 0x34u)
#define CUTTER_BORDERS (CANON_CUTTER_REGISTERS + 0x58u) /* six words: three for columns, three for lines; only the last of the three is used */
#define CUTTER_BORDERS_AGAIN (CANON_CUTTER_REGISTERS + 0x88u) /* the same six once more */
#define CUTTER_NO_BORDER 0xFFFFFFFFu /* probably: border of a strip that is not used */

/* Scaler */
#define SCALER_CLOCK (CANON_ENGINE_REGISTERS + 0x18u)
#define SCALER_PULSE (CANON_SCALER_REGISTERS + 0x8u)
#define SCALER_RESET (CANON_ENGINE_REGISTERS + 0x138u)
#define SCALER_HOLD (CANON_SCALER_REGISTERS + 0xCu) /* 11 (hex) during the reset, 0 before its release */
#define SCALER_HOLD_VALUE 0x11u
#define SCALER_TRIGGER (CANON_ENGINE_REGISTERS + 0x220u)
#define SCALER_CONTROL (CANON_ENGINE_REGISTERS + 0x520u)
#define SCALER_INPUT_MODE (CANON_ENGINE_REGISTERS + 0x344u)
#define SCALER_SOURCE (CANON_ENGINE_REGISTERS + 0x340u)
#define SCALER_SOURCE_CUTTER 0x24u
#define SCALER_ACROSS (CANON_SCALER_REGISTERS + 0x100u) /* six words: ratio, step, four of the filter */
#define SCALER_DOWN (CANON_SCALER_REGISTERS + 0x200u) /* three words: ratio, step, one of the filter; always 1:1 */
#define SCALER_SIZE_IN (CANON_SCALER_REGISTERS + 0x160u)
#define SCALER_LAST_COLUMN (CANON_SCALER_REGISTERS + 0x16Cu) /* of the output; a larger one makes the writer leave its line */
#define SCALER_SIZE_OUT (CANON_SCALER_REGISTERS + 0x254u)
#define SCALER_SIZE_OUT_AGAIN (CANON_SCALER_REGISTERS + 0x31Cu)
#define SCALER_LAST_LINE (CANON_SCALER_REGISTERS + 0x260u) /* in the upper half */
#define SCALER_GAPS (CANON_SCALER_REGISTERS + 0x328u) /* three words */
#define SCALER_STEP_ONE 0x08000000u /* the step of 1:1 */
#define SCALER_FILTER_1_TO_1 {1u, 0u, 0u, 0u}
#define SCALER_FILTER_5_TO_8 {0x000A0000u, 0x000D0001u, 0x000E0000u, 2u} /* single meaning not known */
#define UNIT_GAPS {0x10u, 0x10u, 0x20u} /* probably: gaps between lines; the same in scaler, counter and port */

/* Counter. TYPE: how the counts are laid out */
#define COUNTER_CLOCK (CANON_ENGINE_REGISTERS + 0x4Cu)
#define COUNTER_PULSE (CANON_COUNTER_REGISTERS + 0x8u)
#define COUNTER_RESET (CANON_ENGINE_REGISTERS + 0x16Cu)
#define COUNTER_HOLD (CANON_COUNTER_REGISTERS + 0xCu) /* 0 during the reset and while the counter is emptied, 1 after it */
#define COUNTER_TRIGGER (CANON_ENGINE_REGISTERS + 0x254u)
#define COUNTER_CONTROL (CANON_ENGINE_REGISTERS + 0x554u)
#define COUNTER_INPUT_MODE (CANON_ENGINE_REGISTERS + 0x3ACu)
#define COUNTER_SOURCE (CANON_ENGINE_REGISTERS + 0x3A8u)
#define COUNTER_SOURCE_SCALER 0x0Du
#define COUNTER_EMPTY (CANON_COUNTER_REGISTERS + 0x10u) /* 1: the unit clears its own memory */
#define COUNTER_COUNT (CANON_COUNTER_REGISTERS + 0x14u) /* 1, after its control is 0 */
#define COUNTER_SIZE (CANON_COUNTER_REGISTERS + 0x2Cu)
#define COUNTER_SETTING (CANON_COUNTER_REGISTERS + 0x30u) /* value 00010001 */
#define COUNTER_SETTING_VALUE 0x00010001u
#define COUNTER_LIMITS_IN (CANON_COUNTER_REGISTERS + 0x38u) /* highest level << 16 | lowest level */
#define COUNTER_TO_RGB (CANON_COUNTER_REGISTERS + 0x3Cu) /* nine words: for R, G, B each the factor of Y, Cb, Cr; 1000 (hex) = 1, 15 bits with sign */
#define COUNTER_ZERO (CANON_COUNTER_REGISTERS + 0xA4u) /* value 0 */
#define COUNTER_FIRST_LEVEL (CANON_COUNTER_REGISTERS + 0xA8u) /* in the upper half */
#define COUNTER_LIMITS_OUT (CANON_COUNTER_REGISTERS + 0xB0u) /* highest level << 16 */
#define COUNTER_HIGHEST (CANON_COUNTER_REGISTERS + 0xB8u) /* value 3FF */
#define COUNTER_HIGHEST_VALUE 0x3FFu
#define COUNTER_TO_LEVELS (CANON_COUNTER_REGISTERS + 0xBCu) /* nine words: for Y, Cb, Cr each the factor of G, B, R; 400 (hex) = 1, 13 bits with sign */
#define COUNTER_TYPE (CANON_COUNTER_REGISTERS + 0x104u)
#define COUNTER_TYPE_BRIGHTNESS 0u
#define COUNTER_TYPE_YPBPR 2u
#define COUNTER_TYPE_RGB 4u
#define COUNTER_TYPE_VECTORSCOPE 8u
#define COUNTER_UP_TO_2048 (CANON_COUNTER_REGISTERS + 0x10Cu) /* 1: at most 2048 columns */
#define COUNTER_WINDOW (CANON_COUNTER_REGISTERS + 0x110u) /* 0: all levels; for three colours side by side the first level in the upper half */
#define COUNTER_WINDOW_HALF 1u
#define COUNTER_WINDOW_QUARTER 2u
#define COUNTER_UP_TO_2048_AGAIN (CANON_COUNTER_REGISTERS + 0x114u) /* bit 0 */
#define COUNTER_GAPS (CANON_COUNTER_REGISTERS + 0x18Cu) /* three words */
#define COUNTER_EVENT_MASK (CANON_ENGINE_REGISTERS + 0x7C4u) /* 0: the event comes as interrupt 0x1C5 */
#define COUNTER_EVENT_DONE (CANON_ENGINE_REGISTERS + 0x7C8u) /* 1 acknowledges */

/* Writer */
#define WRITER_CLOCK (CANON_ENGINE_REGISTERS + 0x74u)
#define WRITER_PULSE (CANON_WRITER_2_REGISTERS + 0x8u)
#define WRITER_RESET (CANON_ENGINE_REGISTERS + 0x194u)
#define WRITER_TRIGGER (CANON_ENGINE_REGISTERS + 0x288u)
#define WRITER_CONTROL (CANON_ENGINE_REGISTERS + 0x57Cu)
#define WRITER_INPUT_MODE (CANON_ENGINE_REGISTERS + 0x3FCu)
#define WRITER_SOURCE (CANON_ENGINE_REGISTERS + 0x3F8u)
#define WRITER_SOURCE_COUNTER 0x1Eu
#define WRITER_SETTING (CANON_WRITER_2_REGISTERS + 0x18u) /* value 510 */
#define WRITER_SETTING_VALUE 0x510u
#define WRITER_CELLS (CANON_WRITER_2_REGISTERS + 0x1Cu)
#define WRITER_SHAPE (CANON_WRITER_2_REGISTERS + 0x20u) /* value 1020007F */
#define WRITER_SHAPE_VALUE 0x1020007Fu
#define WRITER_BLOCK_BYTES (CANON_WRITER_2_REGISTERS + 0x24u)
#define WRITER_BLOCK_BYTES_AGAIN (CANON_WRITER_2_REGISTERS + 0x28u) /* always one block */
#define WRITER_LINES (CANON_WRITER_2_REGISTERS + 0x2Cu)
#define WRITER_LINES_AGAIN (CANON_WRITER_2_REGISTERS + 0x30u) /* always one block */
#define WRITER_BLOCKS (CANON_WRITER_2_REGISTERS + 0x34u)
#define WRITER_ADDRESS (CANON_WRITER_2_REGISTERS + 0x3Cu) /* low half of the address */
#define WRITER_NEXT_LINE (CANON_WRITER_2_REGISTERS + 0x44u) /* three words */
#define WRITER_NEXT_BLOCK (CANON_WRITER_2_REGISTERS + 0x50u) /* the three ways to the next block do not stand in a row */
#define WRITER_NEXT_BLOCK_ACROSS (CANON_WRITER_2_REGISTERS + 0x58u)
#define WRITER_NEXT_BLOCK_ROW (CANON_WRITER_2_REGISTERS + 0x5Cu)
#define WRITER_BLOCK_BACK (CANON_WRITER_2_REGISTERS + 0x60u) /* three words */
#define WRITER_LINE_BACK (CANON_WRITER_2_REGISTERS + 0x78u)
#define WRITER_WINDOW (CANON_WRITER_2_REGISTERS + 0x98u) /* lowest bits: the window of the memory */
#define WRITER_STOP (CANON_WRITER_2_REGISTERS + 0xA4u) /* 1 asks for a stop, answered by event 6 */
#define WRITER_EVENTS (CANON_ENGINE_REGISTERS + 0x6DCu) /* read only */
#define WRITER_EVENT_BITS 0x7Fu

/* Port, and who feeds it */
#define PORT_ON (CANON_PORT_REGISTERS + 0x4u)
#define PORT_PULSE CANON_PORT_REGISTERS
#define PORT_RESET (CANON_PORT_REGISTERS + 0x18u)
#define PORT_PULSE_OPENING (CANON_PORT_REGISTERS + 0x1Cu)
#define PORT_RESET_SHARED CANON_PORT_PULSE
#define PORT_ZEROS (CANON_PORT_REGISTERS + 0x20u) /* two words, 0 */
#define PORT_STARTS (CANON_PORT_REGISTERS + 0x40u) /* two words, 0 */
#define PORT_SIZE (CANON_PORT_REGISTERS + 0x48u)
#define PORT_ZERO (CANON_PORT_REGISTERS + 0x4Cu) /* value 0 */
#define PORT_GAPS (CANON_PORT_REGISTERS + 0x50u) /* three words */
#define PORT_UNIT_RESET (CANON_ENGINE_REGISTERS + 0x104u)
#define PORT_UNIT_CONTROL (CANON_ENGINE_REGISTERS + 0x504u)
#define PORT_SELECTOR (CANON_PORT_READERS + 0x4u) /* the reader that feeds the port; 0 before another one goes in, else the camera stops */
#define PORT_SELECTOR_READER 0x17u /* channel 0x56 with 8-bit 4:2:2 */
#define PORT_SELECTOR_BESIDE (CANON_PORT_READERS + 0x8u)
#define PORT_TRIGGER CANON_PORT_TRIGGER
#define LIVE_PORT_SELECTOR CANON_PORT_READERS /* the port of live view */
#define LIVE_PORT_SELECTOR_LIVE_VIEW 7u

/* Reader, only to look: Canon's driver writes it and keeps books on it in RAM */
#define READER_STATUS (CANON_READER_REGISTERS + 0x2Cu) /* bit 0 end, bit 2 stopped */
#define READER_ENABLE (CANON_READER_REGISTERS + 0x34u)
#define READER_PICTURE_END (CANON_READER_REGISTERS + 0xD8u) /* behind the last byte of the last picture */
#define READER_SIGN CANON_READER_COLOUR_SIGN /* lowest two bits */
#define READER_SIGN_BITS 3u
#define READER_SIGN_SIGNED 0u /* colours with a sign: Canon's small live picture */
#define READER_SIGN_OFFSET 2u /* colours with neutral 0x80 */
#define READER_COLOURS_SIGNED 0u /* the same two for Canon's service that sets the format; any other value stops the camera */
#define READER_COLOURS_OFFSET 1u

/* --- Words in RAM that say whether a part is free --- */
#define POWER_OFF_STATE CANON_CAMERA_SWITCHES_OFF /* not 0: the camera switches off */
#define GUI_SETTINGS_POINTER CANON_GUI_SETTINGS
#define GUI_STATE_MOVIE_SELECT 0x214u /* there: 1 in a movie mode */
#define RECORDER_STATE CANON_RECORDING_STATE
#define LIVE_FRAME_COUNT CANON_LIVE_FRAME_NUMBER
#define CONDUCTOR_POINTER CANON_LIVE_VIEW_STATE
#define CONDUCTOR_SHOOTING_TYPE 0x9ECu /* there: one of the next two in movie live view */
#define LIVE_VIEW_STANDBY 3u
#define LIVE_VIEW_CLIP 4u
#define LIVE_DRIVE_MODE CANON_DRIVE_MODE
#define DRIVE_MODE_HDR 28u /* of LIVE_DRIVE_MODE: HDR movie, Canon opens our reader itself */
#define DRIVE_MODE_HDR_SECOND 38u
#define DISPLAY_TYPE CANON_DISPLAY_OUTPUT
#define DISPLAY_VIEWFINDER 1u /* of DISPLAY_TYPE; above it 4K over HDMI */
#define DISPLAY_AREAS_USED CANON_DISPLAY_MEMORY_USE
#define DISPLAY_FLAG_HDMI 4u /* of DISPLAY_AREAS_USED */

#define READER_HOLD CANON_READER_HOLD
#define READER_PARTNER (CANON_READER_PARTNERS + 0x158u)
#define READER_PARTNER_VALUE CANON_READER_PARTNER_OF_OURS
#define READER_PARTNERS CANON_READER_PARTNERS /* one word for each channel; that of our reader is READER_PARTNER */
#define READER_CHANNELS 118u
#define READER_CHANNEL 0x56u
#define READER_END_RECEIVER (CANON_READER_END_RECEIVERS + 0x2B0u) /* its argument stands directly behind it */
#define READER_STOP_RECEIVER CANON_READER_STOP_RECEIVER /* the same */
#define READER_NOBODY CANON_READER_NOBODY /* what Canon leaves in both places when nobody waits */
#define READER_LIVE_END_RECEIVER (CANON_READER_END_RECEIVERS + 0x298u) /* of channel 0x53, the reader of live view */
#define READER_LIVE_END_FUNCTION CANON_LIVE_READER_RECEIVER /* what stands there in movie live view */

#define MEMORY_CONFIG CANON_MEMORY_CONFIG
#define MEMORY_CONFIG_SECOND (CANON_MEMORY_CONFIG + 0x4u)
#define MEMORY_MOVIE 1u /* in both words: the configuration of movie live view */
#define MEMORY_SEMAPHORE CANON_MEMORY_CONFIG_LOCK
#define MEMORY_LIST_LOADED CANON_MEMORY_LISTS_LOADED /* a byte, like the five rights */
#define MEMORY_RIGHT_READER (CANON_MEMORY_RIGHTS_READER + 0x1u) /* channel 0x56 in window 3 */
#define MEMORY_RIGHT_LIVE_READER (CANON_MEMORY_RIGHTS_LIVE + 0x2u) /* channel 0x53 in window 3 */
#define MEMORY_RIGHT_WRITER (CANON_MEMORY_RIGHTS_WRITER_2 + 0x1u) /* writer in window 3 */
#define MEMORY_RIGHT_COPY_OWN CANON_MEMORY_RIGHTS_COPY /* copy engine in window 3 */
#define MEMORY_RIGHT_COPY_PICTURE (CANON_MEMORY_RIGHTS_COPY_1 + 0x2u) /* copy engine in window 1 */

#define LIVE_PATH_ENTRY CANON_LIVE_ENTRY /* pointer */
#define LIVE_PATH_ENTRY_STATE 8u /* in the entry */
#define LIVE_PATH_ENTRY_RUNS 2u
#define LIVE_PATH_NUMBER CANON_LIVE_READER_STATE /* the same as long as the path is */
#define LIVE_PATH_FLAGS (CANON_LIVE_READER_STATE + 0x4u) /* bit 0 */
#define LIVE_PATH_ENDING CANON_LIVE_READER_ENDS /* 0 while the path is whole, as the next three: what they mean is not known */
#define LIVE_PATH_SIGN_2 CANON_LIVE_READY_3 /* 2 */
#define LIVE_PATH_SIGN_1 CANON_LIVE_READY_2 /* 1 */
#define LIVE_PATH_SIGN_1_AGAIN CANON_LIVE_READY_1 /* 1 */

#define LIVE_UNITS_USED (CANON_LIVE_UNITS + 0x8u)
#define LIVE_UNITS_WAVEFORM 0x02200000u /* these bits: Canon's own waveform is open */
#define LIVE_ONE_OUTPUT_ZERO (CANON_LIVE_UNITS + 0x20u) /* 0 with one output */
#define LIVE_ONE_OUTPUT_ZERO_SECOND (CANON_LIVE_UNITS + 0x14u) /* 0 with one output, anything with two */
#define LIVE_OUTPUT_PLACE CANON_LIVE_PICTURE_KIND
#define LIVE_OUTPUT_PLACE_VALUE 0x76u /* with one output and with two */
#define LIVE_ONE_OUTPUT (CANON_LIVE_UNITS + 0x2Cu) /* 1 one output, 0 two */
#define LIVE_TWO_OUTPUTS_PARTS (CANON_LIVE_UNITS + 0xB8u) /* not 0 with two outputs: parts in use */
#define LIVE_OUTPUTS_MODE CANON_LIVE_PATH
#define LIVE_TWO_OUTPUTS_MODE 2u /* of LIVE_OUTPUTS_MODE */
#define PORTS_MODE CANON_LIVE_PORT_USE /* 0 or 3; 1 or 2 only while no part is in use */

#define ENGINE_USERS CANON_UNIT_USERS
#define ENGINE_MOVIE_UNITS CANON_MOVIE_UNITS /* Canon's own list of units, for its two services */
#define ENGINE_UNITS 10u /* words of ENGINE_USERS that belong to this way */
#define ENGINE_USERS_LIVE_VIEW {8u, 1u, 1u, 2u, 1u, 0u, 2u, 2u, 1u, 1u} /* at least so many while live view runs. Read on 2.2.1; on the older firmwares
                                                                         * only likely, not proven: with fewer users there each count is refused, with
                                                                         * more this one check is too mild and the others have to do */
#define ENGINE_USERS_MOST 255u /* above it the word is no count but damaged */
#define ENGINE_USERS_OWN {0u, 1u, 1u, 1u, 1u, 0u, 1u, 0u, 1u, 1u} /* what our own entry adds while it is in */

#define COUNTER_RECEIVER_IN CANON_COUNTER_RECEIVER
#define COUNTER_RECEIVER_ARGUMENT (CANON_COUNTER_RECEIVER + 0x4u) /* of the counter's receiver */
#define COUNTER_RECEIVER_CANONS CANON_COUNTER_EMPTY /* the receiver that Canon's own waveform leaves there */
#define COUNTER_RECEIVER_CANONS_ARGUMENT (CANON_WAVEFORM_INPUT + 0x20u) /* its argument; the word is 0: nobody waits */
#define WRITER_RECEIVERS CANON_WRITER_2_RECEIVERS /* one word for each event */
#define WRITER_RECEIVER_EVENTS 7u
#define WRITER_EVENT_END 1u /* the last line is written */
#define WRITER_EVENT_STOPPED 6u /* the answer to a stop */
#define COLOUR_JOBS CANON_COLOUR_JOB /* two words, 0: none */

#define MEMORY_REGIONS_IN_USE CANON_MEMORY_REGIONS_USED /* a bit for each region: word r / 32, bit r & 31 */
#define MEMORY_WAITING_POINTER CANON_MEMORY_REGIONS_WAITING /* there a word for each region, 0: nobody waits */
#define MEMORY_AREA 0x1Cu /* the area that we borrow */
#define MEMORY_AREA_REGIONS {31u, 32u, 33u, 34u, 56u, CANON_MEMORY_AREA_LAST_REGION} /* that share its memory */

/* Interrupts: number of the reader, the writer and the counter in INTERRUPTS */
#define INTERRUPT_READER 0x003u /* its argument is 0 or stays the channel after any use */
#define INTERRUPT_WRITER 0x155u
#define INTERRUPT_COUNTER 0x1C5u
#define INTERRUPTS CANON_INTERRUPT_HANDLERS
#define WRITER_HANDLER CANON_WRITER_INTERRUPT /* what stands there in movie live view */
#define COUNTER_HANDLER CANON_COUNTER_INTERRUPT
#define INTERRUPT_OWNERS (CANON_INTERRUPT_HANDLERS + 0x1600u) /* two bits for each interrupt, 1 << core: word number / 16, shifted by 2 x (number & 15) */
#endif
