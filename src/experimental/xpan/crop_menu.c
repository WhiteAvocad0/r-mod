/* Opt-in --crop-ratio camera: the presets in the menu (crop_menu.h). GUI task only. */
#include "crop_menu.h"
#include "crop_ratio.h"
#include "frame_memory.h"
#include "q_label_profile.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

enum { SAY_RATIO, SAY_RANGE, SAY_BUSY };
static const char hint[] DATA = " (trash: edit)", range[] DATA = "Use 1.79:1 to 4:1", busy[] DATA = "Busy, try again";
static uint32_t open, typed, say;
static char text_in[CROP_MENU_TEXT_BYTES], line[CROP_MENU_LINE_BYTES];

#ifdef CROP_RATIO_HOST
extern uint32_t crop_ratio_host_read(uint32_t address), crop_menu_host_focus(void), crop_menu_host_open(uint32_t type);
extern void crop_menu_host_show(uint32_t row), crop_menu_host_draw(void), crop_menu_host_icon(uint32_t index);
#define read_word crop_ratio_host_read
#define focus crop_menu_host_focus
#define open_keyboard crop_menu_host_open
#define show crop_menu_host_show
#define draw crop_menu_host_draw
#define icon crop_menu_host_icon
#else
CODE static uint32_t read_word(uint32_t address)
{
    return *(const volatile uint32_t *)(uintptr_t)address;
}
CODE __attribute__((noinline)) static uint32_t page_dialog(void)
{
    return ((uint32_t (*)(uint32_t))CROP_MENU_DIALOG)(read_word(CROP_MENU_PAGE));
}
CODE static uint32_t focus(void)
{
    uint16_t id = 0u;
    uint32_t dialog = page_dialog();
    if (!dialog) /* Canon's own function would assert */
        return 0u;
    return ((uint32_t (*)(uint32_t, uint16_t *))CROP_MENU_FOCUS)(dialog, &id) ? 0u : id;
}
#define open_keyboard(type) ((uint32_t (*)(uint32_t))CROP_MENU_OPEN)(type)
#define show(row) ((void (*)(uint32_t))CROP_MENU_SHOW)(row)
#define icon(index) ((void (*)(uint32_t))CROP_MENU_ICON)(index)
#define draw() ((void)((uint32_t (*)(uint32_t))CROP_MENU_DRAW)(page_dialog()))
#endif

/* Up to 4 digits, in thousandths (further decimals are dropped); 0 when there is no such number. */
CODE static uint32_t number(const char **at)
{
    uint32_t value = 0u, digits = 0u, decimals = 0u, dot = 0u;
    const char *p = *at;
    while (*p == ' ')
        ++p;
    for (;; ++p) {
        if (*p == '.' && !dot) {
            dot = 1u;
        } else if (*p >= '0' && *p <= '9') {
            if (dot ? ++decimals > 3u : ++digits > 4u) {
                if (dot)
                    continue; /* more decimals than needed */
                return 0u;
            }
            value = value * 10u + (uint32_t)(*p - '0');
        } else {
            break;
        }
    }
    while (*p == ' ')
        ++p;
    *at = p;
    for (; decimals < 3u; ++decimals)
        value *= 10u;
    return value;
}

CODE static uint32_t letter(char c)
{
    c |= ' ';
    return c >= 'a' && c <= 'z';
}

CODE uint32_t crop_menu_parse(const char *text, uint32_t *height, const char **name)
{
    while (*text == ' ')
        ++text;
    *height = 0u;
    *name = text;
    if (letter(*text))
        return 1u;
    uint32_t x = number(&text), y = 1000u;
    const char *after = text + 1;
    while (*text && *after == ' ')
        ++after;
    if (*text == ':' || *text == '/' || *text == '-' ||
        ((*text == 'x' || *text == 'X') && (*after == '.' || (*after >= '0' && *after <= '9')))) {
        ++text;
        y = number(&text);
    }
    if ((*text && !letter(*text)) || !x || !y || y > 8000000u)
        return 0u; /* above 8000 X would need a fifth digit; below it 512 * y + x / 2 fits */
    *height = crop_ratio_divide(XPAN_LARGE_WIDTH / CROP_RATIO_STEP * y + x / 2u, x) * CROP_RATIO_STEP;
    *name = text;
    return crop_ratio_height_ok(*height);
}

CODE uint32_t crop_menu_event(uint32_t event)
{
    if (!read_word(CROP_MENU_PAGE))
        return 0u;
    if (event == CROP_MENU_EVENT_TRASH || event == CROP_MENU_EVENT_INFO) {
        if (read_word(CROP_MENU_SWALLOWS) || focus() != CROP_MENU_ROW)
            return 0u;
        if (event == CROP_MENU_EVENT_INFO) {
            say = crop_ratio_next() ? SAY_RATIO : SAY_BUSY;
            show(CROP_MENU_ROW);
            icon(CROP_MENU_ROW_INDEX);
            draw(); /* Canon draws after its own events, and this one is not */
            return 1u;
        }
        typed = 0u;
        open = 1u; /* before the call: Canon may answer within it */
        if (open_keyboard(CROP_MENU_KEYBOARD))
            open = 0u;
        return 1u;
    }
    if (event != CROP_MENU_EVENT_TOP || !open)
        return 0u;
    open = 0u;
    if (typed && text_in[0]) {
        uint32_t height;
        const char *name;
        say = !crop_menu_parse(text_in, &height, &name) ? SAY_RANGE : crop_ratio_edit(height, name) ? SAY_RATIO : SAY_BUSY;
    }
    typed = 0u;
    if (focus() == CROP_MENU_ROW)
        show(CROP_MENU_ROW);
    icon(CROP_MENU_ROW_INDEX);
    return 0u; /* Canon draws the page */
}

CODE void crop_menu_store(uint32_t type, const char *text)
{
    if (type != CROP_MENU_KEYBOARD || !open)
        return;
    volatile char *to = text_in; /* volatile: no memcpy is linked */
    uint32_t i = 0u;
    for (; text && i < CROP_MENU_TEXT_BYTES - 1u && text[i]; ++i)
        to[i] = text[i] >= ' ' && text[i] <= '~' ? text[i] : ' ';
    to[i] = '\0';
    typed = 1u;
}

CODE static uint32_t append(uint32_t at, const char *from)
{
    for (volatile char *to = line; *from && at < CROP_MENU_LINE_BYTES - 1u; ++at)
        to[at] = *from++;
    line[at] = '\0';
    return at;
}

CODE const char *crop_menu_text(uint32_t sp)
{
    if ((sp & 7u) || !frame_memory_stack_frame_span(sp, QL_PROPERTY_FRAME) ||
        read_word(sp + QL_PROPERTY_RETURN_OFFSET) != CROP_MENU_SHOW_RETURN ||
        read_word(sp + QL_PROPERTY_KIND_OFFSET) != CROP_MENU_WIDGET_KIND ||
        read_word(sp + QL_PROPERTY_ID_OFFSET) != QL_STRING_ID || read_word(sp + QL_PROPERTY_ITEM_OFFSET) != CROP_MENU_WIDGET)
        return 0;
    const char number[] = {(char)('1' + crop_ratio_selected()), ' ', '\0'};
    const char *message = say == SAY_RANGE ? range : say == SAY_BUSY ? busy : 0;
    say = SAY_RATIO; /* once */
    if (message)
        append(0u, message);
    else
        append(append(append(0u, number), crop_ratio_label()), hint);
    return line; /* Canon copies it before it asks for another string */
}
