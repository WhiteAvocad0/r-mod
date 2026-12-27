/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Only calculation: no hardware, nothing of Canon's is read or called.
 * What was chosen on R Mod's page in Canon's menu (video_settings.h). Memory only; video_settings_file.c has the file. */
#include "scopes.h"
#include "video_line.h"
#include "video_settings.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

struct video_settings_state video_settings_state;
#define S video_settings_state
_Static_assert(VIDEO_SETTINGS <= VIDEO_SETTINGS_ROOM && VIDEO_SETTINGS_ROOM % 4u == 0u && VIDEO_SETTINGS_FIRST % 4u == 0u, "a byte for each setting, whole words in the file");

/* How many values, and which one counts until another is chosen */
static const struct { uint8_t values, start; } settings[VIDEO_SETTINGS] DATA = {
    [VIDEO_SET_SCOPE_REAR] = {2u, VIDEO_ON},      [VIDEO_SET_SCOPE_FINDER] = {2u, VIDEO_OFF},
    [VIDEO_SET_SCOPE_KIND] = {2u, 0u},            [VIDEO_SET_SCOPE_OPACITY] = {6u, 0u},
    [VIDEO_SET_WAVEFORM_SIZE] = {3u, 0u},         [VIDEO_SET_WAVEFORM_SIDE] = {2u, 0u},
    [VIDEO_SET_WAVEFORM_TYPE] = {5u, VIDEO_TYPE_LINE},         [VIDEO_SET_WAVEFORM_GAIN] = {3u, VIDEO_GAIN_NONE},
    [VIDEO_SET_WAVEFORM_LEVEL] = {7u, 0u},        [VIDEO_SET_WAVEFORM_SCALE] = {2u, VIDEO_ON},
    [VIDEO_SET_VECTOR_SIDE] = {2u, 0u},           [VIDEO_SET_VECTOR_GAIN] = {3u, VIDEO_GAIN_NONE},
    [VIDEO_SET_VECTOR_SCALE] = {2u, VIDEO_ON},    [VIDEO_SET_COLOUR_KEY] = {2u, VIDEO_ON},
    [VIDEO_SET_MARKERS] = {2u, VIDEO_ON},         [VIDEO_SET_CANON_HISTOGRAM] = {2u, VIDEO_HISTOGRAM_HIDE},
    [VIDEO_SET_TRACE_ATTACK] = {3u, 0u},          [VIDEO_SET_TRACE_PERSISTENCE] = {3u, 0u},
    [VIDEO_SET_VECTOR_TYPE] = {2u, 0u},           [VIDEO_SET_VECTOR_SIZE] = {3u, VIDEO_NORMAL},
    [VIDEO_SET_SCOPE_TAP] = {3u, VIDEO_TAP_OFF},  [VIDEO_SET_QUICK_BUTTON] = {3u, VIDEO_BUTTON_DOF},
    [VIDEO_SET_QUICK_HINT] = {2u, VIDEO_ON},
};

/* The number of each type of the waveform in the file. A new type gets the next number, wherever it stands in the list, so a file means the same type to
 * every image; one that does not know the type takes the first. */
static const uint8_t type_in_file[] DATA = {
    [VIDEO_TYPE_LINE] = 0u, [VIDEO_TYPE_RGB] = 1u, [VIDEO_TYPE_YPBPR] = 2u, [VIDEO_TYPE_SPOT] = 3u, [VIDEO_TYPE_ONE_LINE] = 4u,
};
#define TYPES (sizeof type_in_file)
#define VECTOR_FULLSCREEN_WAS 3u /* of the gain, in files from before the vectorscope had a size of its own */

/* The other task sees what was written before this point first */
#define BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)


/* The byte of the file. What the menu has chosen since the start goes before what the file says. */
CODE static uint32_t raw(uint32_t setting)
{
    const uint32_t chosen = S.menu[setting];
    return chosen ? chosen : S.stored[setting];
}

/* A value that the list does not have, from a damaged file or another version, counts as the start value: this one alone */
CODE static uint32_t value_of(uint32_t setting, uint32_t byte)
{
    return byte && byte <= video_setting_values(setting) ? byte - 1u : settings[setting].start;
}

CODE uint32_t video_setting_most(uint32_t setting)
{
    return settings[setting].values;
}

/* 1: the vectorscope has a size other than Normal */
CODE static uint32_t vector_is_larger(void)
{
    const uint32_t byte = raw(VIDEO_SET_VECTOR_SIZE);
    return byte > VIDEO_NORMAL + 1u && byte <= VIDEO_FULLSCREEN + 1u;
}

/* The two highest first levels are there only while a quarter of the levels fills the height.
 * Gain 4x and a larger size of the vectorscope would enlarge its cells eight times. The layer has a bit for twice and one for four times, and nobody has
 * seen it with both, so the one is not there while the other is chosen. If a file has both, the size counts, and the gain begins at 1x again. */
CODE uint32_t video_setting_values(uint32_t setting)
{
    if (setting == VIDEO_SET_WAVEFORM_LEVEL && raw(VIDEO_SET_WAVEFORM_GAIN) != VIDEO_GAIN_FOUR + 1u)
        return VIDEO_LEVELS_TWICE;
    if (setting == VIDEO_SET_VECTOR_GAIN && vector_is_larger())
        return VIDEO_GAIN_FOUR;
    if (setting == VIDEO_SET_VECTOR_SIZE && video_setting_chosen(VIDEO_SET_VECTOR_GAIN) == VIDEO_GAIN_FOUR)
        return VIDEO_NORMAL + 1u;
    return settings[setting].values;
}

CODE uint32_t video_setting_chosen(uint32_t setting)
{
    return value_of(setting, raw(setting));
}

CODE uint32_t video_setting_is(uint32_t setting, uint32_t value)
{
    return __atomic_load_n(&S.used[setting], __ATOMIC_RELAXED) == value + 1u; /* the key to the colours asks on Canon's GUI task too */
}

CODE uint32_t video_setting_used(uint32_t setting)
{
    const uint32_t used = S.used[setting];
    return used ? used - 1u : settings[setting].start;
}

/* What the menu has chosen since the start, else what the file says, or 0 */
CODE static uint32_t line_word(void)
{
    const uint32_t line = S.line;
    return line ? line : S.line_stored;
}

CODE uint32_t video_line(void)
{
    const uint32_t line = line_word();
    return line & VIDEO_LINE_CHOSEN ? line & (VIDEO_LINE_CHOSEN - 1u) : VIDEO_LINE_MIDDLE;
}

CODE void video_line_choose(uint32_t part)
{
    if (part == video_line())
        return;
    S.line = part | VIDEO_LINE_CHOSEN;
    BARRIER(); /* the line before the count */
    S.count = S.count + 1u;
}

#ifdef R5_QUICK_ROW
CODE uint32_t video_place(uint32_t vector)
{
    return S.place[vector] & VIDEO_PLACE_BITS;
}

CODE void video_place_choose(uint32_t vector, uint32_t place)
{
    if (S.place[vector] == (place | VIDEO_PLACE_SINCE_START)) /* the same place still counts once: the file with another one may come later */
        return;
    S.place[vector] = place | VIDEO_PLACE_SINCE_START;
    BARRIER(); /* the place before the count */
    S.count = S.count + 1u;
}
#endif

CODE void video_setting_choose(uint32_t setting, uint32_t value)
{
    if (value >= video_setting_values(setting))
        return;
#ifdef R5_QUICK_ROW
    /* Right or Left, also the one that was chosen before: a diagram that was moved goes there */
    if (setting == VIDEO_SET_WAVEFORM_SIDE || setting == VIDEO_SET_VECTOR_SIDE)
        video_place_choose(setting == VIDEO_SET_VECTOR_SIDE, 0u);
#endif
    if (value == video_setting_chosen(setting))
        return;
    /* First the level, then the gain that does not have it: it becomes the highest one that is left */
    if (setting == VIDEO_SET_WAVEFORM_GAIN && video_setting_chosen(VIDEO_SET_WAVEFORM_LEVEL) >= VIDEO_LEVELS_TWICE) {
        S.menu[VIDEO_SET_WAVEFORM_LEVEL] = VIDEO_LEVELS_TWICE;
        BARRIER();
    }
    S.menu[setting] = (uint8_t)(value + 1u);
    BARRIER(); /* the value before the count */
    S.count = S.count + 1u;
}

/* The diagram as scopes.h numbers it, or 0: it is off on both displays. Y, Pb, Pr is the parade with other signals. */
CODE static uint32_t scope_used(void)
{
    if (!video_setting_is(VIDEO_SET_SCOPE_REAR, VIDEO_ON) && !video_setting_is(VIDEO_SET_SCOPE_FINDER, VIDEO_ON))
        return 0u;
    if (video_setting_is(VIDEO_SET_SCOPE_KIND, VIDEO_KIND_VECTOR))
        return SCOPES_VECTORSCOPE;
    return video_setting_used(VIDEO_SET_WAVEFORM_TYPE) < VIDEO_TYPE_RGB ? SCOPES_WAVEFORM : SCOPES_PARADE;
}

/* The word that the diagrams, the lines and the hook of the opening read (video_menu.h). In an image with the menu the worker alone writes it. */
CODE void video_settings_use(void)
{
    uint32_t changed = 0u;
    for (uint32_t i = 0u; i < VIDEO_SETTINGS; ++i) {
        const uint32_t now = video_setting_chosen(i) + 1u;
        changed |= i < VIDEO_SET_SCOPE_TAP && now != S.used[i]; /* those from there on do not change a diagram */
        __atomic_store_n(&S.used[i], (uint8_t)now, __ATOMIC_RELAXED);
    }
    const uint32_t line = video_line();
    changed |= line != S.line_used;
    S.line_used = line;
    S.changes += changed;
    video_choice_state.choice = VIDEO_CHOSEN | scope_used() | (video_setting_is(VIDEO_SET_MARKERS, VIDEO_ON) ? VIDEO_MARKERS : 0u);
}

/* The byte of the file for one of the memory */
CODE static uint32_t byte_for_file(uint32_t setting)
{
    const uint32_t byte = raw(setting);
    return setting == VIDEO_SET_WAVEFORM_TYPE && byte && byte <= TYPES ? type_in_file[byte - 1u] + 1u : byte;
}

/* And back */
CODE static uint32_t byte_from_file(uint32_t setting, uint32_t byte)
{
    if (setting == VIDEO_SET_WAVEFORM_TYPE)
        for (uint32_t type = 0u; type < TYPES; ++type)
            if (byte == type_in_file[type] + 1u)
                return type + 1u;
    return byte;
}

/* The word of the file with the byte of this setting */
CODE static uint32_t word_of(uint32_t setting)
{
    return setting < VIDEO_SETTINGS_FIRST ? 1u + setting / 4u : VIDEO_WORD_ROWS + (setting - VIDEO_SETTINGS_FIRST) / 4u;
}

CODE void video_settings_to_file(volatile uint32_t *words)
{
    uint32_t count = VIDEO_SETTINGS;
    for (uint32_t i = 0u; i < VIDEO_SETTINGS_ROOM; i += 4u) {
        uint32_t four = 0u;
        for (uint32_t k = 0u; k < 4u; ++k) {
            const uint32_t byte = byte_for_file(i + k);
            four |= byte << 8u * k;
            if (byte && i + k >= count) /* a setting of a newer image */
                count = i + k + 1u;
        }
        words[word_of(i)] = four;
    }
    words[0] = count;
#ifdef R5_QUICK_ROW
    words[VIDEO_WORD_PLACES] = video_place(0u) | video_place(1u) << 16;
#else
    words[VIDEO_WORD_PLACES] = 0u;
#endif
    words[VIDEO_WORD_LINE] = line_word();
}

CODE void video_settings_from_file(const uint32_t *words)
{
    const uint32_t count = words[0];
    for (uint32_t i = 0u; i < VIDEO_SETTINGS_ROOM; ++i)
        S.stored[i] = i < count ? (uint8_t)byte_from_file(i, words[word_of(i)] >> 8u * (i & 3u) & 0xFFu) : 0u;
    if (S.stored[VIDEO_SET_VECTOR_GAIN] == VECTOR_FULLSCREEN_WAS + 1u) {
        S.stored[VIDEO_SET_VECTOR_GAIN] = VIDEO_GAIN_NONE + 1u;
        S.stored[VIDEO_SET_VECTOR_SIZE] = VIDEO_FULLSCREEN + 1u;
    }
#ifdef R5_QUICK_ROW
    for (uint32_t vector = 0u; vector < 2u; ++vector) /* whatever the file says: scopes_look.c keeps the diagram inside the picture */
        if (!(S.place[vector] & VIDEO_PLACE_SINCE_START))
            S.place[vector] = words[VIDEO_WORD_PLACES] >> 16u * vector & VIDEO_PLACE_BITS;
#endif
    S.line_stored = words[VIDEO_WORD_LINE] & (VIDEO_LINE_CHOSEN | (VIDEO_LINE_CHOSEN - 1u));
    BARRIER(); /* the values before the count */
    S.read = S.read + 1u;
}

/* The diagram of an image without the menu, 0: off */
CODE static void scope_from_choice(uint32_t scope)
{
    S.stored[VIDEO_SET_SCOPE_REAR] = 1u + (scope ? VIDEO_ON : VIDEO_OFF);
    if (scope)
        S.stored[VIDEO_SET_SCOPE_KIND] = 1u + (scope == SCOPES_VECTORSCOPE ? VIDEO_KIND_VECTOR : 0u);
    if (scope == SCOPES_WAVEFORM && S.stored[VIDEO_SET_WAVEFORM_TYPE] > VIDEO_TYPE_RGB) /* the types in front of RGB are all its waveform */
        S.stored[VIDEO_SET_WAVEFORM_TYPE] = 1u;
    if (scope == SCOPES_PARADE && S.stored[VIDEO_SET_WAVEFORM_TYPE] != 1u + VIDEO_TYPE_YPBPR) /* that is its parade too */
        S.stored[VIDEO_SET_WAVEFORM_TYPE] = 1u + VIDEO_TYPE_RGB;
}

/* Such an image knows the diagram on the rear screen and the lines. The rest stays: without a file with settings that is 0, the start value.
 * Its "off" is also a diagram that it does not know, so only what it has changed counts. */
CODE void video_settings_from_choice(uint32_t choice, uint32_t before)
{
    const uint32_t changed = before ? choice ^ before : VIDEO_SCOPE | VIDEO_MARKERS;
    if (changed & VIDEO_SCOPE)
        scope_from_choice(choice & VIDEO_SCOPE);
    if (changed & VIDEO_MARKERS)
        S.stored[VIDEO_SET_MARKERS] = 1u + (choice & VIDEO_MARKERS ? VIDEO_ON : VIDEO_OFF);
    BARRIER();
    S.read = S.read + 1u;
}
