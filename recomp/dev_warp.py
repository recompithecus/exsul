"""Verified XCX DE 2.0.0 site for the dev warp (runtime/dev_warp.c, XCX_DEV_WARP).

One entry hook on the game's frame update, so a warp the dev warp's thread asks for runs on the game thread, where the
game's own fast travel and map jump are called. The hook reads one flag and returns while nothing is asked. Another
build gets no hook.
"""

BUILD = 'ec4ed46bbc4a9ebbe7ce0af7a4a8ebbc09e5724a'
SHA256 = '0a9dbf1f3816dd0fab0a08883d538c74d9b9fd7d939cb29aaf0947d71a201026'

# The game's frame update (main+0x1e287c, a virtual reached through main+0x1e2b44): it passes the frame's step on to
# the field, battle and event updates (recomp/patches-upd.txt, xcx60), once per frame on the game thread.
FRAME = 0x1e287c
HOOKS = {FRAME: 'rt_dev_warp_frame(c);'}
WORDS = {FRAME: 0x6dbd23e9}


def verified(mod):
    """True for the pinned 2.0.0 main, False for any other module or build; a pinned build whose words differ is an error."""
    if mod.name != 'main' or mod.nso.build_id != BUILD:
        return False
    if mod.nso.source_sha256 != SHA256 or mod.base != 0x7000000000:
        raise ValueError('Dev warp: build identity mismatch')
    for offset, word in WORDS.items():
        if mod.word(mod.base + offset) != word:
            raise ValueError(f'Dev warp: instruction mismatch at main+{offset:#x}')
    return True


def entry(mod, address):
    return HOOKS.get(address - mod.base, '')


def validate_patches(table):
    """An instruction patch on the hooked function's first instruction would replace what the hook sits in front of."""
    for off in table.sites.get('main', {}):
        if off in HOOKS:
            raise ValueError(f'Dev warp: patch at the hooked entry main+{off:#x}')
