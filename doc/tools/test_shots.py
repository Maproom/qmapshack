#!/usr/bin/env python3
"""The file rules of shots.py on a scratch tree: python3 -m unittest doc/tools/test_shots.py"""

import argparse
import contextlib
import io
import json
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import check_pages  # noqa: E402
import shots  # noqa: E402


class ScratchTree(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix="qms-test-shots-"))
        self.saved = {name: getattr(shots, name) for name in ("REPO", "PAGES_DIR", "SHOTS_DIR", "IMAGES_DIR", "WORK_DIR",
                                                              "FIXTURES_DIR", "DEFAULT_FIXTURE", "DEFAULT_BASE")}
        shots.REPO = self.root
        shots.PAGES_DIR = self.root / "doc" / "en" / "pages"
        shots.SHOTS_DIR = self.root / "doc" / "en" / "shots"
        shots.IMAGES_DIR = self.root / "doc" / "en" / "images"
        shots.WORK_DIR = shots.IMAGES_DIR / "_work"
        shots.FIXTURES_DIR = self.root / "doc" / "shots" / "fixtures"
        shots.DEFAULT_FIXTURE = shots.FIXTURES_DIR / "default"
        shots.DEFAULT_BASE = shots.DEFAULT_FIXTURE / "shots.ini"

    def tearDown(self):
        for name, value in self.saved.items():
            setattr(shots, name, value)
        shutil.rmtree(self.root)

    @staticmethod
    def put(path, content=b"png"):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(content)

    def images(self, below):
        return sorted(p.relative_to(below).as_posix() for p in below.rglob("*.png")) if below.exists() else []

    def quietly(self, command, **options):
        with contextlib.redirect_stdout(io.StringIO()):
            command(argparse.Namespace(**options))


class Publish(ScratchTree):
    def test_copies_and_empties_work(self):
        self.put(shots.WORK_DIR / "p" / "a.png", b"A")
        (shots.WORK_DIR / "empty" / "sub").mkdir(parents=True)
        report = self.root / "report.json"
        self.quietly(shots.cmd_publish, report=str(report))
        self.assertEqual((shots.IMAGES_DIR / "p" / "a.png").read_bytes(), b"A")
        self.assertFalse(shots.WORK_DIR.exists())
        self.assertEqual(json.loads(report.read_text()), {"published": ["p/a"]})

    def test_only_publishes_the_matching_ids(self):
        self.put(shots.WORK_DIR / "p" / "a.png", b"A")
        self.put(shots.WORK_DIR / "p" / "b.png", b"B")
        self.put(shots.WORK_DIR / "p" / "a.shot.json", b"{}")
        report = self.root / "report.json"
        self.quietly(shots.cmd_publish, report=str(report), only="p/a")
        self.assertEqual((shots.IMAGES_DIR / "p" / "a.png").read_bytes(), b"A")
        self.assertFalse((shots.WORK_DIR / "p" / "a.shot.json").exists())
        self.assertEqual((shots.WORK_DIR / "p" / "b.png").read_bytes(), b"B")
        self.assertEqual(json.loads(report.read_text()), {"published": ["p/a"]})

    def test_keeps_an_image_taken_meanwhile(self):
        self.put(shots.WORK_DIR / "p" / "a.png")
        late = shots.WORK_DIR / "p" / "late.png"
        move = shots.os.replace

        def move_while_taking(source, target):
            move(source, target)
            if not late.exists():
                self.put(late, b"LATE")

        shots.os.replace = move_while_taking
        try:
            self.quietly(shots.cmd_publish, report=None)
        finally:
            shots.os.replace = move
        self.assertEqual(self.images(shots.WORK_DIR), ["p/late.png"])
        self.assertEqual(self.images(shots.IMAGES_DIR / "p"), ["a.png"])


    def test_a_directory_filled_meanwhile_is_no_failure(self):
        self.put(shots.WORK_DIR / "p" / "a.png")
        rmdir = Path.rmdir

        def rmdir_while_taking(path):
            if path == shots.WORK_DIR / "p":
                self.put(path / ".late.png.tmp")
            rmdir(path)

        Path.rmdir = rmdir_while_taking
        try:
            self.quietly(shots.cmd_publish, report=None)
        finally:
            Path.rmdir = rmdir
        self.assertEqual((shots.IMAGES_DIR / "p" / "a.png").read_bytes(), b"png")
        self.assertTrue((shots.WORK_DIR / "p" / ".late.png.tmp").exists())


class PageName(ScratchTree):
    def test_accepts_a_page_refuses_a_folder(self):
        self.assertEqual(shots.page_name("test"), "test")
        self.assertEqual(shots.page_name("test.md"), "test")
        self.assertEqual(shots.page_name(str(shots.PAGES_DIR / "test.md")), "test")
        with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
            shots.page_name("guide/maps")

    def test_refuses_the_default_fixture_s_name(self):
        with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
            shots.page_name("default")


class Condense(unittest.TestCase):
    def test_a_line_said_for_every_image_is_told_once(self):
        said = ["shoot: Action 2 of 5 in the recording, 'x', did not replay: y.", "shoot: Action 2 of 5 in the recording, 'x', did not replay: y.", "shoot: other"]
        self.assertEqual(shots.condense(said), ["Action 2 of 5 in the recording, 'x', did not replay: y. (2 times, once per image)", "other"])


class Fixture(ScratchTree):
    def test_a_page_fixture_holds_only_what_differs(self):
        self.put(shots.DEFAULT_FIXTURE / "maps" / "a.vrt")
        self.put(shots.DEFAULT_FIXTURE / "projects" / "Example.qms")
        self.put(shots.FIXTURES_DIR / "p" / "projects" / "Own.qms")
        self.assertEqual(shots.fixture_part("p", "projects"), shots.FIXTURES_DIR / "p" / "projects")
        self.assertEqual(shots.fixture_part("p", "maps"), shots.DEFAULT_FIXTURE / "maps")
        self.assertEqual(shots.fixture_part("q", "projects"), shots.DEFAULT_FIXTURE / "projects")
        # The launcher creates every part's folder empty.
        (shots.FIXTURES_DIR / "p" / "dem").mkdir(parents=True)
        self.assertEqual(shots.fixture_part("p", "dem"), shots.DEFAULT_FIXTURE / "dem")
        # A description or a file manager's dotfile is no content.
        self.put(shots.FIXTURES_DIR / "p" / "poi" / "SOURCE.md")
        self.put(shots.FIXTURES_DIR / "p" / "poi" / ".directory")
        self.assertEqual(shots.fixture_part("p", "poi"), shots.DEFAULT_FIXTURE / "poi")

    def test_a_page_composes_its_own_base_and_fixture(self):
        self.put(shots.DEFAULT_BASE, b"[General]\nfrom=default\n")
        self.put(shots.SHOTS_DIR / "p.ini", b"[General]\nfrom=page\n")
        self.put(shots.FIXTURES_DIR / "p" / "projects" / "Own.qms")
        out = self.root / "out" / "p.ini"
        out.parent.mkdir()
        self.assertEqual(shots.compose_config("p", None, out), shots.SHOTS_DIR / "p.ini")
        data = shots.read_ini(out)
        self.assertEqual(data["General/from"], "page")
        self.assertIn("fixtures/p/projects/Own.qms", data["Shoot/fixtureProject"])
        # A GPX file is a project too.
        (shots.FIXTURES_DIR / "p" / "projects" / "Own.qms").unlink()
        self.put(shots.FIXTURES_DIR / "p" / "projects" / "Own.gpx")
        shots.compose_config("p", None, out)
        self.assertIn("fixtures/p/projects/Own.gpx", shots.read_ini(out)["Shoot/fixtureProject"])
        # A page without a base yet composes the default's.
        self.assertEqual(shots.compose_config("q", None, self.root / "out" / "q.ini"), shots.DEFAULT_BASE)

    def test_a_page_device_is_a_scratch_copy(self):
        self.put(shots.DEFAULT_BASE, b"[General]\nfrom=default\n")
        self.put(shots.FIXTURES_DIR / "p" / "projects" / "Own.gpx")
        self.put(shots.FIXTURES_DIR / "p" / "device" / "Garmin" / "GarminDevice.xml", b"xml")
        self.put(shots.FIXTURES_DIR / "p" / "device" / "SOURCE.md")
        out = self.root / "out" / "p.ini"
        out.parent.mkdir()
        shots.compose_config("p", None, out)
        copy = out.parent / "GARMIN"
        self.assertEqual(shots.read_ini(out)["Shoot/fixtureDevice"], shots.ini_string(copy.as_posix()))
        self.assertEqual((copy / "Garmin" / "GarminDevice.xml").read_bytes(), b"xml")
        self.assertFalse((copy / "SOURCE.md").exists())
        # What a run sent to the device is gone on the next compose.
        self.put(copy / "Garmin" / "GPX" / "Sent.gpx")
        shots.compose_config("p", None, out)
        self.assertFalse((copy / "Garmin" / "GPX" / "Sent.gpx").exists())
        # A page without a device has none, and no copy is left.
        shots.compose_config("q", None, self.root / "out" / "q.ini")
        self.assertNotIn("Shoot/fixtureDevice", shots.read_ini(self.root / "out" / "q.ini"))
        self.assertFalse(copy.exists())


class Unused(ScratchTree):
    def test_deletes_all_three_copies_and_keeps_what_another_page_uses(self):
        self.put(shots.PAGES_DIR / "p.md", b"![](../images/p/used.png)\n")
        self.put(shots.PAGES_DIR / "q.md", b"![](../images/p/elsewhere.png)\n")
        shot_file = shots.SHOTS_DIR / "p.json"
        self.put(shot_file, json.dumps({"shots": [{"id": "p/used"}, {"id": "p/elsewhere"}, {"id": "p/gone"}]}).encode())
        check = self.root / "check"
        for base in (shots.IMAGES_DIR, shots.WORK_DIR, check):
            self.put(base / "p" / "gone.png")
        self.quietly(shots.cmd_unused, out=str(check), delete=True)
        self.assertEqual([shot["id"] for shot in json.loads(shot_file.read_text())["shots"]], ["p/used", "p/elsewhere"])
        for base in (shots.IMAGES_DIR, shots.WORK_DIR, check):
            self.assertFalse((base / "p" / "gone.png").exists(), base)

    def test_deletes_the_work_entry_as_the_panel_does(self):
        self.put(shots.PAGES_DIR / "p.md", b"")
        self.put(shots.SHOTS_DIR / "p.json", json.dumps({"shots": [{"id": "p/gone"}]}).encode())
        entry = shots.WORK_DIR / "p" / "gone.shot.json"
        self.put(entry, b"{}")
        self.quietly(shots.cmd_unused, out=str(self.root / "check"), delete=True)
        self.assertFalse(entry.exists())
        self.assertFalse((shots.SHOTS_DIR / "p.json.tmp").exists())

    def test_an_id_outside_doc_images_deletes_nothing(self):
        self.put(shots.PAGES_DIR / "p.md", b"")
        shot_file = shots.SHOTS_DIR / "p.json"
        self.put(shot_file, json.dumps({"shots": [{"id": "../../victim"}]}).encode())
        victim = shots.IMAGES_DIR / ".." / ".." / "victim.png"
        self.put(victim)
        self.quietly(shots.cmd_unused, out=str(self.root / "check"), delete=True)
        self.assertTrue(victim.exists())


class ShotFile(ScratchTree):
    def test_a_broken_shot_file_says_which_and_what_to_do(self):
        broken = shots.SHOTS_DIR / "p.json"
        self.put(broken, b"{ not json")
        with self.assertRaises(SystemExit) as raised:
            shots.read_shot_file(broken)
        self.assertIn(str(Path("doc/en/shots/p.json")), str(raised.exception))
        self.assertIn("git", str(raised.exception))

    def test_shots_must_be_a_list(self):
        wrong = shots.SHOTS_DIR / "p.json"
        self.put(wrong, json.dumps({"shots": {}}).encode())
        with self.assertRaises(SystemExit):
            shots.read_shot_file(wrong)

    def test_only_keeps_other_pages_out(self):
        self.assertTrue(shots.may_match(Path("p.json"), "p/*"))
        self.assertFalse(shots.may_match(Path("q.json"), "p/*"))
        # Without a page part, `*` may cross the `/`.
        self.assertTrue(shots.may_match(Path("q.json"), "*menu*"))
        self.assertTrue(shots.may_match(Path("q.json"), None))



class NumberMarks(ScratchTree):
    """The numbers a page's text refers to, against the marks of its shot file."""

    def mistakes(self, text, shot_file):
        page = shots.PAGES_DIR / "demo.md"
        self.put(page, f"# Demo\n\n{text}\n".encode())
        if shot_file is not None:
            self.put(shots.SHOTS_DIR / "demo.json", shot_file.encode())
        rules = check_pages.Rules()
        check_pages.Page(page, rules).check()
        return rules.mistakes

    def test_a_number_no_image_has_is_reported(self):
        marks = json.dumps({"shots": [{"id": "demo/a", "mark": [{"shape": "number", "number": 12}]}, {"id": "demo/b"}]})
        self.assertEqual(self.mistakes("The map&nbsp;[12]{.qms-num}.", marks), [])
        self.assertIn("number 3 is on none", "".join(self.mistakes("The map&nbsp;[3]{.qms-num}.", marks)))
        self.assertIn("number 3 is on none", "".join(self.mistakes("| Map&nbsp;[3]{.qms-num} |", marks)))
        self.assertIn("number 3 is on none", "".join(self.mistakes("The map&nbsp;[3]{.qms-num}.", "{}")))

    def test_a_page_without_a_shot_file_has_no_numbers(self):
        self.assertIn("number 3 is on none", "".join(self.mistakes("The map&nbsp;[3]{.qms-num}.", None)))

    def test_a_broken_shot_file_is_a_mistake_not_a_crash(self):
        self.assertIn("demo.json is broken", "".join(self.mistakes("The map&nbsp;[3]{.qms-num}.", "{ bad")))

    def test_numbers_are_no_words(self):
        text = "The" + " part&nbsp;[1]{.qms-num}" * 24 + "."
        marks = json.dumps({"shots": [{"id": "demo/a", "mark": [{"shape": "number", "number": 1}]}]})
        self.assertEqual(self.mistakes(text, marks), [])


class Completion(ScratchTree):
    def setUp(self):
        super().setUp()
        for lang, page in (("en", "alpha"), ("en", "alps"), ("de", "alps")):
            self.put(self.root / "doc" / lang / "pages" / f"{page}.md", b"# A\n")
        self.put(shots.SHOTS_DIR / "alps.json", json.dumps({"shots": [{"id": "alps/alps-menu"}]}).encode())

    def test_commands_pages_languages_and_ids(self):
        self.assertEqual(shots.completions("shots.py ta"), ["take"])
        self.assertEqual(shots.completions("shots.py take al"), ["alpha", "alps"])
        self.assertEqual(shots.completions("shots.py --lang de take al"), ["alps"])
        self.assertEqual(shots.completions("shots.py --lang "), ["de", "en", "es", "it"])
        self.assertEqual(shots.completions("shots.py replay --only alps/a"), ["alps/alps-menu"])
        self.assertEqual(shots.completions("shots.py take alps "), [])
        # A file or folder after these options is bash's own completion.
        self.assertEqual(shots.completions("shots.py -o "), [])

if __name__ == "__main__":
    unittest.main()
