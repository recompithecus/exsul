"""Compare the settings a git revision ships with those of the working tree: the table runtime/cfg.c builds, the
layout of xcx.ini.example and the order of the F1 menu's rows. Written for the move of cfg.c's three lists into
runtime/cfg_rows/ (that change must not change any of them); usable for any later change meant to keep them.

    python tests/cfg_rows_identity.py REV        (e.g. the merge base: python tests/cfg_rows_identity.py origin/master)

What is compared, each as text, byte for byte:
  table   tests/cfg_rows_dump.c built against REV's runtime/cfg.c and against the working tree's: every key, its xcx.ini
          section, and for a menu setting its default, values and live flag. Through the compiled table, not a parse.
  ini     xcx.ini.example's [section] lines and key lines (commented or not), in file order.
  menu    the keys the menu's rows name (the first argument of the opt_* / row_* calls in runtime/ui/*.cpp), in file
          order: the menu shows its rows in the order its code draws them.
Reported, not compared: the order cfg_meta_at walks the menu rows (the menu's Reset all, tools/cfg_probe) and the
order of the known list (cfg_each_active, the bug report's "Settings with a value"); both follow the row files' order.
Needs clang (MSYS2 UCRT64, or XCX_CLANG=<path>). No game files. Exit 1 when a compared part differs.
"""
import difflib
import io
import os
import re
import shutil
import subprocess
import sys
import tarfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'tools'))
import cfg_rows  # noqa: E402

KEY_LINE = re.compile(r'^#?\s*([A-Za-z][A-Za-z0-9_]*)\s*=')
SECTION_LINE = re.compile(r'^\[(.+)\]\s*$')
MENU_CALL = re.compile(r'\b(opt_toggle|opt_choice|opt_choice_list|opt_slider|row_sizes|row_threads|row_set_or_not|'
                       r'dead_row)\s*\(\s*"(XCX_[A-Z0-9_]+)"')


def clang():
    found = shutil.which(os.environ.get('XCX_CLANG', '')) or os.environ.get('XCX_CLANG') or shutil.which('clang') or \
        ('C:/msys64/ucrt64/bin/clang.exe' if os.name == 'nt' else None)
    return found if found and Path(found).is_file() else None


def export(rev, dest):
    """runtime/, tests/cfg_rows_dump.c's needs and xcx.ini.example of rev, under dest."""
    shutil.rmtree(dest, ignore_errors=True)
    dest.mkdir(parents=True)
    data = subprocess.run(['git', '-C', str(ROOT), 'archive', '--format=tar', rev, 'runtime', 'xcx.ini.example'],
                          capture_output=True, check=True).stdout
    with tarfile.open(fileobj=io.BytesIO(data)) as tar:
        tar.extractall(dest, filter='data')
    return dest


def dump(cc, runtime, work):
    """tests/cfg_rows_dump.c against runtime/cfg.c: {'table', 'walk', 'known'} -> text."""
    gen = work / 'gen'
    cfg_rows.write_list(gen, runtime)   # an empty list for a cfg.c from before the row files: it does not include it
    exe = work / ('cfg_rows_dump.exe' if os.name == 'nt' else 'cfg_rows_dump')
    env = dict(os.environ)
    if os.name == 'nt':
        env['PATH'] = str(Path(cc).parent) + os.pathsep + env.get('PATH', '')
    cfg_c = (runtime / 'cfg.c').resolve().as_posix()
    subprocess.run([cc, '-std=gnu11', '-O0', '-w', '-I', str(runtime), '-I', str(gen), f'-DCFG_C="{cfg_c}"',
                    str(ROOT / 'tests' / 'cfg_rows_dump.c'), '-o', str(exe)], check=True, env=env)
    return {w: subprocess.run([str(exe), w], capture_output=True, text=True, check=True, env=env).stdout
            for w in ('table', 'walk', 'known')}


def ini_layout(path):
    out = []
    for line in path.read_text(encoding='utf-8').splitlines():
        if m := SECTION_LINE.match(line):
            out.append(f'[{m.group(1).strip().lower()}]')
        elif m := KEY_LINE.match(line):
            out.append(m.group(1).lower())
    return '\n'.join(out) + '\n'


def menu_order(runtime):
    out = []
    for p in sorted((runtime / 'ui').glob('*.cpp')):
        out += [f'{p.name}: {m.group(2)}' for m in MENU_CALL.finditer(p.read_text(encoding='utf-8'))]
    return '\n'.join(out) + '\n'


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    rev = sys.argv[1]
    cc = clang()
    if not cc:
        sys.exit('no clang: install MSYS2 UCRT64 clang or set XCX_CLANG')
    work = ROOT / 'build' / 'test' / 'cfg_rows_identity'
    old_root = export(rev, work / 'rev')
    old = dump(cc, old_root / 'runtime', work / 'rev-build')
    new = dump(cc, ROOT / 'runtime', work / 'tree-build')
    old['ini'], new['ini'] = ini_layout(old_root / 'xcx.ini.example'), ini_layout(ROOT / 'xcx.ini.example')
    old['menu'], new['menu'] = menu_order(old_root / 'runtime'), menu_order(ROOT / 'runtime')
    bad = 0
    for part in ('table', 'ini', 'menu'):
        a, b = old[part], new[part]
        (work / f'{part}.rev.txt').write_text(a, encoding='utf-8', newline='\n')
        (work / f'{part}.tree.txt').write_text(b, encoding='utf-8', newline='\n')
        lines = a.count('\n')
        if a == b:
            print(f'{part}: identical ({lines} lines)')
        else:
            bad = 1
            print(f'{part}: DIFFERS')
            sys.stdout.writelines(difflib.unified_diff(a.splitlines(True), b.splitlines(True), f'{rev}', 'tree'))
    for part in ('walk', 'known'):
        a, b = old[part], new[part]
        same = sorted(a.splitlines()) == sorted(b.splitlines())
        print(f'{part} order: {"same" if a == b else "follows the row files"} '
              f'({b.count(chr(10))} keys, {"same set" if same else "DIFFERENT SET"})')
        bad |= not same
    print(f'outputs in {work}')
    return bad


if __name__ == '__main__':
    sys.exit(main())
