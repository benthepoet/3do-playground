"""Tests that scenarios.py fails when it should. Run by `make test`.

A stand-in for oprun writes whatever log and pictures a test asks for, so no
emulator is needed.
"""
import contextlib
import io
import json
import os
import struct
import tempfile
import unittest
import zlib
from pathlib import Path

import scenarios
from shot2png import HEADER, SIGNATURE, H, W, chunk, read_png, write_png

FAKE_OPRUN = """#!/usr/bin/env python3
import json, sys
plan = json.load(open("plan.json"))
args = sys.argv[1:]
json.dump(args, open("args.json", "w"))
for option, value in zip(args[::2], args[1::2]):
    if option == "--log":
        open(value, "w").write(plan["log"])
    if option == "--shot":
        path = value.split(":", 1)[1]
        label = path.split("/")[-1].split(".")[0]
        if label in plan["shots"]:
            colour, size = plan["shots"][label]
            open(path, "wb").write(colour.to_bytes(2, "big") * size)
sys.exit(plan["exit"])
"""
RED, BLUE = 31 << 10, 31


class ScenariosTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.addCleanup(os.chdir, os.getcwd())
        os.chdir(temp.name)
        os.environ.setdefault("OPERA_CORE", "none")
        scenarios.SCENARIOS.mkdir(parents=True)
        oprun = Path(scenarios.OPRUN)
        oprun.parent.mkdir(parents=True)
        oprun.write_text(FAKE_OPRUN)
        oprun.chmod(0o755)
        self.scenario("one", "shot 5 a\nexpect game: ready\n")
        self.plan()

    def scenario(self, name, text):
        (scenarios.SCENARIOS / f"{name}.txt").write_text(text)

    def plan(self, log="noise\ngame: ready\n", code=0, **shots):
        shots = {k: v if isinstance(v, tuple) else (v, W * H)
                 for k, v in (shots or {"a": RED}).items()}
        Path("plan.json").write_text(
            json.dumps({"log": log, "exit": code, "shots": shots}))

    def run_it(self, *args):
        """Returns (passed, everything printed)."""
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            with self.assertRaises(SystemExit) as done:
                scenarios.main([*args, "game.iso"])
        code = done.exception.code
        text = out.getvalue() + (code if isinstance(code, str) else "")
        return not code, text

    def approve(self):
        passed, text = self.run_it("--approve")
        self.assertTrue(passed, text)

    def check_fails(self, message, *args):
        passed, text = self.run_it(*args)
        self.assertFalse(passed, text)
        self.assertIn(message, text)

    def test_passes_when_nothing_changed(self):
        self.approve()
        passed, text = self.run_it()
        self.assertTrue(passed, text)

    def test_picture_not_approved(self):
        self.check_fails("does not exist")

    def test_picture_differs(self):
        self.approve()
        self.plan(a=BLUE)
        self.check_fails(f"a: {W * H} pixels differ, in x 0 to 319, y 0 to 239")
        diff = read_png(scenarios.OUT / "one.a.diff.png")
        self.assertEqual(diff, b"\xff" * (W * H * 3))

    def test_every_shot_of_every_scenario_counts(self):
        for name in ("one", "two"):
            self.scenario(name, "shot 5 a\nshot 6 b\nexpect game: ready\n")
        self.plan(a=RED, b=RED)
        self.approve()
        for name in ("one", "two"):
            for label in ("a", "b"):
                with self.subTest(name=name, label=label):
                    path = scenarios.SCENARIOS / f"{name}.{label}.png"
                    good = path.read_bytes()
                    write_png(path, bytes(W * H * 3))
                    self.check_fails(f"{name}: FAILED\n  {label}: ")
                    path.write_bytes(good)

    def test_old_results_are_not_reused(self):
        self.approve()
        passed, text = self.run_it()
        self.assertTrue(passed, text)
        self.plan(other=RED)  # this run takes no picture "a"
        self.check_fails("no picture was taken for a")
        self.assertFalse((scenarios.OUT / "one.a.png").exists())

    def test_what_oprun_is_told(self):
        self.scenario("one", "press 7:3:a,left\npress 90:20:b\nshot 50 a\n")
        self.plan(log="")
        self.approve()
        args = json.loads(Path("args.json").read_text())
        pairs = list(zip(args[::2], args[1::2]))
        self.assertEqual([v for k, v in pairs if k == "--press"],
                         ["7:3:a,left", "90:20:b"])
        self.assertEqual([v.split(":")[0] for k, v in pairs if k == "--shot"],
                         ["50"])
        self.assertIn(("--frames", "170"), pairs)  # 90 + 20 + 60
        self.assertIn(("--iso", "game.iso"), pairs)
        self.assertIn(("--wall-timeout", scenarios.WALL_LIMIT), pairs)

    def test_one_pixel_differs(self):
        self.approve()
        path = scenarios.SCENARIOS / "one.a.png"
        rgb = bytearray(read_png(path))
        rgb[(7 * W + 3) * 3] ^= 8
        write_png(path, bytes(rgb))
        self.check_fails("a: 1 pixels differ, in x 3 to 3, y 7 to 7")

    def test_log_lines(self):
        self.approve()
        for log in ("",                             # missing
                    "game: ready\ngame: ready\n",   # repeated
                    "game: ready 2\n",              # longer
                    "game: pos 1\ngame: ready\n",   # extra
                    "game: FAILED x\n"):
            with self.subTest(log=log):
                self.plan(log=log)
                self.check_fails("not the expected ones")

    def test_log_order(self):
        self.scenario("one", "expect game: a\nexpect game: b\n")
        self.plan(log="game: b\ngame: a\n")
        self.check_fails("not the expected ones")

    def test_oprun_fails(self):
        self.approve()
        self.plan(code=4)
        self.check_fails("oprun exited with 4")

    def test_picture_missing_or_wrong_size(self):
        self.approve()
        self.plan(other=RED)
        self.check_fails("no picture was taken for a")
        self.plan(a=(RED, 10))
        self.check_fails("20 bytes, expected")

    def test_approve_refuses_a_failing_scenario(self):
        self.plan(log="")
        self.check_fails("not the expected ones", "--approve")
        self.assertFalse((scenarios.SCENARIOS / "one.a.png").exists())

    def test_unused_picture(self):
        self.approve()
        (scenarios.SCENARIOS / "one.old.png").write_bytes(b"")
        self.check_fails("one.old.png")

    def test_similar_names_do_not_share_a_picture(self):
        self.scenario("one", "shot 5 a-b\n")
        self.scenario("one-a", "shot 5 b\n")
        self.plan(log="", **{"a-b": RED, "b": BLUE})
        self.approve()
        self.assertNotEqual(read_png(scenarios.SCENARIOS / "one.a-b.png"),
                            read_png(scenarios.SCENARIOS / "one-a.b.png"))

    def test_bad_scenarios(self):
        for text in ("pres 1:1:a", "press 1:a", "shot 5", "shot 5 a.b",
                     "shot 5 a\nshot 6 a", "expect ready"):
            with self.subTest(text=text):
                self.scenario("one", text)
                self.check_fails("cannot read this line")
        self.scenario("one", "press 1:1:a\n")
        self.check_fails("checks nothing")
        self.scenario("one", "shot 5 a\n")
        self.scenario("a.b", "shot 5 a\n")
        self.check_fails("in the name")

    def test_unknown_scenario(self):
        self.check_fails("no scenario nope", "--only", "nope")

    def test_foreign_png_is_refused(self):
        self.approve()
        path = scenarios.SCENARIOS / "one.a.png"
        good = path.read_bytes()
        wider = good[:16] + struct.pack(">I", 640) + good[20:]
        rows = bytes((1 + W * 3) * H)
        filtered = b"\1" + rows[1:]
        bodies = [SIGNATURE + HEADER + chunk(b"IDAT", zlib.compress(r))
                  for r in (rows[:-1], filtered)]
        for data in (b"", b"GIF89a", wider, good[:60], *bodies):
            with self.subTest(size=len(data)):
                path.write_bytes(data)
                self.check_fails("not written by this tool")


if __name__ == "__main__":
    unittest.main()
