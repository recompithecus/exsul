"""tools/run_game.py: the checks that need no game: the argument checks that refuse before anything is deleted or
locked, check_log, and the run folder guard (empty_run_folder and its marker).

The argument checks drive main() with a fake exe file and temporary build folders, so the repository's build/ folder
is never touched. No game files.

    python tests/run_game_test.py
"""
import contextlib
import io
import os
import re
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'tools'))
import run_game as rg  # noqa: E402


def fake_exe_dir(base):
    exe_dir = base / 'exe'
    exe_dir.mkdir()
    (exe_dir / rg.EXE).write_bytes(b'')
    os.chmod(exe_dir / rg.EXE, 0o755)
    return exe_dir


class ArgumentChecks(unittest.TestCase):
    """main() refuses bad arguments with a usage error (exit 2) before it locks, empties or copies anything."""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        base = Path(self.tmp.name)
        self.build = base / 'build'
        self.exe_dir = fake_exe_dir(base)
        (self.build / 'profile').mkdir(parents=True)
        (self.build / 'save-backup').mkdir()
        self.plan = base / 'plan.txt'
        self.plan.write_text('wait 1\n', encoding='utf-8')
        self.out = base / 'out'
        self.out.mkdir()
        (self.out / 'keep.txt').write_text('mine', encoding='utf-8')
        for name, value in (('PROFILE', self.build / 'profile'), ('SAVES', self.build / 'save-backup'),
                            ('SLOTS', self.build / 'run-slots'), ('RUNS', self.build / 'test-runs'),
                            ('GPU_LOCK', self.build / '.gpu-run.lock')):
            patcher = mock.patch.object(rg, name, value)
            patcher.start()
            self.addCleanup(patcher.stop)

    def refused(self, *args):
        """Runs main() with the arguments; returns its stderr and checks it exited with 2 and changed nothing."""
        argv = ['run_game.py', str(self.exe_dir), *args]
        err = io.StringIO()
        with mock.patch.object(sys, 'argv', argv), contextlib.redirect_stderr(err):
            with self.assertRaises(SystemExit) as cm:
                rg.main()
        self.assertEqual(cm.exception.code, 2, err.getvalue())
        self.assertFalse(rg.SLOTS.exists(), 'a lock or slot was taken')
        self.assertFalse(rg.RUNS.exists(), 'a run folder was made')
        self.assertEqual([p.name for p in self.out.iterdir()], ['keep.txt'])
        self.assertEqual(os.listdir(self.exe_dir), [rg.EXE])
        return err.getvalue()

    def plan_args(self, *args):
        return ['--plan', str(self.plan), '--out', str(self.out), *args]

    def test_missing_plan(self):
        err = self.refused('--plan', str(Path(self.tmp.name) / 'nope.txt'), '--out', str(self.out))
        self.assertIn('no such file', err)

    def test_tags_with_path_parts_or_trailing_dot(self):
        for tag in ('../x', 'a/b', 'a\\b', 'x.', '.x', ''):
            with self.subTest(tag=tag):
                self.assertIn('--tag', self.refused(*self.plan_args('--tag', tag)))

    def test_seconds_and_timeout_must_be_positive_numbers(self):
        for opt in ('--seconds', '--timeout'):
            for value in ('nan', 'inf', '0', '-1'):
                with self.subTest(opt=opt, value=value):
                    self.assertIn(opt, self.refused(*self.plan_args(opt, value)))

    def test_seconds_required_without_plan(self):
        self.assertIn('--seconds is required', self.refused())

    def test_bad_regexes(self):
        for opt in ('--expect', '--reject'):
            with self.subTest(opt=opt):
                self.assertIn('--expect / --reject', self.refused(*self.plan_args(opt, '(unclosed')))

    def test_save_must_be_a_folder_of_save_backup(self):
        (Path(self.tmp.name) / 'outside').mkdir()
        for save in ('../outside', '..', 'missing', 'a/b'):
            with self.subTest(save=save):
                self.assertIn('--save', self.refused(*self.plan_args('--save', save)))

    def test_plan_only_options_without_plan(self):
        self.assertIn('works only with --plan', self.refused('--seconds', '5', '--mods'))


class CheckLog(unittest.TestCase):
    def run_check(self, text, expect, reject):
        with tempfile.TemporaryDirectory() as d:
            log = Path(d) / 'xcx.log'
            log.write_text(text, encoding='utf-8')
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                failed = rg.check_log(log, [re.compile(p) for p in expect], [re.compile(p) for p in reject])
        return failed, out.getvalue()

    def test_no_checks_needs_no_log(self):
        self.assertEqual(rg.check_log(Path('does-not-exist.log'), [], []), 0)

    def test_expected_found(self):
        failed, out = self.run_check('boot\nmenu: step 7/7\n', [r'step \d/7'], [])
        self.assertEqual(failed, 0)
        self.assertIn('ok   expect', out)

    def test_expected_missing(self):
        failed, out = self.run_check('boot\n', [r'step \d/7'], [])
        self.assertEqual(failed, 1)
        self.assertIn('FAIL expect', out)

    def test_rejected_found(self):
        failed, out = self.run_check('boot\nplan line not understood\n', [], ['not understood'])
        self.assertEqual(failed, 1)
        self.assertIn('FAIL reject', out)
        self.assertIn('plan line not understood', out)

    def test_rejected_absent(self):
        failed, out = self.run_check('boot\n', [], ['not understood'])
        self.assertEqual(failed, 0)
        self.assertIn('ok   reject', out)

    def test_failures_add_up(self):
        failed, _ = self.run_check('bad\n', ['good', 'better'], ['bad'])
        self.assertEqual(failed, 3)


class EmptyRunFolder(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.out = Path(self.tmp.name) / 'run'
        self.out.mkdir()

    def fill(self):
        (self.out / 'xcx.log').write_text('log', encoding='utf-8')
        (self.out / 'shots').mkdir()
        (self.out / 'shots' / 'a.png').write_bytes(b'x')

    def test_empty_folder_is_fine(self):
        rg.empty_run_folder(self.out)
        self.assertEqual(list(self.out.iterdir()), [])

    def test_marked_folder_is_emptied_but_keeps_the_marker(self):
        self.fill()
        (self.out / rg.RUN_MARK).write_text('mark', encoding='utf-8')
        rg.empty_run_folder(self.out)
        self.assertEqual([p.name for p in self.out.iterdir()], [rg.RUN_MARK])

    def test_symlink_is_unlinked_not_followed(self):
        target = Path(self.tmp.name) / 'target'
        target.mkdir()
        (target / 'precious.txt').write_text('keep', encoding='utf-8')
        try:
            os.symlink(target, self.out / 'link', target_is_directory=True)
        except (OSError, NotImplementedError) as e:
            self.skipTest(f'symlinks cannot be made here without privileges: {e}')
        (self.out / rg.RUN_MARK).write_text('mark', encoding='utf-8')
        rg.empty_run_folder(self.out)
        self.assertEqual([p.name for p in self.out.iterdir()], [rg.RUN_MARK])
        self.assertEqual((target / 'precious.txt').read_text(encoding='utf-8'), 'keep')

    def test_unmarked_nonempty_folder_is_refused_by_main(self):
        # the refusal sits in main() ahead of empty_run_folder, so drive main() with a fake exe and temporary folders
        self.fill()
        base = Path(self.tmp.name)
        exe_dir = fake_exe_dir(base)
        plan = base / 'plan.txt'
        plan.write_text('wait 1\n', encoding='utf-8')
        (base / 'profile').mkdir()
        argv = ['run_game.py', str(exe_dir), '--plan', str(plan), '--out', str(self.out),
                '--profile', str(base / 'profile')]
        # main() takes its run locks before it looks at the folder: keep the handles, to close them before the
        # temporary folder goes (Windows can't remove an open file)
        locks = []
        take = rg.take_run_lock
        def take_and_keep(name):
            locks.append(take(name))
            return locks[-1]
        with mock.patch.object(rg, 'SLOTS', base / 'slots'), mock.patch.object(sys, 'argv', argv),                 mock.patch.object(rg, 'take_run_lock', take_and_keep):
            with self.assertRaises(SystemExit) as cm:
                rg.main()
        for f in locks:
            f.close()
        self.assertIn('not a run folder', str(cm.exception.code))
        self.assertEqual(sorted(p.name for p in self.out.iterdir()), ['shots', 'xcx.log'])
        self.assertEqual((self.out / 'xcx.log').read_text(encoding='utf-8'), 'log')


if __name__ == '__main__':
    unittest.main()
