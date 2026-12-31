"""--calm-edges: Calm Edges as the fourth choice of the dial functions, the screen behind the M-Fn button.

Dials does what Canon's program does there, step by step in the same order. Read in firmware 2.2.1: the screen opens E0C26C72, a row for each setting
E0C26BFE, pictures E0C26732, a step of the dial E0C683E6, what is drawn after it E0C26D86."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import test_calm_edges_choice as choice  # noqa: E402  isort: skip (it says where canon_names is)
import calm_edges_choice_host as host  # noqa: E402
from calm_edges_choice_host import ENHANCED, OFF, ON, OURS, number  # noqa: E402

BUTTONS, NO_PICTURE, NO_STACK, NO_START, AT_CHOICES = choice.BUTTONS, choice.NO_PICTURE, choice.NO_STACK, choice.NO_START, choice.AT_CHOICES
ROWS, SCREEN, FUNCTIONS = number("DIAL_ROWS"), number("DIAL_SCREEN"), number("DIAL_FUNCTIONS")
DIGITAL_IS, DRIVE, ISO = 9, 2, 1
LIVE, OVERVIEW = 0xC001, 0x9089  # mode of the camera: over the live picture, and on the overview page
ANSWER, PLACE = 0x600000, 0x610000
ELSEWHERE = 0xE1CF0000  # the values of another setting
VALUES = (0, 1, 2, 0x102)


class Dials:
    def __init__(self, menu):
        self.menu, self.lib, self.put, self.get = menu, menu.lib, menu.put, menu.get
        self.settings = []

    def open(self, *settings, mode=LIVE):
        self.menu.task()
        self.settings = settings or (DRIVE, DIGITAL_IS)
        self.put(number("GUI_MODE"), mode)
        self.put(FUNCTIONS, 0x45190000 if mode == LIVE else 0)
        for word in range(38):
            self.put(ROWS + 4 * word, 0)
        for i, setting in enumerate(self.settings):
            row = ROWS + 28 * i
            self.put(row, setting)
            if setting == DIGITAL_IS:
                self.put(row + 12, self.lib.ce_choices_entry(row + 4))
                self.put(row + 16, self.menu.show())
            else:
                self.put(row + 4, ELSEWHERE), self.put(row + 12, 2)
        self.put(ROWS + 140, len(self.settings))
        self.put(SCREEN, 0x45200080)
        for i in range(len(self.settings)):
            self.put(ROWS + 28 * i + 20, 0x45300000 + i)
        return self.seen()

    def close(self):
        self.put(SCREEN, 0), self.put(FUNCTIONS, 0)

    def row(self):
        return ROWS + 28 * self.settings.index(DIGITAL_IS)

    def values(self):
        return [self.get(self.get(self.row() + 4) + 4 * i) for i in range(self.get(self.row() + 12))]

    def number_of(self, value):
        self.picture(value)
        return self.get(ANSWER) & 0xFFFFFF

    def picture(self, value):
        self.put(ANSWER, 0xAAAAAAAA), self.put(ANSWER + 4, 0x55555555), self.put(ANSWER + 8, 0)
        assert self.lib.ce_dials_picture_entry(value, ANSWER) == 1
        assert (self.get(ANSWER + 4), self.get(ANSWER + 8)) == (0x55555555, 1)
        number_of = self.get(ANSWER)
        return self.menu.image(number_of & 0xFFFFFF) if number_of else None

    def seen(self):
        """The pictures side by side, and which one is marked. Canon marks the first when it does not find the value."""
        values, now = self.values(), self.get(self.row() + 16)
        return [self.picture(value) for value in values], values.index(now) if now in values else -1

    def step(self, by):
        """Canon asks for value and list anew, goes on, sets, and notes in the row what it has set."""
        now, values = self.menu.show(), self.menu.values(PLACE)
        value = values[(values.index(now) + by) % len(values)]
        if value != now:
            self.menu.take(value)
            self.put(self.row() + 16, value)
        return self.seen()


class DialsTests(choice.ChoiceTest):
    def dials(self, **words):
        return Dials(self.start(**words))

    def test_it_opens_with_four_and_the_chosen_one_is_marked(self):
        for mode in (LIVE, OVERVIEW):
            for setting, chosen, at in ((OFF, 0, OFF), (ON, 1, ON), (ENHANCED, 0, ENHANCED), (ENHANCED, 1, OURS)):
                for settings in ((DIGITAL_IS,), (ISO, DRIVE, 5, 7, DIGITAL_IS)):
                    dials = self.dials(chosen=bool(chosen), setting=setting)
                    self.assertEqual(dials.open(*settings, mode=mode), (BUTTONS, at))
                    self.assertEqual((dials.menu.stored(), dials.menu.refused()), ([], None))
                    self.tearDown()

    def test_the_dial_goes_round_both_ways(self):
        for mode in (LIVE, OVERVIEW):
            for by in (1, -1):
                dials, at = self.dials(), OFF
                dials.open(mode=mode)
                for _ in range(9):
                    at = (at + by) % 4
                    self.assertEqual(dials.step(by), (BUTTONS, at))
                    self.assertEqual((dials.menu.stored(), dials.menu.chosen()), ([min(at, 2)], int(at == OURS)))
                self.assertIsNone(dials.menu.refused())
                self.tearDown()

    def test_the_pictures_noted_when_it_opened_stay_right(self):
        """A step of the dial does not ask for them again. It only draws the numbers that Canon got before."""
        for chosen in (0, 1):
            dials = self.dials(chosen=bool(chosen), setting=ENHANCED)
            dials.open()
            noted = []
            for value in VALUES:
                dials.picture(value)
                noted.append(dials.get(ANSWER) & 0xFFFFFF)
            for _ in range(5):
                self.assertEqual([dials.menu.image(n) for n in noted], BUTTONS)
                dials.step(1)
            self.tearDown()

    def test_enhanced_is_canons(self):
        dials = self.dials(chosen=True, setting=ENHANCED)
        dials.open()
        self.assertEqual(dials.step(-1), (BUTTONS, ENHANCED))
        self.assertEqual((dials.menu.stored(), dials.menu.lib.ce_choice_now(), dials.menu.sign()), ([2], 0, "enhanced"))

    def test_all_places_agree(self):
        dials = self.dials()
        menu = dials.menu
        dials.open(), dials.step(-1), dials.close()
        self.assertEqual((menu.quick(), menu.sign()), ((BUTTONS, OURS, "Calm Edges"), "calm edges"))
        menu.overview()
        self.assertEqual(menu.entry(), ("Calm Edges", "calm edges"))
        menu.choose(ENHANCED)
        self.assertEqual(dials.open(), (BUTTONS, ENHANCED))
        dials.close(), menu.touch(OURS)
        self.assertEqual(dials.open(), (BUTTONS, OURS))

    def test_photo_mode_has_canons_two_and_the_choice_rests(self):
        dials = self.dials(chosen=True, setting=ON)
        dials.menu.host("photo", 1)
        self.assertEqual(dials.open(), (BUTTONS[:2], ON))
        self.assertEqual(dials.step(1), (BUTTONS[:2], OFF))
        self.assertEqual((dials.menu.stored(), dials.menu.chosen()), ([0], 1))

    def test_after_the_screen_has_closed_nobody_gets_our_number_from_its_rows(self):
        """Canon leaves the rows as they are."""
        dials = self.dials(chosen=True, setting=ENHANCED)
        dials.open(), dials.close()
        self.assertEqual((dials.menu.show(), dials.menu.values()), (2, [0, 1, 2]))
        self.assertEqual([dials.lib.ce_dials_ask(at) for at in (0, PLACE, dials.row() + 4)], [0, 0, 0])

    def test_without_digital_is_on_it_the_screen_is_canons(self):
        dials = self.dials(chosen=True, setting=ENHANCED)
        dials.open(DIGITAL_IS), dials.close()
        dials.settings = (DRIVE,)
        for word in range(38):
            dials.put(ROWS + 4 * word, 0)
        dials.put(ROWS, DRIVE), dials.put(ROWS + 4, ELSEWHERE), dials.put(ROWS + 12, 4), dials.put(SCREEN, 0x45200080)
        for mode in (LIVE, 0xC049):
            dials.put(number("GUI_MODE"), mode)
            self.assertEqual((dials.menu.show(), dials.menu.values()), (2, [0, 1, 2]))

    def test_each_thing_that_is_wrong_leaves_canons_three_and_ends_with_it(self):
        getter = number("IMAGES_GETTER")
        faults = {
            "start": (lambda m: m.host("on", 0), lambda m: m.host("on", 1), NO_START),
            "stack": (lambda m: m.put(host.TCB + 0x1C, host.STACK + 0x2F00 - 0x7FC), lambda m: m.put(host.TCB + 0x1C, host.STACK), NO_STACK),
            "pictures": (lambda m: m.put(getter, 0xE0000001), lambda m: m.put(getter, m.own("getter")), NO_PICTURE),
        }
        for name, (break_it, repair_it, why) in faults.items():
            with self.subTest(name):
                dials = self.dials(chosen=False, setting=ENHANCED)
                menu = dials.menu
                break_it(menu)
                for _ in range(3):
                    dials.open()
                    self.assertEqual((dials.values(), dials.seen()[1], menu.refused()[:2]), ([0, 1, 2], ENHANCED, (AT_CHOICES, why)))
                    dials.close()
                dials.open(), repair_it(menu)
                for at in (OFF, ON, ENHANCED):  # the rows still have Canon's three, and so has the dial
                    self.assertEqual((dials.step(1)[1], menu.stored(), menu.chosen()), (at, [at], 0))
                dials.close()
                self.assertEqual(dials.open(), (BUTTONS, ENHANCED))
                self.assertEqual(dials.step(1), (BUTTONS, OURS))
                break_it(menu)  # while it is open: Canon's three again, and each is found in our four
                self.assertEqual((menu.stored(), dials.step(1)[1], menu.stored(), menu.chosen()), ([2], OFF, [0], 0))
                repair_it(menu)
                self.tearDown()

    def test_with_canons_three_enhanced_has_canons_symbol(self):
        """Also while Calm Edges is on: then Canon's own number of this symbol shows ours."""
        dials = self.dials(chosen=True, setting=ENHANCED)
        dials.menu.task(0x7FC)
        self.put_three(dials)
        self.assertEqual((dials.menu.lib.ce_choice_now(), dials.menu.image(0x4A5)), (1, "calm edges"))
        self.assertEqual((dials.seen(), dials.number_of(ENHANCED)), ((BUTTONS[:3], ENHANCED), 0x4F6))
        dials.menu.task()
        dials.step(-1)
        self.assertEqual(dials.step(1), (BUTTONS[:3], ENHANCED))
        self.assertEqual((dials.menu.stored(), dials.menu.chosen()), ([1, 2], 0))

    def test_without_our_table_the_number_of_enhanced_is_canons(self):
        """The deleted number is empty in Canon's table."""
        dials = self.dials(chosen=True, setting=ENHANCED)
        getter = number("IMAGES_GETTER")
        dials.open()
        for put, picture in ((0xE0000001, 0x4A5), (dials.menu.own("getter"), 0x4F6)):
            dials.put(getter, put)
            self.assertEqual(dials.number_of(ENHANCED), picture)

    def put_three(self, dials):
        task, dials.menu.task = dials.menu.task, lambda: None
        dials.open()
        dials.menu.task = task

    def test_pictures_of_other_numbers(self):
        """Canon's own function gives none, too."""
        dials = self.dials()
        dials.open()
        self.assertEqual([dials.picture(value) for value in (*VALUES, 3, 0x101, 0xFFFFFFFF)], [*BUTTONS, None, None, None])


if __name__ == "__main__":
    unittest.main()
