"""--calm-edges: Calm Edges as a choice of its own beside Canon's Off, On and Enhanced: menu, Quick Control, symbol, and the file that keeps it."""
import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from calm_edges_host import CONDITIONS, TICK, Camera, ce  # noqa: E402  isort: skip (it says where canon_names is)
import calm_edges_choice_host as host  # noqa: E402
from calm_edges_choice_host import ENHANCED, OFF, ON, OURS, Menu, number  # noqa: E402

FOUR = ["Off", "On", "Enhanced", "Calm Edges"]
THREE = FOUR[:3]
BUTTONS = ["off", "on", "enhanced", "calm edges"]
AT_LIST, AT_GET, AT_SET, AT_ROW, AT_BUTTONS, AT_PICK, AT_CHOICES, AT_VALUE = range(8)
NO_START, NO_LINES, NO_TASK, NO_STACK, NO_MODE, NO_TEXT, NO_VALUE, NO_COPY, NO_PAGE, NO_ROOM, NO_RECORD, NO_PICTURE, NO_BUTTONS, NO_WORDS = range(1, 15)


class ChoiceTest(unittest.TestCase):
    menu = None

    def start(self, chosen=False, setting=OFF, symbol=True):
        """A camera that has run for a moment. Canon's pictures are there, no file of ours is on the card."""
        self.menu = menu = Menu(Camera(chosen=chosen))
        menu.lib.host_pictures()
        if symbol:
            menu.lib.ce_symbol_step()
        if setting:
            menu.store(setting)
        return menu

    def tearDown(self):
        if self.menu:  # Canon never gets a number of ours, and nothing else in its memory changes
            self.assertEqual((self.menu.host("wrong"), self.menu.host("outside")), (0, 0))


class ListTests(ChoiceTest):
    def test_four_lines_and_each_can_be_chosen(self):
        menu = self.start()
        for line, stored, chosen in ((OURS, 2, 1), (ENHANCED, 2, 0), (OURS, 2, 1), (ON, 1, 0), (OURS, 2, 1), (OFF, 0, 0)):
            self.assertEqual(menu.open(), FOUR)
            self.assertEqual(menu.rows(), 4)
            menu.move(line)
            menu.set()
            self.assertEqual((menu.stored(), menu.chosen(), menu.row()), ([stored], chosen, FOUR[line]))
            menu.open()
            self.assertEqual(menu.focus, line)
            menu.leave()
        self.assertIsNone(menu.refused())

    def test_enhanced_is_canons(self):
        menu = self.start()
        menu.choose(ENHANCED)
        self.assertEqual((menu.chosen(), menu.lib.ce_choice_now(), menu.row(), menu.sign()), (0, 0, "Enhanced", "enhanced"))

    def test_leaving_without_set_changes_nothing(self):
        menu = self.start(chosen=True, setting=ENHANCED)
        menu.open()
        for line in (OFF, ENHANCED):
            menu.move(line)
        menu.leave()
        self.assertEqual((menu.stored(), menu.chosen(), menu.row()), ([], 1, "Calm Edges"))

    def test_three_lines_of_help_leave_canons_three_rows(self):
        menu = self.start()
        menu.host("no_help", 0)
        for text, rows, lines in ((host.ITALIAN, 3, 3), (host.NO_TEXT, 4, 2), (0, 3, 3), (host.ITALIAN + 2, 3, 3)):
            menu.host("third", text)
            self.assertEqual(menu.open(), FOUR)
            self.assertEqual(menu.rows(), rows)
            self.assertEqual([menu.help(line) for line in range(4)], [0, lines, lines, lines])
            menu.leave()
        menu.host("third", host.NO_TEXT), menu.host("no_help", 1)
        menu.open()
        self.assertEqual([menu.help(line) for line in range(4)], [0] * 4)

    def test_photo_mode_has_canons_two_lines_and_the_choice_rests(self):
        menu = self.start(chosen=True, setting=ON)
        menu.host("photo", 1)
        self.assertEqual(menu.open(), THREE[:2])
        self.assertEqual((menu.refused()[1:], menu.rows()), ((NO_LINES, 2 << 16 | 2), 3))
        menu.leave()
        self.assertEqual((menu.chosen(), menu.lib.ce_choice_now()), (1, 0))
        menu.host("photo", 0), menu.store(ENHANCED)
        self.assertEqual((menu.lib.ce_choice_now(), menu.row()), (1, "Calm Edges"))

    def test_other_lists_are_left_alone(self):
        menu = self.start()
        for which, more in ((0, 0), (8, 5), (5, 8)):
            menu.open(which, more)
            self.assertEqual(menu.lines(), [*host.DIGITAL])
            self.assertEqual(menu.get(host.PLACE + 4), which)
        self.assertIsNone(menu.refused())

    def test_only_set_is_a_choice(self):
        """In Canon's live modes the way to a line already stores its value."""
        menu = self.start(chosen=True, setting=ENHANCED)
        menu.open()
        menu.put(number("GUI_MODE"), 0xD049)
        menu.move(OFF), menu.move(OURS)
        self.assertEqual((menu.stored(), menu.chosen()), ([2, 1, 0, 1, 2, 2], 1))

    def test_a_caller_that_is_not_the_list_chooses_nothing(self):
        """The function that Canon's list calls looks by itself who calls it. Here that is the test."""
        menu = self.start(chosen=False, setting=OFF)
        menu.open()
        for value, stored in ((host.OWN, ENHANCED), (ON, ON), (3, None)):
            menu.lib.ce_list_set_entry(value)
            self.assertEqual((menu.stored(), menu.chosen()), ([] if stored is None else [stored], 0))

    def test_each_thing_that_is_wrong_leaves_canons_list_and_ends_with_it(self):
        """Wrong for ever: Canon's three lines at every opening. Right again: ours are back at the next one, without a restart."""
        texts, own = host.TEXTS + 4 * host.TEXT, 0xE3400001
        faults = {
            "start": (lambda m: m.host("on", 0), lambda m: m.host("on", 1), NO_START),
            "task": (lambda m: m.put(host.NAME, 0x41414141), lambda m: m.put(host.NAME, 0x6C727443), NO_TASK),
            "task name": (lambda m: m.put(host.NAME + 4, 0x32767253), lambda m: m.put(host.NAME + 4, 0x00767253), NO_TASK),
            "no name": (lambda m: m.put(host.TCB + 0x24, 0), lambda m: m.put(host.TCB + 0x24, host.NAME), NO_TASK),
            "no task": (lambda m: m.put(number("KERNEL_CURRENT_TASK"), 2), lambda m: m.task(), NO_TASK),
            "stack": (lambda m: m.task(0x7FC), lambda m: m.task(), NO_STACK),
            "other stack": (lambda m: m.task(0x4004), lambda m: m.task(), NO_STACK),
            "mode": (lambda m: m.put(number("GUI_MODE"), 0x2004), lambda m: m.on_menu(), NO_MODE),
            "text": (lambda m: m.put(texts, own), lambda m: m.put(texts, host.DELETED), NO_TEXT),
            "texts": (lambda m: m.put(number("TEXTS_COUNT"), 9), lambda m: m.put(number("TEXTS_COUNT"), number("TEXT_COUNT")), NO_TEXT),
            "no texts": (lambda m: m.put(number("TEXTS"), 0), lambda m: m.put(number("TEXTS"), host.TEXTS), NO_TEXT),
            "word": (lambda m: m.lines_of((*host.DIGITAL[:2], (0x157A, *host.DIGITAL[2][1:]))), lambda m: m.lines_of(host.DIGITAL), NO_WORDS),
            "lines": (lambda m: m.lines_of((*host.DIGITAL, host.DIGITAL[0])), lambda m: m.lines_of(host.DIGITAL), NO_LINES),
        }
        for name, (break_it, repair_it, why) in faults.items():
            with self.subTest(name):
                menu = self.start(setting=ENHANCED)
                break_it(menu)
                for _ in range(3):
                    menu.open(0), menu.leave()
                    lines = menu.host("line_count")
                    menu.put(host.PLACE + 4, 8), menu.put(host.PLACE + 8, 8)
                    where, count = host.C.c_uint32(), host.C.c_uint32()
                    menu.lib.ce_list_lines_entry(host.C.byref(where), host.C.byref(count))
                    self.assertEqual((count.value, menu.rows()), (lines, 3))
                    self.assertEqual(menu.refused()[:2], (AT_LIST, why))
                    self.assertEqual(menu.lib.ce_list_get_entry(), 2)
                    menu.leave()
                repair_it(menu)
                self.assertEqual(menu.open(), FOUR)
                self.tearDown()

    def test_a_choice_that_cannot_be_checked_is_not_switched_on(self):
        for name, break_it in (("window gone", lambda m: m.put(host.STATE + 12, 0)), ("task", lambda m: m.put(host.NAME, 1))):
            menu = self.start()
            menu.open()
            break_it(menu)
            menu.lib.ce_host_value_set(0x102, host.CHOSEN)
            self.assertEqual((menu.stored(), menu.chosen(), menu.refused()[0]), ([2], 0, AT_SET), name)

    def test_unknown_numbers_never_reach_canon(self):
        menu = self.start(chosen=True, setting=ENHANCED)
        for value in (3, 0x100, 0x101, 0x103, 0xFFFFFFFF):
            menu.lib.ce_host_value_set(host.C.c_uint32(value), host.CHOSEN)
            self.assertEqual((menu.stored(), menu.chosen(), menu.refused()), ([], 1, (AT_SET, NO_VALUE, value)))

    def test_canon_exchanges_its_table_of_texts(self):
        menu = self.start(chosen=True, setting=ENHANCED)
        self.assertEqual(menu.row(), "Calm Edges")
        other = 0x45300000
        for n in (0x13, 0x12, 0x1579, 0x1578):
            menu.put(other + 4 * n, 0xE3400000 + n)
        menu.put(other + 4 * host.TEXT, host.DELETED)
        menu.put(number("TEXTS"), other)
        self.assertEqual((menu.open(), menu.row()), (FOUR, "Calm Edges"))

    def test_the_table_of_texts_changes_between_two_looks(self):
        """The place that is written is always one that was looked at just before."""
        menu = self.start()
        menu.put(number("TEXTS") + 0x100000, 0)
        for at in range(1, 4):
            menu.put(number("TEXTS"), host.TEXTS)
            menu.host("swap_to", 0x45400000), menu.host("swap", at)
            menu.put(host.PLACE + 4, 8), menu.put(host.PLACE + 8, 8)
            where, count = host.C.c_uint32(), host.C.c_uint32()
            menu.lib.ce_list_lines_entry(host.C.byref(where), host.C.byref(count))
            self.assertEqual(menu.get(0x45400000 + 4 * host.TEXT), 0, "nothing of Canon's is written over")
            menu.host("swap", 0), menu.leave()

    def test_the_row_without_a_page(self):
        menu = self.start(chosen=True, setting=ENHANCED)
        for at, value in ((4, 1), (0, 0)):
            before = menu.get(number("IS_PAGE") + at)
            menu.put(number("IS_PAGE") + at, value)
            self.assertEqual((menu.row(), menu.refused()[:2]), ("Enhanced", (AT_ROW, NO_PAGE)))
            menu.put(number("IS_PAGE") + at, before)
            self.assertEqual(menu.row(), "Calm Edges")


class QuickTests(ChoiceTest):
    def test_four_buttons_each_by_a_touch(self):
        menu = self.start()
        self.assertEqual(menu.quick(), (BUTTONS, OFF, "Off"))
        for button, stored, chosen in ((OURS, 2, 1), (ENHANCED, 2, 0), (OURS, 2, 1), (ON, 1, 0), (OURS, 2, 1), (OFF, 0, 0), (ENHANCED, 2, 0)):
            self.assertEqual(menu.touch(button), (BUTTONS, button, FOUR[button]))
            self.assertEqual((menu.stored(), menu.chosen()), ([stored], chosen))
        self.assertIsNone(menu.refused())

    def test_the_dial_goes_round_both_ways(self):
        for step in (1, -1):
            menu = self.start()
            at = OFF
            for _ in range(9):
                at = (at + step) % 4
                self.assertEqual(menu.dial(step), (BUTTONS, at, FOUR[at]))
                self.assertEqual(menu.chosen(), int(at == OURS))

    def test_menu_and_quick_control_agree(self):
        menu = self.start()
        menu.touch(OURS)
        menu.on_menu()
        self.assertEqual(menu.row(), "Calm Edges")
        menu.choose(ENHANCED)
        self.assertEqual(menu.quick(), (BUTTONS, ENHANCED, "Enhanced"))
        menu.choose(OURS)
        self.assertEqual(menu.quick(), (BUTTONS, OURS, "Calm Edges"))

    def test_canon_draws_name_and_entry_again_when_only_our_choice_changes(self):
        menu = self.start(setting=ENHANCED)
        name, entry = number("QUICK_NAME_SHOWN"), number("QUICK_ENTRY_SHOWN")
        for button in (OURS, ENHANCED, OURS):
            menu.put(name, 0x1578), menu.put(entry, 2)
            menu.touch(button)
            self.assertEqual((menu.get(name), menu.get(entry)), (0, 0xFFFFFFFF))
        menu.put(name, 0x1578), menu.put(entry, 2)
        menu.touch(OURS)
        self.assertEqual((menu.get(name), menu.get(entry)), (0x1578, 2))

    def test_photo_mode_has_canons_two_buttons_and_the_choice_rests(self):
        menu = self.start(chosen=True, setting=ON)
        menu.host("photo", 1)
        self.assertEqual(menu.quick(), (BUTTONS[:2], ON, "On"))
        self.assertEqual(menu.touch(OFF)[1:], (OFF, "Off"))
        self.assertEqual(menu.chosen(), 1)

    def test_other_entries_are_left_alone(self):
        menu = self.start()
        menu.task()
        for entry in (0, 67, 69):
            menu.lib.ce_quick_buttons_entry(entry)
            self.assertEqual([menu.get(host.BUTTONS + 8 * i) for i in range(4)], [0, 1, 2, 3])
            menu.lib.ce_quick_symbol_entry(entry, 2, 0x600000)
            self.assertEqual(menu.get(0x600000), 0x40000007)
            self.assertEqual(menu.lib.ce_quick_pick_entry(entry, 0x102), entry + 0x102)
        self.assertEqual((menu.stored(), menu.chosen()), ([], 0))

    def test_each_thing_that_is_wrong_leaves_canons_buttons_and_ends_with_it(self):
        getter = number("IMAGES_GETTER")
        faults = {
            "start": (lambda m: m.host("on", 0), lambda m: m.host("on", 1), NO_START),
            "stack": (lambda m: m.put(host.TCB + 0x1C, host.STACK + 0x2F00 - 0x7FC), lambda m: m.put(host.TCB + 0x1C, host.STACK), NO_STACK),
            "pictures": (lambda m: m.put(getter, 0xE0000001), lambda m: m.put(getter, m.own("getter")), NO_PICTURE),
            "name": (lambda m: m.put(host.TEXTS + 4 * 0x1578, 0), lambda m: m.put(host.TEXTS + 4 * 0x1578, 0xE3401578), NO_TEXT),
        }
        for name, (break_it, repair_it, why) in faults.items():
            with self.subTest(name):
                menu = self.start(chosen=True, setting=ENHANCED)
                break_it(menu)
                for _ in range(3):
                    self.assertEqual(len(menu.quick()[0]), 3)
                    self.assertEqual(menu.refused()[:2], (AT_BUTTONS, why))
                repair_it(menu)
                self.assertEqual(menu.quick(), (BUTTONS, OURS, "Calm Edges"))
                self.tearDown()

    def test_with_canons_three_buttons_canons_choice_is_canons(self):
        """Nothing of ours can be seen then, so Enhanced must not mean Calm Edges for one who touches it."""
        menu = self.start(chosen=True, setting=ENHANCED)
        menu.host("on", 0)
        menu.quick()
        menu.lib.ce_quick_pick_entry(68, 0x102)
        self.assertEqual((menu.stored(), menu.chosen(), menu.refused()[0]), ([2], 0, AT_PICK))

    def test_unknown_numbers_never_reach_canon(self):
        menu = self.start(chosen=True, setting=ENHANCED)
        menu.quick()
        for value in (3, 0x100, 0x103):
            menu.lib.ce_quick_pick_entry(68, value)
            self.assertEqual((menu.stored(), menu.chosen(), menu.refused()), ([], 1, (AT_PICK, NO_VALUE, value)))


class OverviewTests(ChoiceTest):
    """The overview page with all settings: its entry Digital IS."""

    def test_the_dial_goes_through_four_both_ways(self):
        for step in (1, -1):
            menu, at = self.start(), OFF
            menu.overview()
            self.assertEqual(menu.entry(), ("Off", "off"))
            for _ in range(9):
                at = (at + step) % 4
                self.assertEqual(menu.turn(step), (FOUR[at], BUTTONS[at]))
                self.assertEqual((menu.stored(), menu.chosen()), ([min(at, 2)], int(at == OURS)))
            self.assertIsNone(menu.refused())

    def test_enhanced_is_canons(self):
        menu = self.start(chosen=True, setting=ENHANCED)
        menu.overview()
        self.assertEqual(menu.turn(-1), ("Enhanced", "enhanced"))
        self.assertEqual((menu.stored(), menu.lib.ce_choice_now(), menu.sign()), ([2], 0, "enhanced"))

    def test_off_and_back_to_enhanced_is_canons_on_each_way(self):
        ways = {"dial on the entry": lambda m, to: (m.overview(), m.turn(to)), "dial of the page": lambda m, to: (m.page(), m.page_dial(to)),
                "finger": lambda m, to: (m.page(), m.finger(m.host("setting") + to, 1, 2)), "M-Fn": lambda m, to: m.take(m.host("setting") + to)}
        for name, way in ways.items():
            for there, back in (((1,), (1, 1)), ((-1, -1), (1,))):  # by Off, and by On
                menu = self.start(chosen=True, setting=ENHANCED)
                if len(there) == 1:
                    menu.overview(), menu.take(OFF)
                else:
                    menu.overview(), menu.take(ON)
                for step in back:
                    way(menu, step)
                self.assertEqual((menu.host("setting"), menu.lib.ce_choice_now(), menu.sign()), (2, 0, "enhanced"), name)
                self.tearDown()

    def test_the_name_follows_the_choice_from_wherever_it_comes(self):
        """Text 0x1578 stands in Quick Control and on these screens."""
        ways = {"menu": lambda m, to: m.choose(to), "quick control": lambda m, to: m.touch(to), "entry": lambda m, to: (m.overview(), m.take((0, 1, 2, 0x102)[to])),
                "page": lambda m, to: (m.page(), m.finger(to, 1, 2))}
        for name, way in ways.items():
            menu = self.start()
            for to in (OURS, ENHANCED, OURS, OFF, ENHANCED):
                way(menu, to)
                self.assertEqual(menu.text_of(0x1578), "Calm Edges" if to == OURS else "Enhanced", name)
                menu.overview()
                self.assertEqual(menu.entry()[0], FOUR[to], name)
            self.tearDown()
        menu = self.start(setting=ENHANCED)
        menu.lib.ce_choice_give(1)  # out of the file on the card
        self.assertEqual(menu.text_of(menu.lib.ce_name_entry(2)), "Calm Edges")

    def test_elsewhere_canons_three_stay_and_enhanced_is_canons(self):
        """Also behind the M-Fn button, as long as its rows do not have our four (test_calm_edges_dials.py)."""
        functions = number("DIAL_FUNCTIONS")
        for mode, dialog in ((0xC049, 0x45190000), (0xC001, 0), (0x2003, 0)):
            menu = self.start(chosen=True, setting=ENHANCED)
            menu.overview(mode)
            menu.put(functions, dialog)
            self.assertEqual((menu.values(), menu.show()), ([0, 1, 2], 2))
            menu.take(1), menu.take(2)
            self.assertEqual((menu.stored(), menu.chosen()), ([1, 2], 0))
            menu.put(functions, 0)
            self.assertIsNone(menu.refused())
            self.tearDown()

    def test_the_number_of_ours_only_where_a_screen_has_it(self):
        menu = self.start(chosen=True, setting=ENHANCED)
        menu.overview()
        self.assertEqual((menu.show(), menu.show(host.OVERVIEW_ASKS), menu.show(host.OVERVIEW_ASKS - 1)), (0x102, 2, 2))
        menu.store(ON)
        self.assertEqual(menu.show(), 1)

    def test_photo_mode_has_canons_two_and_the_choice_rests(self):
        menu = self.start(chosen=True, setting=ON)
        menu.host("photo", 1)
        menu.overview()
        self.assertEqual(menu.values(), [0, 1])
        self.assertEqual(menu.turn(1), ("Off", "off"))
        self.assertEqual(menu.chosen(), 1)

    def test_canon_draws_again_when_only_our_choice_changes(self):
        shown = [number(n) for n in ("OVERVIEW_ENTRY_SHOWN", "QUICK_ENTRY_SHOWN", "SIGN_23_SHOWN", "SIGN_56_SHOWN", "SIGN_57_SHOWN", "SIGN_DIALOG_SHOWN")]
        menu = self.start(setting=ENHANCED)
        menu.overview()
        ways = (lambda: menu.turn(1), lambda: menu.turn(-1), lambda: menu.choose(OURS), lambda: menu.touch(ENHANCED), lambda: menu.touch(OURS))
        for way in ways:
            for at in shown:
                menu.put(at, 2)
            way()
            self.assertEqual([menu.get(at) for at in shown], [0xFFFFFFFF] * 6)
            menu.overview()
        for at in shown:
            menu.put(at, 2)
        menu.take(0x102)
        self.assertEqual([menu.get(at) for at in shown], [2] * 6, "nothing has changed")

    def test_names(self):
        menu = self.start()
        menu.task()
        self.assertEqual([menu.lib.ce_name_entry(v) for v in (0, 1, 2, 3, 0x102)], [0x13, 0x12, 0x1578, 0, host.TEXT])
        menu.put(host.TEXTS + 4 * host.TEXT, 0xE3400001)
        self.assertEqual(menu.lib.ce_name_entry(0x102), 0x1578)

    def test_unknown_numbers_never_reach_canon(self):
        menu = self.start(chosen=True, setting=ENHANCED)
        menu.overview()
        for value in (3, 0x101, 0xFFFFFFFF):
            menu.take(value)
            self.assertEqual((menu.stored(), menu.chosen(), menu.refused()), ([2], 1, (AT_VALUE, NO_VALUE, value)))

    def test_each_thing_that_is_wrong_leaves_canons_three_and_ends_with_it(self):
        getter, text = number("IMAGES_GETTER"), host.TEXTS + 4 * host.TEXT
        faults = {
            "start": (lambda m: m.host("on", 0), lambda m: m.host("on", 1), NO_START),
            "stack": (lambda m: m.put(host.TCB + 0x1C, host.STACK + 0x2F00 - 0x7FC), lambda m: m.put(host.TCB + 0x1C, host.STACK), NO_STACK),
            "pictures": (lambda m: m.put(getter, 0xE0000001), lambda m: m.put(getter, m.own("getter")), NO_PICTURE),
            "text": (lambda m: m.put(text, 0xE3400001), lambda m: m.put(text, host.DELETED), NO_TEXT),
        }
        for name, (break_it, repair_it, why) in faults.items():
            with self.subTest(name):
                menu = self.start(chosen=True, setting=ENHANCED)
                menu.overview()
                break_it(menu)
                for _ in range(3):
                    self.assertEqual((menu.values(), menu.show(), menu.refused()[:2]), ([0, 1, 2], 2, (AT_CHOICES, why)))
                    self.assertEqual((len(menu.page()[0]), menu.host("canon_marks") > 0), (3, True))
                    menu.overview()
                repair_it(menu)
                self.assertEqual((menu.values(), menu.show()), ([0, 1, 2, 0x102], 0x102))
                self.assertEqual(menu.page(), (BUTTONS, OURS, "Calm Edges"))
                break_it(menu)
                menu.take(0x102)
                self.assertEqual((menu.chosen(), menu.stored(), menu.refused()[0]), (0, [2], AT_VALUE), "what cannot be checked is not switched on")
                repair_it(menu)
                self.tearDown()


class PageTests(ChoiceTest):
    """The page behind the entry, with a button for each choice."""

    def test_it_opens_with_four(self):
        for setting, chosen, at in ((OFF, 0, OFF), (ON, 1, ON), (ENHANCED, 0, ENHANCED), (ENHANCED, 1, OURS)):
            for framed in (1, 0):
                menu = self.start(chosen=bool(chosen), setting=setting)
                menu.host("framed", framed)
                self.assertEqual(menu.page(), (BUTTONS, at, FOUR[at]))
                places = menu.words("place")
                self.assertEqual([[places[first + i] for first in (8, 17, 26, 35)] for i in range(4)], [[number("FOUR_PLACES") + 16 * i] * 4 for i in range(4)])
                self.assertEqual((menu.words("touchable")[38], menu.words("shown")[38]), (563, framed))
                self.assertEqual(menu.words("marked_picture")[26:30], menu.words("item_picture")[26:30])
                self.assertEqual((menu.words("colored")[11], menu.words("colored")[20]), (0x102, 3 * framed))
                self.assertEqual((menu.stored(), menu.refused()), ([], None))
                self.tearDown()

    def test_the_dial_goes_round_both_ways(self):
        for step in (1, -1):
            menu, at = self.start(), OFF
            menu.page()
            for _ in range(9):
                at = (at + step) % 4
                self.assertEqual(menu.page_dial(step), (BUTTONS, at, FOUR[at]))
                self.assertEqual((menu.stored(), menu.chosen()), ([min(at, 2)], int(at == OURS)))

    def test_a_finger_on_each_button(self):
        menu = self.start()
        menu.page()
        for button in (OURS, ENHANCED, OURS, ON, OURS, OFF):
            menu.finger(button, 1, 2)
            self.assertEqual(menu.page_now(), (BUTTONS, button, FOUR[button]))
            self.assertEqual((menu.stored(), menu.chosen()), ([min(button, 2)], int(button == OURS)))
            self.assertEqual(menu.host("help"), 0 if button == OURS else 427 + button)
        self.assertEqual(menu.host("closed"), 0)

    def test_a_second_tap_closes_the_page(self):
        menu = self.start()
        menu.page()
        menu.finger(OURS, 1, 2)
        self.assertEqual((menu.host("closed"), menu.words("colored")[11]), (0, 0x102))
        menu.finger(OURS, 1, 16, 2)  # the finger has left the button in between
        self.assertEqual(menu.host("closed"), 0)
        menu.finger(OURS, 1, 32, 2)
        self.assertEqual(menu.host("closed"), 0)
        menu.finger(OURS, 1, 2)
        self.assertEqual((menu.host("closed"), menu.stored(), menu.host("sounds")), (38, [2], 4))

    def test_a_finger_that_comes_from_another_button(self):
        menu = self.start()
        menu.page()
        menu.finger(OURS, 0x200)
        self.assertEqual((menu.page_now(), menu.chosen()), ((BUTTONS, OURS, "Calm Edges"), 1))

    def test_a_finger_is_ignored(self):
        """While the page closes, on the button to go back, and what we do not know."""
        for prepare, events in ((lambda m: m.put(host.SUBMENU + 8, 1), (1, 2)), (lambda m: None, (3, 0, 0x400))):
            menu = self.start()
            menu.page()
            prepare(menu)
            self.assertEqual(menu.finger(OURS, *events), [0] * len(events))
            self.assertEqual((menu.stored(), menu.page_now()[1], menu.host("drawn")), ([], OFF, 0))
        menu.host("finger", 50)
        menu.lib.ce_submenu_tap_entry(38, 1)
        self.assertEqual(menu.stored(), [])

    def test_canons_page_with_three_is_canons(self):
        menu = self.start(setting=ENHANCED)
        menu.host("photo", 1), menu.store(ON)
        self.assertEqual(menu.page(), (BUTTONS[:2], ON, "On"))
        menu.host("photo", 0), menu.store(ENHANCED)
        self.assertEqual(menu.page(mode=0x2003)[1:], (ENHANCED, "Enhanced"))
        self.assertEqual(menu.refused(), (AT_CHOICES, NO_MODE, 0x2003))
        self.assertEqual(menu.finger(ENHANCED, 1), [7])
        self.assertEqual(menu.host("canon_marks"), 3)

    def test_all_places_agree(self):
        menu = self.start()
        menu.page(), menu.finger(OURS, 1, 2)
        menu.overview()
        self.assertEqual(menu.entry(), ("Calm Edges", "calm edges"))
        self.assertEqual(menu.quick(), (BUTTONS, OURS, "Calm Edges"))
        menu.touch(ENHANCED)
        self.assertEqual(menu.page(), (BUTTONS, ENHANCED, "Enhanced"))
        menu.choose(OURS)
        self.assertEqual(menu.page(), (BUTTONS, OURS, "Calm Edges"))
        menu.page_dial(-1)
        menu.on_menu()
        self.assertEqual(menu.row(), "Enhanced")


class SymbolTests(ChoiceTest):
    def halves(self, at, count):
        words = [self.menu.get((at & ~3) + 4 * i) for i in range(count // 2 + 1)]
        return struct.unpack(f"<{2 * len(words)}H", struct.pack(f"<{len(words)}I", *words))[(at & 3) // 2:][:count]

    def outlines(self, picture):
        head = self.halves(picture + 120, 3 + 30)
        self.assertEqual((head[0], head[2]), (0x403C, 30))
        ends = [*head[4:], (head[1] - 6) // 2]
        return [self.halves(picture + 126 + 2 * a, b - a) for a, b in zip(head[3:], ends)]

    def test_corners_stand_in_the_place_of_the_bars_and_all_else_is_canons(self):
        menu = self.start()
        canon, own = 0xE397B9D8, menu.own("symbol")
        self.assertEqual((menu.get(canon), menu.get(own)), (2040, 2040 + 144))
        self.assertEqual(self.halves(own + 4, 60)[:12], (0x4000, 0x4001, 2184, *self.halves(canon + 10, 5), 2184, 0, 1838 + 144, 0))
        self.assertEqual(self.halves(own + 4 + 24, 48), self.halves(canon + 4 + 24, 48))
        before, after = self.outlines(canon + 4), self.outlines(own + 4)
        bars = (0, 1, 2, 3, 22, 23)
        for i, (a, b) in enumerate(zip(before, after)):
            if i not in bars:
                self.assertEqual(a, b, i)
        self.assertEqual(self.halves(own + 4 + 120 + 1718 + 144, 101), self.halves(canon + 4 + 120 + 1718, 101))
        for i in bars:
            shift, lower = (40 if i < 4 else 0), (i // 2 if i < 4 else i - 22)
            outline = after[i]
            self.assertEqual((outline[:3], outline[10:13]), ((0xAAA0, 20, 14), (0xAAA1, 36, 14)))
            points = [v - shift for v in outline[13:27]]
            y, arm, line = (651, 501, 591) if lower else (231, 381, 291)
            self.assertEqual(points, [1000, y, 1150, line, 1060, arm, 1000, 1440, y, 1290, line, 1380, arm, 1440], i)

    def test_every_other_picture_is_canons(self):
        menu = self.start()
        ours, canons = menu.own("table"), number("IMAGES")
        menu.lib.ce_images_entry()
        for n in range(1, 2729):
            a, b = ((ours + menu.get(ours + 4 * n)) & 0xFFFFFFFF), ((canons + menu.get(canons + 4 * n)) & 0xFFFFFFFF)
            if n not in (0x154, 0x4F6, 0x4F7):
                self.assertEqual(a, b, hex(n))
        self.assertEqual((menu.image(0x4A5), menu.image(0x154)), ("enhanced", "calm edges"))
        menu.lib.ce_choice_set(1), menu.store(ENHANCED)
        self.assertEqual((menu.image(0x4A5), menu.image(0x154)), ("calm edges", "enhanced"), "they change places")
        self.assertEqual((menu.image(0x4F6), menu.image(0x4F7)), ("enhanced", "calm edges"), "and these never")
        self.assertEqual(menu.host("cleaned"), 1)

    def test_the_sign_on_the_live_picture_and_canons_in_playback(self):
        menu = self.start(chosen=True, setting=ENHANCED)
        menu.put(number("GUI_MODE"), 0xC001)
        self.assertEqual(menu.sign(), "calm edges")
        menu.put(number("GUI_MODE"), 0x2002)
        self.assertEqual(menu.sign(), "enhanced")
        menu.put(number("GUI_MODE"), 0xC001)
        for setting, sign in ((ON, "on"), (OFF, "off"), (ENHANCED, "calm edges")):
            menu.store(setting)
            self.assertEqual(menu.sign(), sign)

    def test_another_picture_than_the_one_we_know(self):
        """Then there is no symbol, no fourth button, and Canon's pictures stay. Right again: it is made."""
        table = number("IMAGES")
        for at in (table, table + 4 * 0x4A5, 0xE397B9D8, 0xE397B9DC, 0xE397B9E0, 0xE397B9DC + 120, 0xE397B9DC + 126 + 6, 0xE397B9DC + 126 + 46):
            menu = self.start(symbol=False, setting=ENHANCED)
            right = menu.get(at)
            menu.put(at, right + 8)
            for _ in range(3):
                menu.lib.ce_symbol_step()
                self.assertEqual(menu.get(number("IMAGES_GETTER")), number("IMAGES_FIND"))
                self.assertEqual((len(menu.quick()[0]), menu.refused()[1]), (3, NO_PICTURE), hex(at))
            menu.put(at, right)
            menu.lib.ce_symbol_step()
            self.assertEqual(menu.quick()[0], BUTTONS)
            self.tearDown()

    def test_canon_sets_its_own_function_again(self):
        menu = self.start(chosen=True, setting=ENHANCED)
        getter = number("IMAGES_GETTER")
        for value in (0, 0xE0123457):
            menu.put(getter, value)
            menu.lib.ce_symbol_step()
            self.assertEqual(menu.get(getter), value, "not known: left alone")
        menu.put(getter, number("IMAGES_FIND"))
        menu.lib.ce_symbol_step()
        self.assertEqual((menu.sign(), menu.host("cleaned")), ("calm edges", 1))


class KeepTests(ChoiceTest):
    """The file B:/CALMEDGE.CFG on the card."""

    def boot(self, file=None, setting=ENHANCED):
        menu = self.start(setting=setting)
        self.words = (host.C.c_uint32 * 128).in_dll(menu.lib, "host_file")
        if file is not None:
            menu.host("file_there", 1)
            self.words[:] = file
        return menu

    def ticks(self, count):
        for _ in range(count):
            self.menu.lib.ce_keep_step()

    def file_of(self, choice):
        menu = self.boot()
        menu.lib.ce_choice_set(choice)
        self.ticks(200)
        return list(self.words)

    def test_the_choice_is_there_again_after_power_off(self):
        for choice in (1, 0):
            file = self.file_of(choice)
            self.assertEqual((file[1], file[2], self.menu.host("keep_writes")), (1, choice, 1))
            menu = self.boot(file)
            self.ticks(60)
            self.assertEqual((menu.chosen(), menu.row(), menu.host("keep_reads")), (choice, ("Enhanced", "Calm Edges")[choice], 1))
            self.ticks(1000)
            self.assertEqual((menu.host("keep_reads"), menu.host("keep_writes")), (1, 0))

    def test_enhanced_is_canons_without_a_file_or_with_a_bad_one(self):
        good = self.file_of(1)
        bad = [None, [0] * 128, [good[0] ^ 1, *good[1:]], [good[0], 2, *good[2:]], [*good[:2], 0, *good[3:]], [*good[:127], good[127] ^ 1], [*good[:50], 1, *good[51:]]]
        for file in bad:
            menu = self.boot(file)
            self.ticks(400)
            self.assertEqual((menu.chosen(), menu.row()), (0, "Enhanced"))
            calls = menu.host("keep_calls")
            self.ticks(1000)
            self.assertEqual((menu.host("keep_calls"), menu.host("keep_writes")), (calls, 0), "it looks no more, and writes nothing")

    def test_a_card_that_is_ready_later(self):
        file = self.file_of(1)
        menu = self.boot(file)
        menu.host("keep_fails", 1)
        self.ticks(150)
        self.assertEqual(menu.chosen(), 0)
        menu.host("keep_fails", 0)
        self.ticks(20)
        self.assertEqual(menu.chosen(), 1)

    def test_without_a_card_it_waits_for_one(self):
        file = self.file_of(1)
        menu = self.boot(file)
        menu.host("keep_card", 0)
        self.ticks(5000)
        self.assertEqual((menu.chosen(), menu.host("keep_calls")), (0, 0))
        menu.host("keep_card", 1)
        self.ticks(10)
        self.assertEqual(menu.chosen(), 1)

    def test_a_choice_of_the_user_counts_more_than_the_file(self):
        file = self.file_of(1)
        menu = self.boot(file)
        menu.lib.ce_choice_set(0)
        self.ticks(300)
        self.assertEqual((menu.chosen(), self.words[2], menu.host("keep_reads")), (0, 0, 0))

    def test_nothing_is_done_on_the_card_while_the_camera_works(self):
        menu = self.boot()
        menu.lib.ce_choice_set(1)
        menu.put(number("RECORDING_STATE"), 3)
        self.ticks(1000)
        self.assertEqual(menu.host("keep_calls"), 0)
        menu.put(number("RECORDING_STATE"), 0)
        self.ticks(10)
        self.assertEqual(self.words[2], 1)

    def test_a_clip_that_begins_during_any_call_waits_with_the_rest(self):
        """No later call while it runs (the camera counts that as wrong), and after it the choice is on the card."""
        for call in (host.MOUNT, host.REMOVE, host.CREATE, host.MAP, host.WRITE, host.CLOSE, host.FLUSH):
            menu = self.boot()
            menu.lib.ce_choice_set(1)
            menu.host("keep_at", 1 + call)
            self.ticks(100)
            self.assertEqual((menu.host("keep_at"), menu.get(number("RECORDING_STATE")), menu.host("keep_maps")), (0, 3, 0), call)
            calls = menu.host("keep_calls")
            self.ticks(5000)
            self.assertEqual(menu.host("keep_calls"), calls, call)
            menu.put(number("RECORDING_STATE"), 0)
            self.ticks(20)
            self.assertEqual((menu.host("file_there"), self.words[2], menu.host("keep_open")), (1, 1, 0), call)
            self.ticks(1000)
            self.assertLessEqual(menu.host("keep_writes"), 2)
            self.tearDown()

    def test_a_clip_that_begins_while_the_file_is_read(self):
        file = self.file_of(1)
        for call in (host.MOUNT, host.OPEN, host.READ, host.CLOSE):
            menu = self.boot(file)
            menu.host("keep_at", 1 + call)
            self.ticks(1000)
            self.assertEqual((menu.host("keep_at"), menu.get(number("RECORDING_STATE"))), (0, 3), call)
            menu.put(number("RECORDING_STATE"), 0)
            self.ticks(20)
            self.assertEqual((menu.chosen(), menu.host("keep_open"), menu.host("keep_writes")), (1, 0, 0), call)
            self.tearDown()

    def test_clips_in_the_way_are_no_failed_tries(self):
        menu = self.boot()
        menu.lib.ce_choice_set(1)
        for _ in range(10):
            menu.host("keep_at", 1 + host.CREATE)
            self.ticks(100)
            menu.put(number("RECORDING_STATE"), 0)
        self.ticks(100)
        self.assertEqual((self.words[2], menu.host("keep_open")), (1, 0))

    def test_a_file_that_the_card_does_not_take_is_closed(self):
        for kind in (host.MAP, host.WRITE):
            menu = self.boot()
            menu.host("keep_fails", 1 << kind)
            menu.lib.ce_choice_set(1)
            self.ticks(1000)
            self.assertEqual((menu.host("keep_open"), menu.host("keep_maps")), (0, 0))
            self.tearDown()

    def test_a_card_that_is_taken_out_with_the_file_open(self):
        """The next card gets the choice, and the number of the file is given back."""
        menu = self.boot()
        menu.lib.ce_choice_set(1)
        menu.host("keep_at", 1 + host.CREATE)
        self.ticks(100)
        menu.host("keep_card", 0), menu.host("file_there", 0)
        self.ticks(1000)
        menu.put(number("RECORDING_STATE"), 0), menu.host("keep_card", 1)
        self.ticks(20)
        self.assertEqual((menu.host("file_there"), self.words[2], menu.host("keep_open")), (1, 1, 0))

    def test_a_quick_turn_of_the_dial_is_written_once(self):
        menu = self.boot()
        for _ in range(20):
            menu.dial(1)
            self.ticks(5)
        menu.touch(OURS)
        self.ticks(1000)
        self.assertEqual((menu.host("keep_writes"), self.words[2]), (1, 1))

    def test_a_card_that_takes_nothing_is_left_alone_until_the_next_choice(self):
        for kind in (2, 4, 5, 6, 7):
            menu = self.boot()
            menu.host("keep_fails", 1 << kind)
            menu.lib.ce_choice_set(1)
            self.ticks(5000)
            calls = menu.host("keep_calls")
            self.ticks(5000)
            self.assertEqual(menu.host("keep_calls"), calls, kind)
            menu.host("keep_fails", 0)
            menu.lib.ce_choice_set(0), menu.lib.ce_choice_set(1)
            self.ticks(1)
            menu.lib.ce_choice_set(0)
            self.ticks(200)
            self.assertEqual((menu.host("file_there"), self.words[2]), (1, 0), kind)


class PictureTests(ChoiceTest):
    def test_only_the_choice_calm_edges_bends_the_picture(self):
        camera = Camera(chosen=False)
        camera.run(8, side=6.0)
        self.assertTrue(all(before == after for before, after in camera.pictures))
        self.assertEqual(camera.shown, [])
        camera.lib.ce_choice_set(1)
        camera.run(8, side=6.0)
        self.assertTrue(all(before != after for before, after in camera.pictures[-30:]))
        self.assertEqual(camera.shown[-1], "Calm Edges on")
        camera.lib.ce_choice_set(0)
        camera.run(4, side=6.0)
        self.assertTrue(all(before == after for before, after in camera.pictures[-30:]))

    @staticmethod
    def work(camera):
        """What tells whether the hooks and the look at lens and movie mode still work: the last angle that the first hook has noted, and the number of the conditions."""
        shared = (host.C.c_uint32 * (4 * CONDITIONS + 107)).in_dll(camera.lib, "ce_shared")
        return shared[4 * CONDITIONS + 105], max(shared[place * CONDITIONS] for place in range(4))

    def test_while_it_is_not_chosen_the_hooks_rest(self):
        for choose in (lambda c: c.lib.ce_choice_set(0), lambda c: c.put(DIGITAL_IS=3), lambda c: c.put(DIGITAL_IS=0)):
            camera = Camera()
            camera.run(8, side=6.0)
            self.assertEqual(self.work(camera)[0], camera.frame)
            choose(camera)
            camera.run(3, side=6.0)
            rested = self.work(camera)
            camera.lens(focal=24, name=b"RF24-105mm F4 L IS USM", model=0x1234)
            camera.run(10, side=6.0)
            self.assertEqual(self.work(camera), rested)
            self.assertTrue(all(before == after for before, after in camera.pictures[-290:]))

    def test_it_fades_before_the_hooks_rest(self):
        camera = Camera()
        camera.run(8), camera.run(1.5, side=9.0)
        camera.lib.ce_choice_set(0)
        gone = [abs(camera.pictures[-1][1][9])]
        for _ in range(90):
            camera.run(0.04, side=9.0)
            gone.append(abs(camera.pictures[-1][1][9]))
        self.assertGreater(gone[1], gone[0] // 2)
        self.assertTrue(all(abs(b - a) <= gone[0] // 3 for a, b in zip(gone, gone[1:])), gone)
        self.assertEqual(gone[-1], 0)

    def test_chosen_again_it_begins_anew_with_the_lens_of_now(self):
        camera = Camera()
        camera.run(8), camera.run(1.5, side=9.0)
        camera.lib.ce_choice_set(0)
        camera.run(5, side=9.0)
        camera.lens(focal=24, name=b"RF24-105mm F4 L IS USM", model=0x1234)
        camera.run(5)
        camera.lib.ce_choice_set(1)
        begin = len(camera.pictures)
        camera.run(1.9)
        self.assertTrue(all(before == after for before, after in camera.pictures[begin:]), "it settles for two seconds")
        camera.run(3), camera.run(2, side=6.0)
        self.assertTrue(all(before != after for before, after in camera.pictures[-30:]))
        self.assertEqual(camera.shown[-1], "Calm Edges on (calculated)")

    def test_chosen_for_the_first_time_while_a_clip_runs(self):
        """Also when no movie picture had come before the hooks rested, as after a start in photo mode: they know nothing of Canon's task then."""
        for first in (0, 5):
            camera = Camera(chosen=False)
            for _ in range(250):
                camera.time += TICK
                camera.number("clock").value = camera.next = camera.time
                camera.tick()
            camera.run(first)
            camera.put(RECORDING_STATE=3)
            camera.run(3, side=6.0)
            self.assertEqual(self.work(camera)[0], 0)
            camera.lib.ce_choice_set(1)
            camera.run(8, side=6.0)
            self.assertTrue(all(before != after for before, after in camera.pictures[-30:]), first)
            self.assertEqual(camera.shown, ["Calm Edges on"])

    def test_with_the_log_the_hooks_never_rest(self):
        """They count the recordings, and a log must not begin in the middle of one."""
        camera = Camera(ce.LOG, chosen=False)
        camera.run(10)
        self.assertEqual(self.work(camera)[0], camera.frame)
        camera.put(RECORDING_STATE=3)
        camera.run(3)
        camera.lib.ce_choice_set(1)
        camera.run(5), camera.put(RECORDING_STATE=0), camera.run(5)
        self.assertEqual(camera.files, {})


if __name__ == "__main__":
    unittest.main()
