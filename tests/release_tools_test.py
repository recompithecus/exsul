"""The tools the release ships import on their own, without the rest of the checkout's tools/.

tools/make_release.py copies only TOOLS_FILES and TOOLS_DIRS into the release's tools/ (make_release_linux.py reuses
both), and Setup runs those copies. A module that one of them imports but the list leaves out works in a checkout and
fails on every install, so this test copies exactly the shipped set into a temporary folder and imports each module
from there in a fresh, isolated Python. No game files.

    python tests/release_tools_test.py
"""
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'tools'))
import make_release as mr  # noqa: E402


class ShippedToolsTest(unittest.TestCase):
    def test_each_shipped_module_imports_from_the_shipped_set_alone(self):
        with tempfile.TemporaryDirectory() as tmp:
            tools = Path(tmp) / 'tools'
            tools.mkdir()
            for name in mr.TOOLS_FILES:
                shutil.copy2(ROOT / 'tools' / name, tools / name)
            for d in mr.TOOLS_DIRS:
                shutil.copytree(ROOT / 'tools' / d, tools / d, ignore=shutil.ignore_patterns('__pycache__'))
            modules = [Path(n).stem for n in mr.TOOLS_FILES if n.endswith('.py')]
            # The release's python puts tools/ and recomp/ on sys.path (make_release.py's ._pth, make_release_linux.py's
            # .pth); recomp/ ships whole, so the checkout's copy stands in for it. -I keeps the caller's PYTHONPATH and
            # current folder out, so a module found only in the checkout's tools/ fails here.
            # Each import that fails on a missing module prints "<module> <missing name>".
            code = ('import importlib, sys\n'
                    f'sys.path[:0] = [{str(tools)!r}, {str(ROOT / "recomp")!r}]\n'
                    f'for m in {modules!r}:\n'
                    '    try:\n'
                    '        importlib.import_module(m)\n'
                    '    except ModuleNotFoundError as e:\n'
                    '        print(m, e.name)\n')
            out = subprocess.run([sys.executable, '-I', '-c', code], cwd=tmp, capture_output=True, text=True)
        self.assertEqual(out.returncode, 0, out.stderr)
        # Only our own modules count: a third-party package (cryptography, lz4) is in the release's python
        # (tools/requirements-installer.txt) but may be missing from the python running this test.
        left_out = [line for line in out.stdout.splitlines()
                    if self.is_ours(line.split()[1].split('.')[0])]
        self.assertEqual(left_out, [], 'shipped tools import a tools/ module the release leaves out of TOOLS_FILES')

    @staticmethod
    def is_ours(name):
        tools = ROOT / 'tools'
        return (tools / f'{name}.py').is_file() or (tools / name / '__init__.py').is_file()

    def test_cfg_rows_is_shipped(self):
        # tools/build_game.py writes runtime/cfg.c's row list with tools/cfg_rows.py at every compile, Setup's included.
        self.assertIn('cfg_rows.py', mr.TOOLS_FILES)
        self.assertIn('.inc', mr.RUNTIME_SUFFIXES)   # runtime/cfg_rows/*.inc ship with the runtime headers

    def test_row_list_without_row_files(self):
        # An install compiles only the install-side files, never cfg.c, so a runtime/ without cfg_rows/ must still get
        # a list (one with no includes) rather than an error.
        import cfg_rows
        with tempfile.TemporaryDirectory() as tmp:
            path = cfg_rows.write_list(Path(tmp) / 'out', Path(tmp) / 'runtime')
            text = path.read_text(encoding='utf-8')
        self.assertNotIn('#include', text)


if __name__ == '__main__':
    unittest.main()
