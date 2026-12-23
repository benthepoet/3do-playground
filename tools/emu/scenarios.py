"""Play scenarios on the disc in headless Opera, and compare the screens with
approved pictures, pixel for pixel. Runs in the container:

  make smoke                    check every scenario
  make smoke SCENARIO=NAME      check one
  make approve [SCENARIO=NAME]  save the pictures as the approved ones

A scenario is tests/scenarios/NAME.txt, one instruction a line:

  press FRAME:LENGTH:BUTTONS    hold buttons, such as 1100:30:right or 900:5:a,b
  shot FRAME LABEL              compare the screen with NAME.LABEL.png
  expect game: TEXT             the game logs this line (kprintf)
  # comment

The expect lines must be all the "game: " lines that the game logs, in order:
an extra or repeated line fails too.

Frames count from power-on, 60 a second. The menu is running by frame 300.
A run ends one second after the last press or shot. Runs repeat exactly,
because the emulator's random seed is fixed and it doesn't read the real time.

Each run leaves its log and pictures in build/smoke/. When a picture differs,
NAME.LABEL.diff.png shows the changed pixels in white.
"""
import argparse
import difflib
import os
import re
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from shot2png import W, read_png, read_shot, write_png

SCENARIOS = Path("tests/scenarios")
OUT = Path("build/smoke")
OPRUN = "build/tools/oprun"
PREFIX = "game: "  # LOG in src/platform/log.h
WALL_LIMIT = "300"  # seconds of real time for a run, in case the game hangs


class Scenario:
    def __init__(self, path):
        self.name = path.stem
        # No dots: they separate the parts of a picture's file name, so two
        # shots can never share a file.
        if not re.fullmatch(r"[a-z0-9-]+", self.name):
            sys.exit(f"{path}: use only a-z, 0-9 and - in the name")
        self.presses, self.shots, self.expects = [], {}, []
        last = 0
        for number, line in enumerate(path.read_text().splitlines(), 1):
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            word, _, rest = line.partition(" ")
            rest = rest.strip()
            press = re.fullmatch(r"(\d+):(\d+):[a-z,]+", rest)
            shot = re.fullmatch(r"(\d+)\s+([a-z0-9-]+)", rest)
            if word == "press" and press:
                self.presses.append(rest)
                last = max(last, int(press[1]) + int(press[2]))
            elif word == "shot" and shot and shot[2] not in self.shots:
                self.shots[shot[2]] = int(shot[1])
                last = max(last, int(shot[1]))
            elif word == "expect" and rest.startswith(PREFIX):
                self.expects.append(rest)
            else:
                sys.exit(f"{path}:{number}: cannot read this line: {line}")
        if not self.shots and not self.expects:
            sys.exit(f"{path}: checks nothing: add a shot or an expect line")
        self.frames = last + 60

    def approved(self, label):
        return SCENARIOS / f"{self.name}.{label}.png"

    def actual(self, label):
        return OUT / f"{self.name}.{label}.png"

    def play(self, iso):
        """Run it. Returns the problems found, not counting pictures."""
        # A fresh system directory, so that no run sees another's NVRAM.
        work = OUT / "work" / self.name
        (work / "sys").mkdir(parents=True)
        log = OUT / f"{self.name}.log.txt"
        cmd = [OPRUN, "--core", os.environ["OPERA_CORE"],
               "--system", str(work / "sys"), "--iso", iso, "--log", str(log),
               "--frames", str(self.frames), "--wall-timeout", WALL_LIMIT]
        for press in self.presses:
            cmd += ["--press", press]
        for label, frame in self.shots.items():
            cmd += ["--shot", f"{frame}:{work / label}.rgb555"]
        run = subprocess.run(cmd, stdout=subprocess.PIPE,
                             stderr=subprocess.STDOUT, text=True)
        text = log.read_text(errors="replace") if log.exists() else ""
        problems = []
        if run.returncode != 0:
            problems.append(f"oprun exited with {run.returncode}: "
                            + (run.stdout + text)[-500:].strip())
        logged = [line[line.index(PREFIX):].rstrip()
                  for line in text.splitlines() if PREFIX in line]
        if logged != self.expects:
            problems.append("\n    ".join(
                [f"the game's log lines are not the expected ones ({log}):"]
                + [d for d in difflib.ndiff(self.expects, logged)
                   if d[0] != "?"]
                + ["(- expected but not logged, + logged but not expected)"]))
        for label in self.shots:
            shot = work / f"{label}.rgb555"
            if not shot.exists():
                problems.append(f"no picture was taken for {label}")
                continue
            try:
                write_png(self.actual(label), read_shot(shot))
            except ValueError as error:
                problems.append(str(error))
        return problems

    def compare(self, label):
        """Returns a problem, or None when the picture is as approved."""
        actual_path = self.actual(label)
        if not actual_path.exists():
            return None  # play() has reported it
        approved_path = self.approved(label)
        if not approved_path.exists():
            return (f"{approved_path} does not exist. Look at {actual_path}; "
                    "if it is right, run make approve")
        actual = read_png(actual_path)
        try:
            approved = read_png(approved_path)
        except ValueError as error:
            return str(error)
        changed = [i for i in range(len(actual) // 3)
                   if actual[i * 3:i * 3 + 3] != approved[i * 3:i * 3 + 3]]
        if not changed:
            return None
        # The new picture, dimmed, with the changed pixels in white.
        diff = bytearray(c // 4 for c in actual)
        for i in changed:
            diff[i * 3:i * 3 + 3] = b"\xff\xff\xff"
        diff_path = OUT / f"{self.name}.{label}.diff.png"
        write_png(diff_path, bytes(diff))
        xs = [i % W for i in changed]
        return (f"{label}: {len(changed)} pixels differ, in x {min(xs)} to "
                f"{max(xs)}, y {changed[0] // W} to {changed[-1] // W}.\n"
                f"    approved {approved_path}\n    now      {actual_path}\n"
                f"    changes  {diff_path}")


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("--approve", action="store_true")
    ap.add_argument("--only", default="", metavar="NAME")
    ap.add_argument("iso")
    args = ap.parse_args(argv)

    scenarios = [Scenario(p) for p in sorted(SCENARIOS.glob("*.txt"))]
    wanted = {s.approved(label) for s in scenarios for label in s.shots}
    unused = sorted(set(SCENARIOS.glob("*.png")) - wanted)
    if args.only:
        scenarios = [s for s in scenarios if s.name == args.only]
    if not scenarios:
        sys.exit(f"no scenario {args.only or 'files'} in {SCENARIOS}")

    shutil.rmtree(OUT, ignore_errors=True)
    with ThreadPoolExecutor(min(4, os.cpu_count() or 1)) as pool:
        results = list(pool.map(lambda s: s.play(args.iso), scenarios))
    shutil.rmtree(OUT / "work")

    failed = False
    for s, problems in zip(scenarios, results):
        if not args.approve:
            problems += [p for p in map(s.compare, s.shots) if p]
        if problems:
            failed = True
            print(f"{s.name}: FAILED")
            for p in problems:
                print(f"  {p}")
        elif args.approve:
            for label in s.shots:
                shutil.copyfile(s.actual(label), s.approved(label))
                print(f"approved {s.approved(label)}")
        else:
            print(f"{s.name}: ok ({len(s.shots)} pictures, "
                  f"{len(s.expects)} log lines)")
    if unused:
        failed = True
        print("no scenario uses these pictures; delete them:")
        for path in unused:
            print(f"  {path}")
    sys.exit(failed)


if __name__ == "__main__":
    main()
