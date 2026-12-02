"""xcx.ini: set the game language and keep everything else (keys and syntax as runtime/cfg.c reads them).

A new file starts from xcx.ini.example, whose lines are all commented defaults. The language goes into `lang`
(a Switch language code, runtime/ov_system.c): an active `lang = ...` line is rewritten in place, else the commented
`# lang = ...` line of the example is activated (every version of the example has one), else the line is added to
[game], created at the end if missing: the section `lang`'s row gives (runtime/cfg_rows/game.inc), so the Setup and the
game's own save put it in the same place. Other lines, comments and line order stay as they are.
"""
import os
import re
from pathlib import Path

# runtime/ov_system.c: the codes XCX_LANG accepts.
LANGUAGES = ('ja', 'en-US', 'en-GB', 'fr', 'fr-CA', 'de', 'it', 'es', 'es-419', 'nl', 'pt', 'pt-BR', 'ru', 'ko',
             'zh-CN', 'zh-TW', 'zh-Hans', 'zh-Hant')
# The game stops before the title screen in Russian (runtime/ov_system.c playable, issue #58), and in Chinese under
# the old codes zh-CN and zh-TW (issue #172): the runtime plays a lang = ru as en-US and the old Chinese codes as
# zh-Hans and zh-Hant, and the setup offers and writes the codes the game starts in.
SAME_AS = {'ru': 'en-US', 'zh-CN': 'zh-Hans', 'zh-TW': 'zh-Hant'}
PLAYABLE = tuple(code for code in LANGUAGES if code not in SAME_AS)
# Their text falls back to the Switch shared fonts (runtime/ov_system.c), which the installer does not extract.
NEED_SHARED_FONTS = ('ko', 'zh-CN', 'zh-TW', 'zh-Hans', 'zh-Hant')

ACTIVE = re.compile(r'^(\s*)(?:xcx_)?lang(\s*=\s*)(.*?)(\s*)$', re.IGNORECASE)
COMMENTED = re.compile(r'^\s*[#;]\s*(?:xcx_)?lang\s*=.*$', re.IGNORECASE)
SECTION = re.compile(r'^\s*\[(.*)\]\s*$')


def playable(lang):
    """lang, or the code the game starts in for one it cannot start in (SAME_AS)."""
    return SAME_AS.get(lang, lang)


def set_language(text, lang):
    """text with `lang = <lang>`; see the module docstring."""
    lines = text.splitlines()
    for i, line in enumerate(lines):
        m = ACTIVE.match(line)
        if m:
            lines[i] = f'{m.group(1)}lang{m.group(2)}{lang}'
            return '\n'.join(lines) + '\n'
    for i, line in enumerate(lines):
        if COMMENTED.match(line):
            lines[i] = f'lang = {lang}'
            return '\n'.join(lines) + '\n'
    for i, line in enumerate(lines):
        m = SECTION.match(line)
        if m and m.group(1).strip().lower() == 'game':
            lines.insert(i + 1, f'lang = {lang}')
            return '\n'.join(lines) + '\n'
    if lines and lines[-1].strip():
        lines.append('')
    lines += ['[game]', f'lang = {lang}']
    return '\n'.join(lines) + '\n'


def get_language(text):
    for line in text.splitlines():
        m = ACTIVE.match(line)
        if m:
            return m.group(3)
    return None


def write(dest, lang, example=None):
    """Write dest/xcx.ini with lang; an existing file keeps its other lines. Returns the path."""
    path = Path(dest) / 'xcx.ini'
    if path.is_file():
        text = path.read_text(encoding='utf-8-sig')
    elif example and Path(example).is_file():
        text = Path(example).read_text(encoding='utf-8')
    else:
        text = ''
    new = set_language(text, lang)
    if path.is_file() and new == text:
        return path
    tmp = path.with_name('xcx.ini.tmp')
    tmp.write_text(new, encoding='utf-8', newline='\n')
    os.replace(tmp, path)
    return path
