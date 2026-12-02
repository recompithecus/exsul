"""Build the release notes from the changelog/<PR number>.md files.

Each pull request adds changelog/<PR number>.md (changelog/README.md has the format). This script reads them, groups the
lines by area in the release notes' order and prints the body for the release page. No dependencies beyond Python
(and git for --since).

    python tools/gather_changelog.py                       # print the notes for everything not released yet
    python tools/gather_changelog.py --since test-0.1.22-fixes3
                                                           # print only what was added since a tag (a test build's
                                                           # "New since test 3")
    python tools/gather_changelog.py --check               # check every file's format, print nothing on success
    python tools/gather_changelog.py --release 0.1.23      # at release time: print the notes, add them as a new
                                                           # section at the top of CHANGELOG.md and delete the
                                                           # gathered files (commit the result)

Lines are printed as they are written: the files hold the final wording, the person writing the release edits the
result.
"""
import argparse
import datetime
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CHANGELOG_DIR = ROOT / 'changelog'
CHANGELOG_FILE = ROOT / 'CHANGELOG.md'

# The release notes' sections, in their order. "Internal" (builds, tests, docs, developer tools) is gathered and
# deleted like the rest; the release page gets it only inside an HTML comment, CHANGELOG.md under its own heading.
AREAS = ['Crashes', 'Graphics', 'Frame rate and pacing', 'Game and menus', 'Mods', 'Setup and install', 'Internal']
VISIBLE_AREAS = AREAS[:-1]
MAX_LINES = 2

NAME = re.compile(r'^([1-9][0-9]*)\.md$')
AREA_LINE = re.compile(r'^area:\s*(.+?)\s*$', re.IGNORECASE)
VERSION = re.compile(r'^[0-9]+(\.[0-9]+)*([-+][0-9A-Za-z.-]+)?$')
CHANGELOG_HEADER = ('# Changelog\n\n'
                    'The release notes of each version, newest first. Built by `tools/gather_changelog.py`.\n')


class EntryError(ValueError):
    pass


def parse_entry(path):
    """One changelog file: (pr number, area, [lines]). Raises EntryError with the file name and the reason."""
    m = NAME.match(path.name)
    if not m:
        raise EntryError(f'{path.name}: the file name is the pull request number without leading zeros, like 261.md')
    area, lines = None, []
    # utf-8-sig: a file saved "UTF-8 with BOM" reads the same as one without.
    for raw in path.read_text(encoding='utf-8-sig').splitlines():
        line = raw.strip()
        if not line:
            continue
        am = AREA_LINE.match(line)
        if am and area is None:
            name = am.group(1)
            match = [a for a in AREAS if a.lower() == name.lower()]
            if not match:
                raise EntryError(f'{path.name}: unknown area "{name}"; use one of: {", ".join(AREAS)}')
            area = match[0]
        elif area is None:
            raise EntryError(f'{path.name}: the first line is "area: <name>"')
        elif line.startswith('- '):
            if line.endswith(').'):
                raise EntryError(f'{path.name}: the brackets end the line, with no full stop after them '
                                 f'(got "...{line[-40:]}")')
            lines.append(line)
        else:
            raise EntryError(f'{path.name}: each change is one line starting with "- " (got "{line[:40]}")')
    if area is None:
        raise EntryError(f'{path.name}: the first line is "area: <name>"')
    if not lines:
        raise EntryError(f'{path.name}: no change lines; add one or two lines starting with "- "')
    if len(lines) > MAX_LINES:
        raise EntryError(f'{path.name}: {len(lines)} change lines; keep it to one or two')
    return int(m.group(1)), area, lines


def is_readme(path):
    return path.name.lower() == 'readme.md'


def entry_files(directory):
    """Every file in the folder except README.md, in PR order. Files with other names are kept, so that gather()
    reports them instead of leaving an entry out without a word."""
    files = [p for p in directory.iterdir() if p.is_file() and not is_readme(p)]
    return sorted(files, key=lambda p: (0, int(p.stem), '') if NAME.match(p.name) else (1, 0, p.name))


def git(directory, *args):
    try:
        out = subprocess.run(['git', '-C', str(directory), *args], capture_output=True, text=True)
    except FileNotFoundError:
        raise SystemExit('--since needs git on PATH')
    if out.returncode != 0:
        raise SystemExit(f'git {args[0]} failed: {out.stderr.strip()}')
    return out.stdout


def files_added_since(ref, directory):
    """Changelog files that the tree at a git ref (a tag or commit) lacks, for a test build's "new since". Uncommitted
    and untracked files count. --no-renames: a new entry worded like one deleted since the ref is still new."""
    names = git(directory, 'diff', '--name-only', '--no-renames', '--diff-filter=A', '--relative', ref, '--', '.')
    names += git(directory, 'ls-files', '--others', '--exclude-standard', '--', '.')
    added = {Path(line).name for line in names.splitlines()}
    return [p for p in entry_files(directory) if p.name in added]


def gather(files):
    """[(pr, area, lines)] for the files, or EntryError listing every bad file."""
    entries, errors = [], []
    for path in files:
        try:
            entries.append(parse_entry(path))
        except EntryError as e:
            errors.append(str(e))
    if errors:
        raise EntryError('\n'.join(errors))
    return entries


def render(entries, internal='comment'):
    """The release-note body: a bold heading per area in AREAS order, then that area's lines in PR order.
    Internal lines go last: inside an HTML comment for the release page (internal='comment': the editor sees them,
    the page doesn't), or under their own heading (internal='heading', for CHANGELOG.md)."""
    by_area = {a: [] for a in AREAS}
    for _, area, lines in sorted(entries, key=lambda e: e[0]):
        by_area[area].extend(lines)
    blocks = [f'**{a}**\n' + '\n'.join(by_area[a]) for a in VISIBLE_AREAS if by_area[a]]
    if by_area['Internal']:
        if internal == 'heading':
            blocks.append('**Internal**\n' + '\n'.join(by_area['Internal']))
        else:
            blocks.append('<!-- Internal, not for the release page:\n' + '\n'.join(by_area['Internal']) + '\n-->')
    return '\n\n'.join(blocks) + '\n' if blocks else ''


def prepend_release(old, version, body, date):
    """CHANGELOG.md's text with a "## <version> (<date>)" section added above the previous newest one."""
    section = f'## {version} ({date})\n\n{body.rstrip()}\n'
    m = re.search(r'^## ', old, re.MULTILINE)
    if m:
        return old[:m.start()] + section + '\n' + old[m.start():]
    return old.rstrip('\n') + '\n\n' + section


def main(argv=None):
    # Release lines may hold any language; a redirected stdout on Windows would otherwise be cp1252.
    for stream in (sys.stdout, sys.stderr):
        if hasattr(stream, 'reconfigure'):
            stream.reconfigure(encoding='utf-8')
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    mode = ap.add_mutually_exclusive_group()
    mode.add_argument('--since', metavar='REF', help='only the files added since this git tag or commit (test builds)')
    mode.add_argument('--check', action='store_true', help='check the files and print nothing on success')
    mode.add_argument('--release', metavar='VERSION',
                      help='also add the notes to CHANGELOG.md and delete the gathered files')
    ap.add_argument('--date', help='date for the CHANGELOG.md section (with --release; default: today, YYYY-MM-DD)')
    ap.add_argument('--dir', type=Path, default=CHANGELOG_DIR, help=argparse.SUPPRESS)
    ap.add_argument('--changelog', type=Path, default=CHANGELOG_FILE, help=argparse.SUPPRESS)
    args = ap.parse_args(argv)
    if args.date and not args.release:
        ap.error('--date goes with --release')
    if args.date:
        try:
            datetime.date.fromisoformat(args.date)
        except ValueError:
            ap.error(f'--date takes YYYY-MM-DD, like 2026-11-29 (got "{args.date}")')
    if not args.dir.is_dir():
        print(f'No changelog folder at {args.dir}.', file=sys.stderr)
        return 1
    old = None
    if args.release:
        if not VERSION.match(args.release):
            ap.error(f'--release takes the version as in VERSION, like 0.1.23 (got "{args.release}")')
        old = args.changelog.read_text(encoding='utf-8-sig') if args.changelog.exists() else CHANGELOG_HEADER
        if re.search(rf'^## {re.escape(args.release)} ', old, re.MULTILINE):
            print(f'{args.changelog.name} already has a section for {args.release}.', file=sys.stderr)
            return 1

    files = files_added_since(args.since, args.dir) if args.since else entry_files(args.dir)
    try:
        entries = gather(files)
    except EntryError as e:
        print(e, file=sys.stderr)
        return 1
    if args.check:
        return 0
    body = render(entries)
    if not body:
        print('No changelog files to gather.', file=sys.stderr)
        return 1 if args.release else 0
    sys.stdout.write(body)
    if not args.release:
        return 0

    date = args.date or datetime.date.today().isoformat()
    args.changelog.write_text(prepend_release(old, args.release, render(entries, 'heading'), date), encoding='utf-8')
    left = []
    for path in files:
        try:
            path.unlink(missing_ok=True)
        except OSError as e:
            left.append(f'{path.name} ({e.strerror})')
    if left:
        print(f'\nAdded {args.release} to {args.changelog.name}, but could not delete: {", ".join(left)}. '
              'Delete them by hand; do not run --release again.', file=sys.stderr)
        return 1
    print(f'\nAdded {args.release} to {args.changelog.name} and deleted {len(files)} changelog files.',
          file=sys.stderr)
    return 0


if __name__ == '__main__':
    sys.exit(main())
