"""tools/build_game.py cmd_arg: an argument reaches the command unchanged through Ninja and the shell.

On Linux, Ninja runs each command with /bin/sh -c. The test writes a build.ninja whose one command is this Python with
cmd_arg's arguments, runs it, and compares what the command received. Each value holds characters a folder name can
hold: spaces, quotes, $, a backtick, a backslash. A value the shell expanded would also leave a file named "escaped".
"""
import json
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import build_game  # noqa: E402

VALUES = [
    'ordinary',
    'space here',
    "it's",
    'double"quote',
    '$(touch escaped)',
    '`touch escaped`',
    '$HOME',
    'back\\slash',
    'semi;touch escaped',
    'pipe|touch escaped',
    'dollar$',
]


@unittest.skipIf(build_game.WIN, 'Windows keeps its own quoting: clang and lld split the command line, not a shell')
class CmdArgThroughNinja(unittest.TestCase):
    def test_arguments_arrive_unchanged(self):
        ninja = shutil.which('ninja')
        with tempfile.TemporaryDirectory(prefix='xcx quoting ') as tmp:
            root = Path(tmp)
            script = root / 'record arguments.py'
            script.write_text('import json, sys\nopen("result", "w").write(json.dumps(sys.argv[1:]))\n')
            command = ' '.join(build_game.cmd_arg(str(v)) for v in [sys.executable, script, *VALUES])
            if ninja:
                (root / 'build.ninja').write_text(f'rule record\n  command = {command}\nbuild result: record\n')
                subprocess.run([ninja], cwd=root, check=True, capture_output=True)
            else:   # Ninja's own step for these commands: $$ back to $, then /bin/sh -c
                subprocess.run(['/bin/sh', '-c', command.replace('$$', '$')], cwd=root, check=True)
            self.assertEqual(json.loads((root / 'result').read_text()), VALUES)
            self.assertFalse((root / 'escaped').exists())


if __name__ == '__main__':
    unittest.main()
