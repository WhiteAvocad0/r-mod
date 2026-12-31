"""--calm-edges, the C files in the fake camera of calm_edges_host.py: the bending, the line over the live picture, the log.

The camera's picture itself cannot be judged here. The build side is in tests/test_calm_edges.py, which runs these tests too. Alone:
python3 -m unittest discover -s src/experimental/is_calm_edges/tests"""
import csv
import math
from pathlib import Path
import re
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))

import calm_edges_host as host  # noqa: E402
from calm_edges_host import Camera, MEASURED, WIDE, canon_names, ce  # noqa: E402

X, Y = 9, 10  # Canon's two words of the bending


def ours(camera, last=30):
    """How many of the last pictures have words that are not Canon's."""
    return sum(before != after for before, after in camera.pictures[-last:])


def away(camera):
    """How far the last picture is from Canon's, in counts."""
    before, after = camera.pictures[-1]
    return max(abs(after[n] - before[n]) for n in (X, Y)) / 256


def made_up_turns():
    """Three movements of a hand that holds a camera, (left/right, up/down) in degree/s for each picture: quick turns to and fro with up to 81 degree/s, slow turns with a
    jerky tilt, and shaking, first to the sides, then up and down. Invented, with the size and the speed that real ones have."""
    def wave(n, hertz, begin=0.0):
        return math.sin(2 * math.pi * (hertz * n * host.PERIOD / 1e6 + begin))

    def while_in(n, first, last):  # softly in and out within half a second
        return max(0.0, min(1.0, (n - first) / 15, (last - n) / 15))

    quick = [(42 * wave(n, 0.23) + 36 * wave(n, 0.11, 0.1) + 3 * wave(n, 4.7), 5 * wave(n, 0.37) + 2 * wave(n, 5.3) + 22 * while_in(n, 170, 215) * wave(n, 2.3))
             for n in range(520)]
    most = max(abs(side) for side, _ in quick)
    slow = [(24 * wave(n, 0.13) * while_in(n, 0, 330) + 13 * wave(n, 0.21) * while_in(n, 400, 680) + 0.7 * wave(n, 6.1),
             14 * wave(n, 0.29) * while_in(n, 200, 480) + 45 * while_in(n, 370, 450) * wave(n, 1.9) + 0.8 * wave(n, 5.1)) for n in range(680)]
    shaking = [(33 * while_in(n, 140, 300) * wave(n, 0.62) + 0.9 * wave(n, 5.7),
                26 * while_in(n, 15, 150) * wave(n, 0.68) + 37 * while_in(n, 310, 465) * wave(n, 0.93) + 0.9 * wave(n, 6.7)) for n in range(470)]
    return [[(81 * side / most, up) for side, up in quick], slow, shaking]


def ready(choice=ce.ON, lens=MEASURED, turn=6.0, **words):
    """A camera in which our words have been in the picture for a moment."""
    camera = Camera(choice, lens, **words)
    camera.run(8)
    camera.run(1.5, side=turn)
    return camera


class CameraTest(unittest.TestCase):
    camera = None

    def use(self, camera):
        self.camera = camera
        return camera

    def tearDown(self):
        if self.camera:  # the only word of Canon's that may ever change, and every call as Canon needs it
            self.assertEqual(self.camera.number("wrong").value, 0)
            for before, after in self.camera.pictures:
                self.assertEqual((before[:X], before[Y + 1:]), (after[:X], after[Y + 1:]))
                self.assertLessEqual(max(abs(after[X]), abs(after[Y])), 85 * 256)


class PictureTests(CameraTest):
    def test_a_turn_bends_the_picture_and_a_quiet_hand_hardly(self):
        camera = self.use(ready())
        self.assertEqual(ours(camera), 30)
        self.assertGreater(abs(camera.pictures[-1][1][X]), 5 * 256)
        self.assertLess(abs(camera.pictures[-1][1][Y]), 256)
        side = camera.pictures[-1][1][X]
        other = self.use(ready(turn=-6.0))
        self.assertLess(other.pictures[-1][1][X] * side, 0)

    def test_nothing_is_calculated_without_enough_stack(self):
        for words in ({"free": 532}, {"size": 700}, {"name": b"EISX"}, {"size": 0x20000}):
            camera = self.use(Camera())
            camera.stack(**words)
            camera.run(8, side=6.0)
            self.assertEqual((ours(camera, 200), camera.shown), (0, ["Calm Edges off: Task has too little stack"]), words)
        camera = self.use(Camera())
        camera.stack(free=536)
        camera.run(8, side=6.0)
        self.assertEqual((ours(camera), camera.shown), (30, ["Calm Edges on"]))

    def test_each_call_looks_at_its_own_stack(self):
        """The permission is for one task and one depth. It was given a moment ago, and for another call."""
        floor = host.STACK + 536
        for task, stack in ((host.TASK, floor - 4), (0x5800, floor + 4), (0x5800, floor + 0x4000)):
            camera = self.use(ready())
            deep = host.C.c_uint32.in_dll(camera.lib, "ce_host_stack")
            usual, deep.value = deep.value, stack
            camera.put(KERNEL_CURRENT_TASK=task)
            camera.picture(side=6.0)
            self.assertEqual(ours(camera, 1), 0, (task, stack))
            deep.value = usual
            camera.put(KERNEL_CURRENT_TASK=host.TASK)
            camera.picture(side=6.0)
            self.assertEqual(ours(camera, 1), 1, "the next call has enough again")
            camera.run(4, side=6.0)
            self.assertEqual(ours(camera), 30, "and it is no reason for ever")

    def test_without_known_sizes_the_calculation_gives_canons_words(self):
        """The conditions let no such picture come so far. The calculation does not rely on that."""
        camera = self.use(Camera())
        matrix, word = (host.C.c_int32 * 12)(*camera.matrix(3, -2, 1, 0x100)), (host.C.c_int32 * 2)()
        self.assertEqual(camera.lib.host_calculate_without_room(matrix, word), 0)
        self.assertEqual(list(word), [3 * 256, -2 * 256])

    def test_canon_makes_its_task_anew_with_another_stack(self):
        """The deepest place belongs to the stack before. It is found again by itself, whether the new stack lies above, below, or over the old one."""
        for by in (0x4000, -0x4000, 0x100, -0x100):
            camera = self.use(ready())
            deep = host.C.c_uint32.in_dll(camera.lib, "ce_host_stack")
            start = host.STACK + by
            camera.lib.host_put(host.TASK + 0x1C, start)
            for at in range(0, 1024, 4):
                camera.lib.host_put(start + at, 0x19980218)
            deep.value = start + host.STACK_FREE
            camera.run(8, side=6.0)
            self.assertEqual(ours(camera), 30, by)

    def test_quick_turns_to_and_fro_do_not_stop_ours(self):
        for number, turns in enumerate(made_up_turns()):
            camera = self.use(ready(turn=0))
            for _ in range(4 if number == 0 else 1):
                camera.follow(turns)
            self.assertEqual(ours(camera, len(turns)), len(turns), number)

    def test_the_same_picture_in_another_movie_mode_stops_nothing(self):
        """Low resolution in standby: normal 4K until REC, 4K HQ from then on. With any other mode Canon's words come, also when its picture is the same."""
        for mode, same in ((15, True), (21, False), (31, False)):
            for late in (0, 4):  # pictures until the worker looks
                camera = Camera()
                camera.movie_modes()
                camera.put(DRIVE_MODE=9)
                self.use(camera).run(8, side=6.0)
                self.assertEqual(ours(camera), 30)
                for now in (mode, 9):
                    camera.put(DRIVE_MODE=now, RECORDING_STATE=3 if now == mode else 0)
                    for _ in range(late):
                        camera.number("clock").value += host.PERIOD
                        camera.picture(side=6.0)
                    if late:
                        self.assertEqual(ours(camera, late), late if same else 0, (mode, now))
                    camera.run(1, side=6.0)
                    if same:
                        self.assertEqual(ours(camera), 30, (mode, now, late))
                    camera.run(5, side=6.0)
                    self.assertEqual(ours(camera), 30)
                self.assertEqual(camera.shown, ["Calm Edges on"])

    def test_only_rec_changes_the_movie_mode_without_a_break(self):
        """Not the menu, not at another picture rate, not at 60 pictures a second. And back again only for a moment after the clip.

        "until": pictures with ours after the change. Another crop: none. Another rate: three, as a single number of Canon's may be wrong. No REC: the
        picture is the same, so ours stays for the half second in which REC may still come, and then fades for a second and a half."""
        rec = {"RECORDING_STATE": 3}
        for words, until in ((rec, None), ({"RECORDING_STATE": 1}, None), ({}, 60), ({**rec, "MOVIE_CROPPING": 1 << 24}, 0),
                             ({**rec, "DIGITAL_IS_PERIOD": 41_708}, 3), ({**rec, "DIGITAL_IS_PERIOD": 16_683}, 3), ({"DIGITAL_IS_PERIOD": 41_708}, 3)):
            camera = Camera()
            camera.movie_modes()
            camera.put(DRIVE_MODE=9)
            self.use(camera).run(8, side=6.0)
            self.assertEqual(ours(camera), 30)
            before = len(camera.pictures)
            camera.put(DRIVE_MODE=15, **words)
            camera.run(2.4, side=6.0)
            after = camera.pictures[before:]
            if until is None:
                self.assertEqual(ours(camera, len(after)), len(after), words)
                continue
            self.assertEqual(sum(a != b for a, b in after[until:max(57, until + 12)]), 0, words)  # after two seconds ours comes back
            self.assertEqual(sum(a != b for a, b in after[:min(until, 10)]), min(until, 10), words)
        for seconds, same in ((0.8, True), (1.2, False)):
            camera = Camera()
            camera.movie_modes()
            camera.put(DRIVE_MODE=9)
            self.use(camera).run(8, side=6.0)
            camera.put(DRIVE_MODE=15, RECORDING_STATE=3)
            camera.run(3, side=6.0)
            camera.put(RECORDING_STATE=0)
            camera.run(seconds, side=6.0)
            camera.put(DRIVE_MODE=9)
            camera.run(2.4, side=6.0)
            self.assertEqual(ours(camera, 5), 5 if same else 0, seconds)

    def test_a_wrong_picture_time_from_before_rec_does_not_prove_itself(self):
        """The worker has seen Canon's wrong number already when REC changes the movie mode. While it stays, only our own measurement says what is right."""
        for seconds in (0.1, 0.3, 3):  # so long it was there
            for wrong in (16_683, 41_708):
                for stays in (True, False):
                    camera = Camera()
                    camera.movie_modes()
                    camera.put(DRIVE_MODE=9)
                    self.use(camera).run(8, side=6.0)
                    camera.put(DIGITAL_IS_PERIOD=wrong)
                    camera.run(seconds, side=6.0)
                    self.assertEqual(ours(camera, 3), 3)
                    before = len(camera.pictures)
                    camera.put(RECORDING_STATE=3, DRIVE_MODE=15, **({} if stays else {"DIGITAL_IS_PERIOD": host.PERIOD}))
                    camera.run(1.5, side=6.0)
                    after = [a != b for a, b in camera.pictures[before:]]
                    self.assertEqual(sum(after), 3 if stays else len(after), (seconds, wrong, stays))
                    self.assertEqual(sum(after[:3]), 3)

    def standby(self, choice=ce.ON, period=host.PERIOD, seconds=8):
        """In normal 4K, held still."""
        camera = Camera(choice)
        camera.movie_modes()
        camera.period = period
        camera.put(DRIVE_MODE=9, DIGITAL_IS_PERIOD=period)
        self.use(camera).run(seconds)
        return camera

    def rate_changes(self, camera, period, turn, pictures, stop=66_081, late=(), behind=0, words=(), numbers=None):
        """The movie mode stays, the pictures come at another rate: the sensor stands still for a moment, and Canon's first number is that time.
        "late": how much later than they should our clock says that these pictures came, us. "behind": pictures
        by which Canon's number comes later. "numbers": Canon's own ones, in place of both. "words": us from the angle to the words, 4000 if not said.
        Returns our bending left/right for each picture."""
        clock, begins, own = camera.number("clock"), camera.next - camera.period + stop, []
        numbers = numbers or [camera.period] * behind + [stop]
        camera.period = period
        for n in range(pictures):
            at = begins + n * period
            while camera.time + host.TICK <= at:
                camera.time += host.TICK
                clock.value = camera.time
                camera.tick()
            camera.put(DIGITAL_IS_PERIOD=numbers[n] if n < len(numbers) else period)
            clock.value = at + (late[n] if n < len(late) else 0)
            own.append(camera.picture(side=turn, more=(words[n] if n < len(words) else 4000) - 4000)[X] / 256)
            camera.next = at + period
        return own

    def test_another_picture_rate_keeps_the_size_of_the_turns(self):
        """A standby at 30 pictures a second and a clip at 60 can have the same movie mode. Before our own measurement is ready, a turn must not count twice as much."""
        for before, after in ((host.PERIOD, 16_683), (host.PERIOD, 20_000), (host.PERIOD, 41_708), (16_683, host.PERIOD)):
            for late in ((), (0, 900, -800, 1200, -900, 700)):
                changed = self.rate_changes(self.standby(period=before), after, 25.0, 20, late=late)
                known = self.rate_changes(self.standby(period=after), after, 25.0, 20)
                self.assertGreater(abs(known[-1]), 8)
                for n in (9, 14, 19):
                    self.assertAlmostEqual(changed[n] / known[n], 1, delta=0.06, msg=(before, after, late, n))

    def test_an_angle_that_is_read_late_does_not_count_a_turn_twice(self):
        """Canon says 16.7 ms, our clock 19 for one picture and 14.4 for the next: neither of them is one of the 33.4 ms from before. The same when Canon's number is still the old one."""
        known = self.rate_changes(self.standby(period=16_683), 16_683, 25.0, 20)
        for behind in (0, 1, 2):
            for late in ((0, 2_317) * 5, (0, 12_600) * 10, (0, 6_000, 0, 0) * 3, (0, 0, 9_000, 0, 0, 0, 9_000), (0, 0, 0, 12_600)):
                if behind == 2 and max(late) > 4_000:
                    continue  # late by more, and Canon's number is the old one: nothing says that the rate is another one
                words = [1_500 if l == 12_600 else 4_000 for l in late]  # later the next picture has begun already
                changed = self.rate_changes(self.standby(), 16_683, 25.0, 20, late=late, behind=behind, words=words)
                for n in (9, 14, 19):
                    more = 0.1 if max(late) > 9_000 else 0.06
                    self.assertLess(changed[n] / known[n], 1 + more, (behind, late, n))
                    self.assertGreater(changed[n] / known[n], 0.8 if behind else 1 - more, (behind, late, n))  # with it the rate after the stop is missing: less, not more

    def test_a_turning_rate_that_is_read_too_late_does_not_count(self):
        """20 ms after the angle the mean of the next picture stands there at 60 pictures a second, whatever the rate was before."""
        for late in (0, 2_317, 6_000, 9_000, 14_000):
            for at in (3, 5):
                camera = self.standby(ce.LOG)
                camera.put(RECORDING_STATE=3)
                self.rate_changes(camera, 16_683, 6.0, 80, late=[0] * at + [late], words=[4000] * at + [20_000])
                camera.put(RECORDING_STATE=0)
                camera.run(6)
                rows = list(csv.DictReader(line for line in camera.files["B:/CEDGE001.CSV"].decode().splitlines() if line.strip() and line[0] != "#"))
                self.assertEqual(rows[at]["why"], "No rate for this picture", (late, at))
                self.assertEqual({row["why"] for row in rows[at + 3:]}, {""}, (late, at))

    def test_a_late_picture_at_60_is_not_taken_for_one_at_30(self):
        """12.6 ms late: 29.3 ms since the picture before, close to the 33.4 from before. 5 ms after that angle the next picture has begun, and with it comes its mean."""
        for at in (1, 2, 3, 5):
            camera = self.standby(ce.LOG)
            camera.put(RECORDING_STATE=3)
            self.rate_changes(camera, 16_683, 6.0, 80, late=[0] * at + [12_600], words=[4000] * at + [5_000])
            camera.put(RECORDING_STATE=0)
            camera.run(6)
            rows = list(csv.DictReader(line for line in camera.files["B:/CEDGE001.CSV"].decode().splitlines() if line.strip() and line[0] != "#"))
            self.assertEqual(rows[at]["why"], "No rate for this picture", at)
            self.assertEqual({row["why"] for row in rows[at + 1:]}, {""}, at)  # also the next one, whose angle comes only 4.1 ms after the late one

    def test_a_missing_picture_and_no_number_are_no_proof_of_the_old_rate(self):
        """Our clock may speak for the old number against Canon's only when it did so for the picture right before, and against a real number."""
        for turn in (6.0, -6.0):
            camera = self.standby(ce.LOG)
            camera.put(DIGITAL_IS_PERIOD=16_683, RECORDING_STATE=3)
            camera.follow([(turn, 0.0)])  # Canon says 60 already, this picture still came at 30
            camera.frame += 1
            self.rate_changes(camera, 16_683, turn, 80, late=[0, 12_600], words=[4_000, 5_000], numbers=[16_683])
            camera.put(RECORDING_STATE=0)
            camera.run(6)
            rows = list(csv.DictReader(line for line in camera.files["B:/CEDGE001.CSV"].decode().splitlines() if line.strip() and line[0] != "#"))
            self.assertEqual(rows[2]["why"], "No rate for this picture")
        known = self.rate_changes(self.standby(period=16_683), 16_683, 25.0, 20)
        for late in ((), (0, 12_600) * 3):
            changed = self.rate_changes(self.standby(), 16_683, 25.0, 20, late=late, words=[1_500 if n else 4_000 for n in late], numbers=[0] * 20)
            self.assertLess(max(a / b for a, b in zip(changed, known)), 1.06, late)  # the turn during the stop is missing: less, not more

    def test_a_clip_at_60_out_of_a_standby_at_30_does_not_begin_anew(self):
        for turn in (0.0, 6.0, -25.0):
            camera = self.standby(ce.LOG)
            camera.put(RECORDING_STATE=3)
            self.rate_changes(camera, 16_683, turn, 120)
            camera.put(RECORDING_STATE=0)
            camera.run(6)
            rows = list(csv.DictReader(line for line in camera.files["B:/CEDGE001.CSV"].decode().splitlines() if line.strip() and line[0] != "#"))
            self.assertEqual(len(rows), 120)
            self.assertEqual([(n, row["why"], row["strength"]) for n, row in enumerate(rows) if (row["why"], row["strength"]) != ("", "0.70")], [], turn)
            steps = [abs(float(b["ours_side"]) - float(a["ours_side"])) for a, b in zip(rows, rows[1:])]
            self.assertLess(max(steps), 6)

    def test_the_turn_comes_from_the_turning_rate_up_to_60_pictures_a_second(self):
        for period, source in ((41_708, "the turning rate"), (20_000, "the turning rate"), (16_683, "the turning rate"), (8_342, "Canon's angle")):
            camera = self.standby(ce.LOG, period)
            camera.put(RECORDING_STATE=3)
            camera.run(1.5)
            camera.put(RECORDING_STATE=0)
            camera.run(6)
            self.assertRegex(camera.files["B:/CEDGE001.CSV"].decode().splitlines()[2], f"turn from {source}$")

    def test_canons_wrong_picture_time_changes_no_turn(self):
        """Only what our clock says too counts."""
        right = self.standby()
        right.run(0.6, side=12.0)
        for wrong in (0, 16_683, 25_000, 41_708, 66_081, 0xFFFFFFFF):
            camera = self.standby()
            camera.put(DIGITAL_IS_PERIOD=wrong)
            camera.run(0.6, side=12.0)
            self.assertAlmostEqual(camera.pictures[-1][1][X] / right.pictures[-1][1][X], 1, delta=0.02, msg=wrong)

    def test_the_corners_are_checked_with_the_larger_picture_of_both_modes(self):
        """Normal 4K shows 2867 x 1511 half points, 4K HQ 2868 x 1512."""
        for mode in (9, 15):
            camera = Camera(DRIVE_MODE=mode)
            camera.movie_modes()
            self.use(camera).run(8, side=6.0)
            shared = (host.C.c_uint32 * (4 * host.CONDITIONS + 1)).in_dll(camera.lib, "ce_shared")
            at = shared[4 * host.CONDITIONS] * host.CONDITIONS
            self.assertEqual(list(shared[at + 16:at + 20]), [4096, 2160, 2868, 1512], mode)

    def test_a_turning_rate_that_no_hand_makes_ends_in_canons_words(self):
        """300 degree/s to one side and to the other in turns, or always to one side: a wrong sensor. For a while, and for ever."""
        faults = {"in turns": lambda n: 300 if n % 2 else -300, "two and two": lambda n: 300 if n % 4 < 2 else -300, "one side": lambda n: 300,
                  "with good ones between": lambda n: (300, -300, 0)[n % 3], "less, but in turns": lambda n: 100 if n % 2 else -100}
        for name, fault in faults.items():
            for up in (False, True):
                camera = self.use(ready())
                camera.follow([(0, fault(n)) if up else (fault(n), 0) for n in range(600)])
                for before, after in camera.pictures[-550:]:  # ours has faded out, and there is no new try while it goes on
                    self.assertLess(max(abs(after[n] - before[n]) for n in (X, Y)), 128, (name, up))
                camera.run(0.9, side=6.0)
                self.assertLess(away(camera), 0.5, "not at the first good one")
                camera.run(8, side=6.0)
                self.assertEqual(ours(camera), 30, (name, up))

    def test_a_few_wrong_rates_change_nothing(self):
        camera = self.use(ready())
        camera.follow([((300 if n // 30 % 2 else -300) if n % 30 < 2 else 6, 0) for n in range(600)])
        self.assertEqual(ours(camera, 600), 600)

    def test_after_a_reason_of_a_moment_ours_comes_back_at_once(self):
        for seconds, back in ((0.2, 60), (1.0, 0)):
            camera = self.use(ready())
            camera.put(LENS_READY=0)
            camera.run(seconds, side=6.0)
            camera.put(LENS_READY=1)
            camera.run(2 if back else 1.9, side=6.0)
            self.assertEqual(ours(camera, 60 if back else 10), back)

    def test_nothing_of_ours_without_enhanced_or_without_the_mod(self):
        for words in ({"DIGITAL_IS": 3}, {"DIGITAL_IS": 0}, {"MOTION_CLOCK": 0}, {"MOTION_ASLEEP": 1}):
            camera = self.use(ready(**words))
            self.assertEqual(ours(camera, len(camera.pictures)), 0, words)
        camera = self.use(Camera())
        camera.number("on").value = 0  # Canon's code was not the one that we know: the worker does nothing
        camera.run(8, side=6.0)
        self.assertEqual((ours(camera, 200), camera.shown, camera.number("writes").value), (0, [], 0))

    def test_strength_by_focal_length(self):
        for focal, line, used in ((14, "Calm Edges on (calculated)", True), (50, "Calm Edges on (calculated)", True),
                                  (13, "Calm Edges off: below 14 mm", False), (51, "Calm Edges off: above 50 mm", False)):
            camera = self.use(ready(lens={**WIDE, "focal": focal}))
            self.assertEqual(camera.shown, [line])
            self.assertEqual(ours(camera) > 0, used, focal)

    def test_lenses_that_are_left_to_canon(self):
        for lens, reason in (({"name": b"RF5.2mm F2.8 L DUAL FISHEYE", "special": 0x100}, "Lens makes two pictures"),
                             ({"name": b"EF8-15mm f/4L FISHEYE USM", "mount": 0}, "A fisheye bends lines"),
                             ({"name": b"TS-E17mm f/4L", "mount": 0}, "The lens can be shifted"),
                             ({"mount": 1}, "Lens data do not fit"), ({"focal": 0}, "Focal length not known")):
            camera = self.use(ready(lens={**WIDE, **lens}))
            self.assertEqual((camera.shown, ours(camera, 200)), (["Calm Edges off: " + reason], 0))
        camera = self.use(ready(lens={**WIDE, "stabilizer": False}))  # a lens without a stabilizer is no reason
        self.assertEqual(ours(camera), 30)
        for words, reason in (({"LENS_SWITCH": 0}, "IS switch of lens is off"), ({"LENS_TOLD+4": 4}, "Lens corrects the edges"),
                              ({"LENS_READY": 0}, "The lens is not ready"), ({"LENS_THERE": 0}, "The lens gives no data"),
                              ({"DRIVE_MODE": 1}, "Not in this movie mode")):
            camera = self.use(ready(**words))
            self.assertEqual((camera.shown, ours(camera, 200)), (["Calm Edges off: " + reason], 0))

    def test_canons_words_at_once_when_the_room_is_not_known(self):
        lens = {"LENS_NUMBERS": 0x22220000}
        for words in ({"DIGITAL_IS": 3}, {"DRIVE_MODE": 5}, {"MOVIE_CROPPING": 1 << 24}):
            for more in ({}, lens, {"LENS_SWITCH": 0}, {"DIGITAL_IS_UP+12": 3}):  # a reason that fades must not hide it
                camera = self.use(ready())
                camera.put(**words, **more)
                camera.picture(side=6.0)
                self.assertEqual(ours(camera, 1), 0, (words, more))
        camera = self.use(ready())  # 12 words that are built in another way
        camera.picture(side=6.0, one=0x101)
        self.assertEqual(ours(camera, 1), 0)

    def test_leaving_enhanced_is_seen_while_something_else_already_waits(self):
        camera = self.use(ready())
        camera.put(LENS_SWITCH=0)
        camera.run(0.3, side=6.0)  # the worker has told the hook of the switch, our words fade out
        self.assertGreater(ours(camera, 1), 0)
        camera.put(DIGITAL_IS=3)
        camera.picture(side=6.0)
        self.assertEqual(ours(camera, 1), 0)

    def test_everything_else_fades(self):
        for words in ({"LENS_NUMBERS": 0x22220000}, {"LENS_SWITCH": 0}, {"DIGITAL_IS_SIDE+12": 3}, {"LENS_TOLD+4": 4}):
            camera = self.use(ready())
            last = camera.pictures[-1][1][X]
            camera.put(**words)
            ways = [camera.picture(side=6.0)[X]]
            for _ in range(40):  # a new lens is ours again after two seconds
                camera.run(0.04, side=6.0)
                ways.append(camera.pictures[-1][1][X])
            self.assertGreater(abs(ways[0]), abs(last) // 2, words)
            self.assertTrue(all(abs(b - a) <= abs(last) // 3 for a, b in zip(ways, ways[1:])), words)
            self.assertLess(away(camera), 0.5, words)

    def test_a_smaller_limit_holds_from_its_first_picture_on(self):
        camera = self.use(ready(turn=9.0))
        self.assertGreater(abs(camera.pictures[-1][1][X]), 3 * 256)
        camera.put(**{"DIGITAL_IS_LIMITS": 2, "DIGITAL_IS_LIMITS+4": 2})
        self.assertLessEqual(abs(camera.picture(side=9.0)[X]), 2 * 256)
        self.assertLessEqual(abs(camera.picture(side=9.0, step=0)[X]), 2 * 256)  # and when Canon asks for the picture once more

    def test_ours_goes_further_than_canon_only_with_the_measured_lens(self):
        """What the corners do beyond Canon's limit depends on how the lens draws them, and only one lens was measured."""
        for lens, canon, most in ((MEASURED, 26, 44), (MEASURED, 17, 17), ({**WIDE, "focal": 35}, 26, 26), (WIDE, 46, 46), ({**WIDE, "focal": 15}, 85, 85),
                                  ({**WIDE, "focal": 14}, 80, 80), ({**WIDE, "focal": 50}, 14, 14), (WIDE, 200, 64)):
            camera = self.use(Camera(lens=lens, **{"DIGITAL_IS_LIMITS": canon, "DIGITAL_IS_LIMITS+4": canon}))
            camera.run(8)
            camera.follow(made_up_turns()[2])
            furthest = max(abs(after[a]) for before, after in camera.pictures[-470:] if before != after for a in (X, Y)) / 256
            self.assertLessEqual(furthest, most, (lens, canon))
            self.assertGreater(furthest, 0.8 * most, (lens, canon))
            self.tearDown()

    def test_without_a_limit_of_canon_a_lens_that_was_not_measured_is_canons(self):
        for canon in (0, -1):
            camera = self.use(ready(lens=WIDE, **{"DIGITAL_IS_LIMITS": canon & 0xFFFFFFFF, "DIGITAL_IS_LIMITS+4": canon & 0xFFFFFFFF}))
            self.assertEqual(ours(camera, 100), 0)

    def test_a_missing_rate_goes_on_and_two_do_not(self):
        camera = self.use(ready())
        last = camera.pictures[-1][1][X]
        for expected in (0.3, 1.1):
            camera.block(0x40, 1)  # Canon's controller is still at work on it
            word = camera.picture(side=6.0)[X]
            camera.block(0x40, 0)
            self.assertLess(abs(word - last), abs(last) * expected)
        camera = self.use(ready())
        for _ in range(40):
            camera.block(0x40, 1)
            camera.run(0.04, side=6.0)
        self.assertLess(away(camera), 0.5)

    def test_when_the_worker_stands_still_canon_gets_its_picture_back(self):
        camera = self.use(ready())
        for _ in range(60):
            camera.number("clock").value += host.PERIOD
            camera.picture(side=6.0)
        self.assertLess(away(camera), 0.5)

    def test_half_written_conditions_do_not_count(self):
        camera = self.use(ready())
        shared = (host.C.c_uint32 * (4 * host.CONDITIONS)).in_dll(camera.lib, "ce_shared")
        for place in range(4):
            shared[place * host.CONDITIONS] += 1  # .number, not .again
        camera.picture(side=6.0)
        self.assertEqual(ours(camera, 1), 0)


class LineTests(CameraTest):
    def test_the_line_stands_there_for_five_seconds_once(self):
        camera = self.use(Camera())
        camera.run(2.5)
        self.assertEqual(camera.line(), "")
        camera.run(2)
        self.assertEqual(camera.line(), "Calm Edges on")
        camera.run(6)
        self.assertEqual(camera.line(), "")
        camera.run(20)
        self.assertEqual(camera.shown, ["Calm Edges on"])
        camera.put(DIGITAL_IS=3)  # On: Canon's own, and nothing to say
        camera.run(6)
        self.assertEqual(camera.line(), "")
        camera.put(DIGITAL_IS=4)
        camera.run(5)
        self.assertEqual(camera.line(), "Calm Edges on")

    def test_it_waits_for_the_live_picture(self):
        for words, back in (({"GUI_MODE": 1}, {"GUI_MODE": 0}), ({"LIVE_VIEW_DIALOG": 0}, {"LIVE_VIEW_DIALOG": 0x9000}),
                            ({"LIVE_VIEW_OVER": 3}, {"LIVE_VIEW_OVER": 0}), ({"LIVE_VIEW_OVER": 61}, {"LIVE_VIEW_OVER": 0}),
                            ({"DISPLAY_OUTPUT": 2}, {"DISPLAY_OUTPUT": 0}), ({"DISPLAY_MEMORY_USE": 4}, {"DISPLAY_MEMORY_USE": 0})):
            camera = self.use(Camera(**words))
            camera.run(12)
            self.assertEqual(camera.shown, [], words)
            camera.put(**back)
            camera.run(1)
            self.assertEqual(camera.line(), "Calm Edges on", words)
            camera.put(**words)
            camera.run(0.2)
            self.assertEqual(camera.line(), "", words)

    def test_nothing_is_said_in_photo_mode(self):
        camera = self.use(Camera())
        camera.lib.host_put(0x10000 + 0x1F8, 1)
        camera.run(12)
        self.assertEqual(camera.shown, [])

    def test_canon_takes_the_dialog_away(self):
        camera = self.use(Camera())
        camera.run(5)
        dialog = camera.number("dialog").value
        self.assertEqual(camera.lib.host_event(0x804, 0), 1)  # the live view ends: Canon deletes it after our answer
        camera.lib.host_close()
        camera.run(0.3)
        self.assertNotEqual(camera.number("dialog").value, dialog)
        self.assertEqual(camera.line(), "Calm Edges on")
        dialog = camera.number("dialog").value
        self.assertEqual(camera.lib.host_event(0x805, dialog), 0)
        self.assertEqual(camera.number("dialog").value, 0)
        camera.run(0.3)
        camera.put(**{"DIALOG_TAG": 1})  # an address where ours is no longer: forgotten, never deleted
        camera.put(GUI_MODE=1)
        camera.run(1)
        self.assertNotEqual(camera.number("dialog").value, 0)

    def test_refusals_of_canon_are_never_the_end(self):
        for refuse, spare in ((1, 25), (2, 25), (0, 8), (0, 31)):  # no timer, no dialog, too few timers, a number that cannot be
            camera = self.use(Camera())
            camera.number("refuse").value, camera.number("spare").value = refuse, spare
            camera.run(12)
            self.assertEqual(camera.shown, [])
            camera.number("refuse").value, camera.number("spare").value = 0, 25
            camera.run(6)
            self.assertEqual(camera.shown, ["Calm Edges on"])

    def test_a_call_that_comes_too_late_does_nothing(self):
        camera = self.use(Camera())
        camera.gui = False
        camera.run(9)
        run = camera.number("dialog").value
        self.assertEqual(run, 0)
        camera.lib.host_gui(0)
        self.assertEqual((camera.number("dialog").value, camera.line()), (0, ""))
        camera.gui = True
        camera.run(6)
        self.assertEqual(camera.shown, ["Calm Edges on"])

    def test_canon_cancels_the_call(self):
        """The line is asked for again, and a call that comes after the end of its request changes nothing."""
        camera = self.use(Camera())
        camera.gui = False
        camera.run(4)
        camera.lib.host_gui(1)
        self.assertEqual((camera.number("dialog").value, camera.line()), (0, ""))
        camera.gui = True
        camera.run(6)
        self.assertEqual(camera.shown, ["Calm Edges on"])

    def test_another_table_or_another_form_is_left_alone(self):
        dialogs = canon_names.NAMES["DIALOGS"].number
        for at, value in ((None, 0), (dialogs, 1), (0xE0E40000 + 28, 51)):
            camera = self.use(Camera())
            if at is None:
                camera.put(DIALOG_TABLE=0x12345678)
            else:
                camera.lib.host_put(at, value)
            camera.run(12, side=6.0)
            self.assertEqual((camera.shown, camera.number("writes").value), ([], 0))
            self.assertEqual(ours(camera), 30)  # the line is only a line

    def test_every_reason_fits_on_the_line(self):
        camera = self.use(Camera())
        camera.lib.ce_why_text.restype = host.C.c_char_p
        texts = [camera.lib.ce_why_text(n).decode() for n in range(1, 27)]
        self.assertEqual(len(set(texts)), 26)
        self.assertTrue(all(0 < len(t) <= 26 and "," not in t for t in texts))


class LogTests(CameraTest):
    def clip(self, camera, seconds=3.0, wait=6.0, turn=6.0):
        first = len(camera.pictures)
        camera.put(RECORDING_STATE=1)
        camera.run(0.2, side=turn)
        camera.put(RECORDING_STATE=3)
        first = len(camera.pictures)
        camera.run(seconds, side=turn)
        camera.put(RECORDING_STATE=0)
        pictures = camera.pictures[first:]
        camera.run(wait)
        return sum(before != after for before, after in pictures)

    def rows(self, camera, number):
        text = camera.files[f"B:/CEDGE{number:03}.CSV"].decode("ascii")
        self.assertEqual(len(text) % 512, 0)
        lines = text.split("# end of the clip\n")
        self.assertEqual((len(lines), lines[1].strip()), (2, ""))
        head = [line for line in lines[0].splitlines() if line.startswith("#")]
        return head, list(csv.DictReader(line for line in lines[0].splitlines() if not line.startswith("#")))

    def test_the_clips_take_turns_and_the_first_one_is_canons(self):
        camera = self.use(Camera(ce.LOG))
        camera.run(6)
        self.assertEqual(camera.shown, ["Next clip: Canon, Calm Edges off"])
        self.assertEqual(self.clip(camera), 0)
        self.assertEqual(camera.shown[1:], ["Saving log, leave camera on", "Log saved: CEDGE001.CSV, clip 1", "Next clip: Calm Edges on"])
        self.assertGreater(self.clip(camera), 80)
        self.assertEqual(camera.shown[-2:], ["Log saved: CEDGE002.CSV, clip 2", "Next clip: Canon, Calm Edges off"])
        self.assertEqual(self.clip(camera), 0)
        for number, choice in ((1, "off"), (2, "on"), (3, "off")):
            head, rows = self.rows(camera, number)
            self.assertEqual({row["choice"] for row in rows}, {choice})
            self.assertIn("Calm Edges " + ("ON" if choice == "on" else "OFF"), head[2])
            self.assertIn(f"# pictures {len(rows)}, ", head[7])
        self.assertEqual({mode for _, mode in camera.opened}, {0x8501})

    def test_ours_are_worked_out_beside_canons(self):
        camera = self.use(Camera(ce.LOG, WIDE))
        camera.run(6)
        self.clip(camera, seconds=2)
        _, rows = self.rows(camera, 1)
        self.assertEqual({row["shown"] for row in rows}, {"canon"})
        self.assertGreater(max(abs(float(row["ours_side"])) for row in rows), 5)
        self.assertEqual({row["strength"] for row in rows}, {"0.80"})
        self.assertAlmostEqual(sum(float(row["turn_side"]) for row in rows) / len(rows), 6, delta=0.2)
        self.assertAlmostEqual(float(rows[30]["time_ms"]) - float(rows[0]["time_ms"]), 30 * host.PERIOD / 1000, delta=1)

    def test_the_log_names_the_limit_that_counts(self):
        for lens, canon, line in ((MEASURED, (26, 26), "our limit side 44 up 44, Canon's limit side 26 up 26"),
                                  (WIDE, (46, 40), "our limit side 46 up 40, Canon's limit side 46 up 40")):
            camera = self.use(Camera(ce.LOG, lens, **{"DIGITAL_IS_LIMITS": canon[0], "DIGITAL_IS_LIMITS+4": canon[1]}))
            camera.run(6)
            self.clip(camera, seconds=2)
            self.assertIn(line, self.rows(camera, 1)[0][4])

    def test_the_choice_and_the_log_stay_for_the_whole_clip(self):
        camera = self.use(Camera(ce.LOG))
        camera.run(6)
        self.clip(camera)
        camera.put(RECORDING_STATE=3)
        camera.run(1, side=6.0)
        camera.put(DIGITAL_IS=3)
        camera.run(1, side=6.0)
        camera.put(DIGITAL_IS=4)
        camera.run(3, side=6.0)
        camera.put(RECORDING_STATE=0)
        camera.run(5)
        _, rows = self.rows(camera, 2)
        self.assertEqual({row["choice"] for row in rows}, {"on"})
        self.assertEqual({row["why"] for row in rows} & {"Digital IS not Enhanced", "Lens or mode just changed"},
                         {"Digital IS not Enhanced", "Lens or mode just changed"})
        self.assertEqual(rows[-1]["shown"], "ours")

    def test_a_clip_that_leaves_no_log_uses_up_no_turn(self):
        camera = self.use(Camera(ce.LOG))
        camera.run(6)
        self.clip(camera, seconds=0.6)
        self.assertEqual(camera.shown[-2:], ["No log, too short, clip 1", "Next clip: Canon, Calm Edges off"])
        for error, line in ((0x1001, "Log not saved: SD card is full, clip 2"), (0x99, "Log not saved: SD card error, clip 3")):
            camera.fails = [error]
            self.assertEqual(self.clip(camera), 0)
            self.assertEqual(camera.shown[-2:], [line, "Next clip: Canon, Calm Edges off"])
        self.assertEqual(camera.files, {})
        self.assertEqual(self.clip(camera), 0)
        self.assertEqual(camera.shown[-1], "Next clip: Calm Edges on")

    def test_without_conditions_at_the_first_picture_there_is_no_log(self):
        camera = self.use(Camera(ce.LOG))
        camera.run(6)
        shared = (host.C.c_uint32 * (4 * host.CONDITIONS)).in_dll(camera.lib, "ce_shared")
        kept = list(shared)
        for place in range(4):
            shared[place * host.CONDITIONS] += 1
        camera.put(RECORDING_STATE=3)
        camera.picture(side=6.0)
        for place in range(4 * host.CONDITIONS):
            shared[place] = kept[place]
        camera.run(3, side=6.0)
        camera.put(RECORDING_STATE=0)
        camera.run(6)
        self.assertEqual((camera.files, camera.shown[-2:]), ({}, ["No log, clip 1", "Next clip: Canon, Calm Edges off"]))

    def test_without_enough_stack_at_the_first_picture_there_is_no_log(self):
        """Permission that comes later is no begin of the clip."""
        camera = self.use(Camera(ce.LOG))
        camera.run(6)
        camera.stack(free=400)
        camera.put(RECORDING_STATE=3)
        camera.run(1, side=6.0)
        camera.stack()
        camera.run(5, side=6.0)
        camera.put(RECORDING_STATE=0)
        camera.run(6)
        self.assertEqual(camera.files, {})
        self.assertIn("No log, clip 1", camera.shown)
        self.clip(camera)
        self.assertIn("Log saved: CEDGE001.CSV, clip 2", camera.shown)

    def test_a_refusal_of_the_calculation_is_in_the_log(self):
        for own in (0, 1):  # Canon's clip, and ours
            camera = self.use(Camera(ce.LOG))
            camera.run(6)
            for _ in range(own):
                self.clip(camera)
            camera.put(RECORDING_STATE=3)
            camera.follow([(150 if n % 30 < 9 else 0, 0) for n in range(300)])  # a rate that no hand makes: always to the same side
            camera.put(RECORDING_STATE=0)
            camera.run(8)
            _, rows = self.rows(camera, own + 1)
            whys = [row["why"] for row in rows]
            first = whys.index("Bent too far for too long")
            self.assertEqual((set(whys[:first]) - {"", "Angle not good enough"}, set(whys[first:])), (set(), {"Bent too far for too long"}))
            self.assertEqual(rows[first]["shown"], "ours" if own else "canon")  # its last word fades

    def test_a_wrong_turning_rate_is_named_within_a_few_pictures(self):
        """Also with the quick turns of a hand before and after it."""
        hand = made_up_turns()[0]
        for fault in (lambda n: 300 if n % 2 else -300, lambda n: 300, lambda n: (300, -300, 0)[n % 3]):
            for long in (15, 400):
                camera = self.use(Camera(ce.LOG))
                camera.run(6)
                self.clip(camera)
                camera.put(RECORDING_STATE=3)
                camera.follow(hand[:90] + [(fault(n), 0) for n in range(long)] + hand[90:])
                camera.put(RECORDING_STATE=0)
                camera.run(8)
                _, rows = self.rows(camera, 2)
                whys = [row["why"] for row in rows]
                first = whys.index("Bent too far for too long")
                self.assertTrue(92 <= first <= 102, (long, first))  # the third wrong one, or a few later
                last = len(whys) - whys[::-1].index("Bent too far for too long")
                self.assertGreater(last, 90 + long + 25, "not at the first good one")
                self.assertEqual({row["why"] for row in rows[last:]}, {""}, "and ours is back")
                self.assertEqual({row["shown"] for row in rows[-20:]}, {"ours"})

    def test_the_log_names_the_movie_mode_of_the_clip_when_rec_changes_it(self):
        """The worker has not looked since: its next look is after the first picture. The size is the real one of that mode, not the larger one of the corner check."""
        for mode, size in ((15, "5736 x 3024 of 8192 x 4320"), (31, "5734 x 3022 of 8192 x 4320"), (9, "5734 x 3022 of 8192 x 4320"),
                           (21, "6552 x 3454 of 8192 x 4320"), (5, "0 x 0 of 0 x 0")):
            camera = Camera(ce.LOG)
            camera.movie_modes()
            camera.put(DRIVE_MODE=9)
            self.use(camera).run(6)
            camera.put(DRIVE_MODE=mode, RECORDING_STATE=3)
            camera.picture(side=6.0)
            camera.run(3, side=6.0)
            camera.put(RECORDING_STATE=0)
            camera.run(6)
            head, _ = self.rows(camera, 1)
            self.assertTrue(head[5].startswith(f"# at the begin: movie mode {mode} (before it {9 if mode != 9 else 0}), "), head[5])
            self.assertIn(f", shown {size} points", head[5])

    def test_canon_changes_recorder_mode_and_rate_one_after_the_other(self):
        """As Canon's own log shows a REC that changes the movie mode: the recorder first, 30 ms later the mode, and then the sensor stops for some
        pictures. Canon's time between two pictures is wrong from there until the second picture. Whatever of it a look of the worker meets, ours goes on.
        The other order, mode first and the recorder up to 0.3 s later, was never seen, but nothing may hang on that."""
        for rec_at in (0, 100, 300):        # ms
            for stop in (70, 200):          # ms without a picture
                for look in range(5):       # ticks from the last look of the worker to the change
                    camera = Camera(ce.LOG)
                    camera.movie_modes()
                    camera.put(DRIVE_MODE=9)
                    self.use(camera).run(6)
                    self.clip(camera)       # the first one is Canon's
                    camera.run(8, side=6.0)
                    camera.run(0.02 * look, side=6.0)
                    before = len(camera.pictures)
                    self.rec(camera, rec_at, stop)
                    camera.run(3, side=6.0)
                    where = (rec_at, stop, look)
                    self.assertEqual(ours(camera, len(camera.pictures) - before), len(camera.pictures) - before, where)
                    camera.put(RECORDING_STATE=0)
                    camera.run(6)
                    head, rows = self.rows(camera, 2)
                    self.assertEqual({row["why"] for row in rows}, {""}, where)
                    self.assertTrue(head[5].startswith("# at the begin: movie mode 15 (before it 9), "), head[5])
                    self.assertRegex(head[6], r": accepted after looks [0-5][.,]")

    def test_the_log_says_why_ours_began_anew(self):
        """A clip that comes at another rate than its standby, and one that comes in good order."""
        for rate, why, state in ((41_708, "picture rate", "refused after looks 5"), (host.PERIOD, "movie mode", "accepted after looks [0-5]")):  # the second one: only the start of the camera itself
            camera = Camera(ce.LOG)
            camera.movie_modes()
            camera.put(DRIVE_MODE=9)
            self.use(camera).run(12)
            self.rec(camera, 0, 70, rate)
            camera.run(3, side=6.0)
            camera.put(RECORDING_STATE=0)
            camera.run(6)
            head, _ = self.rows(camera, 1)
            self.assertRegex(head[6], rf": {state}, wrong us from picture to picture meanwhile (9000|70000|41708)\. .* because of:( lens)? {why}$")

    def test_a_change_is_said_only_for_the_clip_that_made_it(self):
        """The first clip changes the movie mode, the later ones do not. Between them the camera changes back, once long after the clip, and the user changes the mode."""
        camera = Camera(ce.LOG)
        camera.movie_modes()
        camera.put(DRIVE_MODE=9)
        self.use(camera).run(12)
        self.rec(camera, 0, 70)
        camera.run(3, side=6.0)
        camera.put(RECORDING_STATE=0)
        camera.run(1.5)
        camera.put(DRIVE_MODE=9)    # too late for REC: refused, but by no clip
        camera.run(8)
        self.clip(camera)
        camera.put(DRIVE_MODE=15)   # the menu
        camera.run(8)
        self.clip(camera)
        self.assertRegex(self.rows(camera, 1)[0][6], r"^# change of the movie mode by this REC: accepted after looks \d, wrong us")
        for number in (2, 3):
            line = self.rows(camera, number)[0][6]
            self.assertNotIn("meanwhile", line)
            self.assertRegex(line, r"^# change of the movie mode by this REC: none\. .* before the clip \d+ because of: no recording$")

    def test_a_rec_that_ends_before_its_first_picture_leaves_nothing_to_the_next_clip(self):
        camera = Camera(ce.LOG)
        camera.movie_modes()
        camera.put(DRIVE_MODE=9)
        self.use(camera).run(12)
        camera.put(RECORDING_STATE=1, DRIVE_MODE=15)
        camera.run(0.5)
        camera.put(RECORDING_STATE=0)
        camera.run(8)
        self.clip(camera)
        self.assertRegex(self.rows(camera, 1)[0][6], r"^# change of the movie mode by this REC: none\.")

    def test_the_change_at_the_end_of_a_clip_is_not_the_one_of_its_begin(self):
        """The camera changes back while the recorder still ends the file. And a change in the last moment is not decided yet."""
        for back, says in ((True, "accepted after looks [0-5], "), (False, "waiting after looks [12], wrong us from picture to picture meanwhile 41708")):
            camera = Camera(ce.LOG)
            camera.movie_modes()
            camera.put(DRIVE_MODE=9)
            self.use(camera).run(12)
            if back:
                self.rec(camera, 0, 70)
                camera.run(3)
                camera.put(DRIVE_MODE=9, RECORDING_STATE=5)
            else:
                camera.put(RECORDING_STATE=3)
                camera.run(3)
                camera.put(DRIVE_MODE=15, DIGITAL_IS_PERIOD=41_708)
            camera.run(0.2)
            camera.put(RECORDING_STATE=0)
            camera.run(6)
            self.assertRegex(self.rows(camera, 1)[0][6], rf": {says}")

    def test_an_old_break_is_before_the_clip(self):
        """The clock has 32 bits and no sign. 36 minutes, exactly half of its way, and 67 minutes."""
        def film(wait):
            camera = self.use(Camera(ce.LOG))
            camera.run(6)
            camera.wait(wait)
            camera.run(1)
            self.clip(camera)
            began = (host.C.c_uint32 * 9).in_dll(camera.lib, "ce_clip")[8]
            broke_at = (host.C.c_uint32 * 6).in_dll(camera.lib, "ce_change")[5]
            return self.rows(camera, 1)[0][6], (began - broke_at) & 0xFFFFFFFF

        _, passed = film(2000)
        half = 2000 + (2**31 - passed) / 1e6
        for wait in (2200, half, 4000):
            line, passed = film(wait)
            if wait == half:
                self.assertEqual(passed, 2**31)
            self.assertIn(f"began anew ms before the clip {passed // 1000} because of", line)

    @staticmethod
    def rec(camera, rec_at, stop, rate=host.PERIOD):
        """REC with a change of the movie mode at 40 ms: the recorder works from "rec_at" ms on, and writes pictures 0.25 s after both."""
        changes = {rec_at: {"RECORDING_STATE": 1}, 40: {"DRIVE_MODE": 15, "DIGITAL_IS_PERIOD": 9_000}, 40 + stop: {"DIGITAL_IS_PERIOD": 1000 * stop},
                   40 + stop + 40: {"DIGITAL_IS_PERIOD": rate}, max(rec_at, 40 + stop) + 260: {"RECORDING_STATE": 3}}
        for ms in range(0, max(changes) + 20, 20):
            camera.put(**changes.get(ms, changes.get(ms + 10, {})))
            if ms == 40:
                camera.next = max(camera.next, camera.time + 1000 * stop)
            camera.run(0.02, side=6.0)

    def test_the_log_says_which_movie_mode_was_there_in_standby(self):
        camera = Camera(ce.LOG)
        camera.movie_modes()
        camera.put(DRIVE_MODE=9)
        self.use(camera).run(6)
        camera.put(DRIVE_MODE=15)
        self.clip(camera)
        head, rows = self.rows(camera, 1)
        self.assertTrue(head[5].startswith("# at the begin: movie mode 15 (before it 9), "), head[5])
        self.assertEqual({row["why"] for row in rows}, {""})

    def test_no_log_and_no_line_without_enhanced(self):
        camera = self.use(Camera(ce.LOG, DIGITAL_IS=3))
        camera.run(6)
        self.assertEqual(self.clip(camera), 0)
        self.assertEqual((camera.files, camera.shown), ({}, []))

    def test_the_log_waits_for_a_card_and_the_next_clip_does_not_disturb_it(self):
        camera = self.use(Camera(ce.LOG))
        camera.run(6)
        camera.number("there").value = 0
        self.clip(camera)
        self.assertEqual(camera.line(), "Log waits: no SD card")
        self.assertEqual(self.clip(camera, turn=-6.0), 0)
        self.assertIn("No log, clip 2", camera.shown)
        camera.number("there").value = 1
        camera.run(6)
        head, rows = self.rows(camera, 1)
        self.assertGreater(float(rows[20]["turn_side"]), 5)
        self.assertEqual(camera.shown[-1], "Next clip: Calm Edges on")

    def test_a_card_that_is_taken_out(self):
        camera = self.use(Camera(ce.LOG))
        camera.run(6)
        self.clip(camera, wait=0.14)
        self.assertTrue(camera.files["B:/CEDGE001.CSV"])
        camera.number("there").value = 0
        camera.run(1)
        self.assertEqual((camera.shown[-1], camera.number("closed").value), ("Log not saved: SD card taken out, clip 1", 1))
        camera.run(6)
        self.assertEqual(camera.shown[-1], "Next clip: Canon, Calm Edges off")

    def test_no_name_is_taken_twice_and_nothing_is_written_while_the_camera_works(self):
        camera = self.use(Camera(ce.LOG))
        camera.files = {f"B:/CEDGE{n:03}.CSV": b"old" for n in range(1, 21)}
        camera.run(6)
        camera.number("busy").value = 1
        self.clip(camera)
        self.assertEqual((camera.opened, camera.line()), ([], "Saving log, leave camera on"))
        camera.number("busy").value = 0
        camera.run(3)
        self.assertEqual(camera.shown[-1], "Log saved: CEDGE021.CSV, clip 1")
        self.assertEqual({camera.files[f"B:/CEDGE{n:03}.CSV"] for n in range(1, 21)}, {b"old"})
        camera = self.use(Camera(ce.LOG))
        camera.files = {f"B:/CEDGE{n:03}.CSV": b"" for n in range(1, 1000)}
        camera.run(6)
        self.clip(camera, wait=8)
        self.assertIn("Log not saved: 999 logs on card, clip 1", camera.shown)

    def test_a_long_clip(self):
        camera = self.use(Camera(ce.LOG))
        camera.run(6)
        self.clip(camera, seconds=60, wait=4)
        head, rows = self.rows(camera, 1)
        self.assertEqual(len(rows), 1560)
        self.assertRegex(head[7], r"without room at the end 2\d\d")

    def test_a_clip_that_begins_during_any_call_to_the_card(self):
        """No later call while it runs (the camera counts that as wrong), and the clip before is whole in the end, in a new file if need be."""
        for call in (host.MOUNT, host.OPENS, host.MAP, host.WRITES, host.CLOSE, host.FLUSH):
            for before in (0, 1):  # at the first look at the card, or in the middle of the file
                if before and call == host.OPENS:
                    continue
                camera = self.use(Camera(ce.LOG))
                camera.run(6)
                self.clip(camera, wait=0.08 if before else 0)
                camera.number("at").value = call
                camera.run(1)
                self.assertEqual(camera.number("at").value, 0, call)
                calls, files = camera.number("card_calls").value, dict(camera.files)
                camera.run(3, side=-6.0)
                self.assertEqual((camera.number("card_calls").value, camera.files), (calls, files), call)
                camera.put(RECORDING_STATE=0)
                camera.run(8)
                self.assertIn("No log, clip 2", camera.shown)
                self.assertRegex(camera.shown[-2], r"^Log saved: CEDGE00[12]\.CSV, clip 1$")
                _, rows = self.rows(camera, camera.number_of_the_last_log())
                self.assertGreater(float(rows[20]["turn_side"]), 5)
                self.assertEqual((camera.number("open_files").value, camera.number("maps").value), (0, 0))

    def test_an_open_file_is_given_up_when_nobody_could_look_at_the_card(self):
        camera = self.use(Camera(ce.LOG))
        camera.run(6)
        self.clip(camera, wait=0.14)
        first = camera.files["B:/CEDGE001.CSV"]
        self.assertTrue(first)
        camera.put(RECORDING_STATE=3)
        camera.run(2)
        camera.files.clear()  # another card, which stands there as good as the one before
        camera.put(RECORDING_STATE=0)
        camera.run(8)
        self.assertEqual(list(camera.files), ["B:/CEDGE002.CSV"])
        self.assertGreater(len(self.rows(camera, 2)[1]), 80)
        self.assertEqual(camera.number("open_files").value, 0)

    def test_when_the_worker_itself_was_held_up_the_file_is_given_up_too(self):
        """It has not counted the time, but the clock has."""
        for seconds, files in ((0.4, 1), (2, 2)):
            camera = self.use(Camera(ce.LOG))
            camera.run(6)
            self.clip(camera, wait=0.14)
            self.assertTrue(camera.files["B:/CEDGE001.CSV"])
            camera.wait(seconds)
            camera.run(6)
            self.assertEqual(len(camera.files), files, seconds)
            self.assertGreater(len(self.rows(camera, files)[1]), 80)
            self.assertEqual(camera.number("open_files").value, 0)

    def test_held_up_between_the_write_and_its_end_the_file_is_given_up_too(self):
        """The card may have been exchanged while the memory was given back."""
        for seconds, files in ((0.3, 1), (2, 2)):
            camera = self.use(Camera(ce.LOG))
            camera.run(6)
            self.clip(camera, wait=0.1)
            camera.number("held").value = int(seconds * 1e6)
            camera.number("at").value = host.UNMAP
            camera.run(6)
            self.assertEqual((camera.number("at").value, len(camera.files)), (0, files), seconds)
            self.assertGreater(len(self.rows(camera, files)[1]), 80)
            self.assertEqual((camera.number("open_files").value, camera.number("maps").value), (0, 0))

    def test_a_worker_that_is_always_late_ends_with_a_word(self):
        camera = self.use(Camera(ce.LOG))
        camera.run(6)
        self.clip(camera, wait=0)
        for _ in range(60):
            camera.wait(1)
            camera.run(0.02)
        camera.run(1)
        self.assertIn("Log not saved: SD card error, clip 1", camera.shown)
        self.assertEqual((len(camera.files), camera.number("open_files").value), (4, 0))
        self.clip(camera)
        self.assertIn("Log saved: CEDGE005.CSV, clip 2", camera.shown)

    def test_a_slow_card_is_no_other_card(self):
        camera = self.use(Camera(ce.LOG))
        write = camera.write

        def slow(file, data, count):
            camera.wait(0.8)
            camera.number("clock").value = camera.time
            return write(file, data, count)

        camera._write = host.WRITE(slow)
        camera.lib.host_card(host.C.cast(camera._open, host.C.c_void_p), host.C.cast(camera._write, host.C.c_void_p))
        camera.run(6)
        self.clip(camera, wait=20)
        self.assertEqual((list(camera.files), camera.shown[-2]), (["B:/CEDGE001.CSV"], "Log saved: CEDGE001.CSV, clip 1"))

    def test_a_card_that_refuses_the_end_of_the_file(self):
        for call in (host.CLOSE, host.FLUSH):
            camera = self.use(Camera(ce.LOG))
            camera.run(6)
            camera.number("refused").value = call
            self.clip(camera)
            self.assertEqual(camera.shown[-2:], ["Log not saved: SD card error, clip 1", "Next clip: Canon, Calm Edges off"])
            self.assertEqual(camera.number("open_files").value, 0)

    def test_a_second_clip_at_once(self):
        """The camera may hardly stand still between two clips, and a picture need not come in between."""
        for gap in (0, 1, 2):
            camera = self.use(Camera(ce.LOG))
            camera.run(6)
            camera.put(RECORDING_STATE=3)
            camera.run(3, side=6.0)
            camera.put(RECORDING_STATE=0)
            for _ in range(gap):
                camera.tick()
            if not gap:
                camera.picture()
            camera.put(RECORDING_STATE=3)
            camera.run(3, side=-6.0)
            self.assertIn("No log, clip 2", camera.shown)
            self.assertEqual(camera.opened, [])
            camera.put(RECORDING_STATE=0)
            camera.run(6)
            self.assertIn("Log saved: CEDGE001.CSV, clip 1", camera.shown)
            head, rows = self.rows(camera, 1)
            self.assertTrue(head[2].startswith("# clip 1 since"))
            self.assertGreater(min(float(row["turn_side"]) for row in rows[5:]), 0, "a picture of the second clip")
            self.clip(camera)
            self.assertIn("Log saved: CEDGE002.CSV, clip 3", camera.shown)

    def test_a_short_clip_and_the_next_one_at_once_are_both_named(self):
        camera = self.use(Camera(ce.LOG))
        camera.run(6)
        self.clip(camera, seconds=0.5, wait=0.02)
        self.clip(camera, seconds=12)
        self.assertEqual([line for line in camera.shown if line.startswith("No log")], ["No log, too short, clip 1", "No log, clip 2"])

    def test_several_clips_without_a_log_are_all_counted(self):
        camera = self.use(Camera(ce.LOG))
        camera.run(6)
        camera.number("there").value = 0
        self.clip(camera, wait=0.2)
        for _ in range(3):
            self.clip(camera, seconds=0.4, wait=0.2)
        camera.run(12)
        self.assertEqual([line for line in camera.shown if line.startswith("No log")], ["No log, clip 2", "No log for 2 clips, the last is clip 4"])
        self.assertLessEqual(len("No log for 99 clips, the last is clip 9999"), 43)

    def test_count_and_number_of_missed_clips_are_one_word(self):
        """The worker may look at any moment, so the hook gives both at once, and the worker takes both at once. The count may begin anew."""
        hook, log = ((host.SRC / f"calm_edges_{name}.c").read_text() for name in ("hook", "log"))
        self.assertEqual((len(re.findall(r"ce_clip\.missed = ", hook)), len(re.findall(r"ce_clip\.missed\b", log))), (1, 1))
        camera = self.use(Camera(ce.LOG))
        words, missed = camera.clip_word("missed")
        words[missed] = 0xFFFF0000
        camera.run(12)  # as if 65535 had been said
        camera.shown.clear()
        camera.number("there").value = 0
        self.clip(camera, wait=0.2)
        for _ in range(3):
            self.clip(camera, seconds=0.4, wait=0.2)
        camera.run(12)
        self.assertEqual([line for line in camera.shown if line.startswith("No log")], ["No log, clip 2", "No log for 2 clips, the last is clip 4"])

    def test_a_recording_without_a_picture_at_the_hook(self):
        camera = self.use(Camera(ce.LOG))
        camera.run(6)
        camera.put(RECORDING_STATE=3)
        for _ in range(60):
            camera.tick()
        camera.put(RECORDING_STATE=0)
        camera.run(6)
        self.assertIn("No log for this clip", camera.shown)

    def test_the_clip_is_the_workers_only_when_the_hook_is_done(self):
        """However long a call of the hook is held up."""
        camera = self.use(Camera(ce.LOG))
        camera.run(6)
        camera.put(RECORDING_STATE=3)
        camera.run(3, side=6.0)
        words, busy = camera.clip_word("busy")
        words[busy] = 1
        camera.put(RECORDING_STATE=0)
        for _ in range(200):
            camera.tick()
        self.assertEqual((camera.opened, words[camera.clip_word("state")[1]]), ([], 2))
        words[busy] = 0
        camera.run(6)
        self.assertIn("Log saved: CEDGE001.CSV, clip 1", camera.shown)

    def test_the_shortest_clip_is_a_time_not_a_number_of_pictures(self):
        for step, seconds, saved in ((1, 0.9, False), (1, 1.0, True), (1, 1.2, True), (4, 1.3, True)):  # 4: only every fourth picture comes
            camera = self.use(Camera(ce.LOG))
            camera.run(6)
            camera.put(RECORDING_STATE=3)
            end = camera.time + int(seconds * 1e6)
            while camera.time < end:
                camera.number("clock").value = camera.time
                camera.picture(side=6.0, step=step)
                for _ in range(round(step * host.PERIOD / host.TICK)):
                    camera.tick()
                camera.time += step * host.PERIOD
            camera.next = camera.time
            camera.put(RECORDING_STATE=0)
            camera.run(6)
            self.assertEqual(bool(camera.files), saved, (step, seconds))

    def test_time_and_stack_are_in_the_log(self):
        camera = self.use(Camera(ce.LOG))
        camera.run(6)
        camera.number("slow").value = 40   # each look at the clock takes so long: a slow moment before the clip
        camera.picture()
        camera.number("slow").value = 7
        self.clip(camera, seconds=60, wait=4)  # longer than there is room for
        head, _ = self.rows(camera, 1)
        clip, ever = map(int, re.search(r"longest calculation in us (\d+), since the start of the camera (\d+)", head[7]).groups())
        self.assertGreaterEqual(clip, 7)
        self.assertGreater(ever, clip)
        self.assertEqual(head[8], f"# stack of Canon's task in bytes 1024, free when it calls us {host.STACK_FREE}, never used by anybody {host.STACK_NEVER}")

    def test_the_log_counts_long_calculations_and_knows_the_rate_of_the_clip(self):
        """One long one is something else than many. And "in the clip" is the time that was measured in it."""
        for many in (0, 1, 5):
            camera = self.use(Camera(ce.LOG))
            camera.run(6)
            camera.put(RECORDING_STATE=3)
            camera.run(0.5)
            camera.number("slow").value = 150
            camera.follow([(0.0, 0.0)] * many)
            camera.number("slow").value = 0
            camera.run(1)
            camera.put(RECORDING_STATE=0)
            camera.run(6)
            head, _ = self.rows(camera, 1)
            slow, latest = map(int, re.search(r"pictures with more than 200 us (\d+), latest end in us after the angle (\d+)$", head[7]).groups())
            self.assertEqual(slow, many)
            (self.assertGreater if many else self.assertEqual)(latest, 4000)  # the words come 4 ms after the angle
            self.assertAlmostEqual(int(re.search(r"in the clip (\d+)$", head[5]).group(1)), host.PERIOD, delta=60)

    def test_the_time_in_the_clip_goes_by_the_numbers_of_the_pictures(self):
        """Canon may ask twice for the same picture, and leave some out."""
        for again, left_out in ((0, 0), (20, 0), (0, 20), (15, 5)):
            camera = self.use(Camera(ce.LOG))
            camera.run(6)
            camera.put(RECORDING_STATE=3)
            for n in range(60):
                if n < again:
                    camera.picture(step=0)
                if n < left_out:
                    camera.number("clock").value += host.PERIOD
                    camera.next += host.PERIOD
                    camera.frame += 1
                camera.follow([(0.0, 0.0)])
            camera.put(RECORDING_STATE=0)
            camera.run(6)
            head, _ = self.rows(camera, 1)
            self.assertAlmostEqual(int(re.search(r"in the clip (\d+)$", head[5]).group(1)), host.PERIOD, delta=700, msg=(again, left_out))

    def test_the_log_tells_sleep_from_a_new_start(self):
        """After sleep the number of the clip goes on and the sensors have slept. After a new start all of it begins at 1 and 0."""
        camera = self.use(Camera(ce.LOG))
        camera.run(6)
        self.clip(camera)
        camera.put(MOTION_ASLEEP=1)
        camera.run(3)
        camera.wait(40)
        camera.run(2)
        camera.put(MOTION_ASLEEP=0)
        camera.run(8)
        self.clip(camera)
        line = r"^# start of Calm Edges in s before the clip (\d+), since then the motion sensors slept times "
        first, second = (self.rows(camera, number)[0] for number in (1, 2))
        self.assertRegex(first[9], line + "0$")
        found = re.search(line + r"1, the last time for s (\d+) until s before the clip (\d+)$", second[9])
        self.assertTrue(found, second[9])
        start, slept, awake = map(int, found.groups())
        self.assertTrue(43 <= slept <= 46 and awake == 8 and 65 <= start <= 72, (start, slept, awake))
        self.assertTrue(second[2].startswith("# clip 2 since"))

    def test_sleep_during_a_clip_is_not_the_one_before_it(self):
        camera = self.use(Camera(ce.LOG))
        camera.run(6)
        camera.put(RECORDING_STATE=3)
        camera.run(3)
        camera.put(MOTION_ASLEEP=1)
        camera.run(1)
        camera.put(MOTION_ASLEEP=0)
        camera.run(3)
        camera.put(RECORDING_STATE=0)
        camera.run(6)
        self.assertRegex(self.rows(camera, 1)[0][9], r"before the clip \d, since then the motion sensors slept times 0$")

    def test_the_lens_position_is_read_once(self):
        text = (host.SRC / "calm_edges_hook.c").read_text()
        self.assertEqual(text.count("CE_READ(CANON_LENS_POSITION)"), 1)
        camera = self.use(Camera(ce.LOG))
        camera.run(6)
        camera.put(LENS_POSITION=(300 << 16 | 500))
        self.clip(camera)
        _, rows = self.rows(camera, 1)
        self.assertGreater(float(rows[5]["lens_side"]), float(rows[5]["lens_up"]))

    def test_the_file_holds_only_what_is_on_the_list(self):
        """People send this file in public. A new column or line needs a new entry here, after a look whether it says anything about a person."""
        camera = self.use(Camera(ce.LOG, {**MEASURED, "name": b"RF35mm F1.8 MACRO IS STM"}))
        camera.block(0x50, 3 << 16 | 3)       # factory adjustment
        camera.block(0x240, 137 << 16 | 91)   # zero point that this one camera has learned
        camera.run(6)
        self.clip(camera, turn=6.0)
        head, rows = self.rows(camera, 1)
        self.assertEqual(list(rows[0]), [
            "picture", "time_ms", "focal_mm", "turn_side", "turn_up", "turn_mark", "angle_side", "angle_up", "share_side", "share_up",
            "lens_side", "lens_up", "canon_side", "canon_up", "ours_side", "ours_up", "shown", "choice", "lens_model", "strength", "why"])
        for row in rows:
            for name, value in row.items():
                known = {"shown": r"ours|canon", "choice": r"on|off", "why": r"[A-Za-z ]*"}.get(name, r"-?\d*\.?\d*")
                self.assertRegex(value, rf"^({known})$")
        number = r"-?\d+(\.\d+)?"
        for line, form in zip(head, (
            r"# Calm Edges test log, format 6\. Movement and bending of each picture, nothing about you or your camera",
            r"# version \S+, EOS R5 firmware 2\.2\.1",
            rf"# clip {number} since the start of the camera, at the begin: Calm Edges (ON|OFF), Digital IS Enhanced, turn from (the turning rate|Canon's angle)",
            rf"# at the begin: lens model {number}, {number} mm, Lens (IS with body IS|IS on its own|without IS), its stabilizer: (on|off|none)",
            rf"# at the begin: strength {number} \((measured|calculated, not measured)\), our limit side {number} up {number}, Canon's limit side {number} up {number} counts",
            rf"# at the begin: movie mode {number} \(before it {number}\), movie cropping (on|off), shown {number} x {number} of {number} x {number} points, "
            rf"us from picture to picture {number}, in the clip {number}",
            rf"# change of the movie mode by this REC: (none|(accepted|refused|waiting) after looks {number}(, wrong us from picture to picture meanwhile {number})?)\. Calm Edges "
            rf"(never began anew|began anew ms (before the clip|after the begin of the clip) {number} because of:( lens| movie mode| no recording| picture rate| a reason that lasted)+)",
            rf"# pictures {number}, without room at the end {number}, longest calculation in us {number}, since the start of the camera {number}, "
            rf"pictures with more than 200 us {number}, latest end in us after the angle {number}",
            rf"# stack of Canon's task in bytes {number}, free when it calls us {number}, never used by anybody {number}",
            rf"# start of Calm Edges in s before the clip {number}, since then the motion sensors slept times (0|{number}, the last time for s {number} until s before the clip {number})",
            r"# side: .*", r"# share: .*", r"# choice: .*"), strict=True):
            self.assertRegex(line, f"^{form}$")
        text = "\n".join(head)
        self.assertNotIn("RF35", text)
        self.assertNotRegex(text, r"\b(137|91)\b")


# Every place in Canon's memory that is written, by the first word of its address
WRITES = {
    "calm_edges_choice.c": {"at"},  # our text, in the place of one that Canon has deleted
    "calm_edges_list.c": {"ce_own.record", "CANON_LIST_PLACE", "LINE", "LIST_COUNT"},
    "calm_edges_quick.c": {"at", "VALUE", "PAGE", "COUNT", "LAYOUT", "symbol", "CANON_QUICK_NAME_SHOWN", "CANON_QUICK_ENTRY_SHOWN",
                           "CANON_OVERVIEW_ENTRY_SHOWN", "CANON_SIGN_23_SHOWN", "CANON_SIGN_56_SHOWN", "CANON_SIGN_57_SHOWN", "CANON_SIGN_DIALOG_SHOWN"},
    "calm_edges_dials.c": {"answer"},  # what Canon asks its own function for: the picture of a value
    "calm_edges_overview.c": {"ce_own.values", "list", "CANON_SUBMENU_LIST", "LIST_COUNT", "SECOND_TAP", "MARKED"},
    "calm_edges_symbol.c": {"at", "to", "symbol", "table", "ce_own.table", "CANON_IMAGES_GETTER"},
}
# A cast from a number to an address, and then something is stored there
STORE = r"uintptr_t\)(?:[^;=!<>\n]|<<|>>)*[)\]\w]\s*(?:[-+|&^]|<<|>>)?=(?!=)"


class SourceTests(unittest.TestCase):
    def test_the_sources_write_only_known_words_of_canon(self):
        """And they name no function that could move or set anything. What the words of the choice get, test_calm_edges_choice.py sees in each test."""
        stores = []
        for path in ce.INPUTS:
            text = path.read_text(encoding="utf-8")
            for write in re.findall(r"ce_screen_api\.write\((\w+)", text):
                self.assertEqual(write, "CANON_DIALOG_TABLE")
            if path.suffix in (".c", ".h"):
                stores += [path.name] * len(re.findall(STORE, text))
            if path.suffix == ".c":
                self.assertEqual(set(re.findall(r"CE_WRITE\((\w+(?:\.\w+)?)", text)) - {"at"}, WRITES.get(path.name, set()) - {"at"}, path.name)
        self.assertEqual(sorted(stores), ["calm_edges_choice_canon.h", "calm_edges_screen.c"], "CE_WRITE itself, and the one of the line on the screen")

    def test_a_store_to_an_address_is_found(self):
        for text in ("*(volatile uint32_t *)(uintptr_t)(CANON_LENS_SWITCH + 4u) = 1u;", "*(volatile uint32_t *)(uintptr_t)CANON_LENS_SWITCH = 1u;",
                     "((volatile uint32_t *)(uintptr_t)CANON_LENS_SWITCH)[i << 1] |= 1u;", "*(volatile uint16_t *)(uintptr_t)at |= 1u;"):
            self.assertRegex(text, STORE)
        for text in ("x = *(volatile uint32_t *)(uintptr_t)at;", "if (*(volatile uint32_t *)(uintptr_t)(at) == 1u)", "a = (uint32_t)(uintptr_t)b;"):
            self.assertNotRegex(text, STORE)


if __name__ == "__main__":
    unittest.main()
