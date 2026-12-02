# Cheats

Turn on **Cheats** in the Game tab of the in-game menu (F1) and a **Cheats** tab appears. It lists the recomp's
built-in cheats, grouped as Adventure, Combat, Items, Item Drops, Weapon Type and Weather, and the cheats of every mod
folder. When there are both, the **Show** row at the top switches between the two lists (it opens on the cheat files);
cheats of both can be on at once. A cheat switched on applies at once and stays on after a restart. Turning **Cheats**
off stops every cheat and hides the tab; the ones chosen come back when it is turned on again (`cheats` in `xcx.ini`).

Cheats change the running game, and the game saves what it finds in memory. Back up your saves first.

## Built-in cheats

For the 2.0.0 update (build `EC4ED46BBC4A9EBB`) the recomp carries the community cheat list for 1.0.2, whose
addresses 2.0.0 keeps: codes by pspmaster, TomSwitch, ranma99vn, Nic87, zzpong and WiduraGoez, collected by Muezaa.
The names were cleaned up for the menu; the codes are unchanged, except four. Max Funds is the recomp's own: it sets
Funds to 99,999,999, the game's cap, once a save is loaded. Items Not Used Up in Battle or Upgrades also skips the two
stores after the count that empty the item's slot when the stack is no larger than the amount used, so a stack of one
(often the case with Skell battle items) stays as well. The list is `tools/data/cheats/EC4ED46BBC4A9EBB.txt`.
The runtime embeds it and every install builds its code cheats into the game, so they need no files and no extra
setup run. Values a cheat set stay where they are when it is switched off.

The other two, Silver Chests Always and Gold Chests Always, let the game roll the chest's color first. A gold or silver
chest draws its gear and key (precious) items from the enemy's row for that color, and a mission target can keep its
key item in one of those rows only. So a chest whose rolled row holds a key item keeps the rolled color, and every
other chest, a bronze one or no chest at all included, gets the cheat's color. With both on, Silver Chests Always
wins.

The button cheats act only while their buttons are held, and their names give the buttons their codes test:

- Hover: hold ZL to stay at the current height; while holding it, each press of B goes up a step and each press of X
  goes down one. Moon Jump lifts while ZR is held.
- Item cheats: open Intel > Inventory and put the cursor on the item (the code notes the item under the cursor).
  Change Item Quantity: hold ZL + ZR and push the right stick up (+1 about 12 times a second) or down; ZL + ZR + R3 + Y
  deletes the item. Augment slots: hold ZL + R3, then Y gives a weapon 6 slots and A gives armor 4; Y and A also do
  what they do on that screen. Custom Augments: hold ZL + ZR + L + R. The slot cheats also clear the item's current
  additional effects. The list shows the new count or slots once the cursor leaves the item and comes back.
- Skell Frame 4 Slots (ZL + L3 + Y) and Skell Model Excavator Lv60 (ZL + L3 + X) act on the Skell frame the cursor
  was last on.

## Cheat files

Cheats come in the Atmosphere text format, in the mods folder (`mods` next to `xcx.exe`, or `XCX_MOD_DIR`):

```
mods/
  My Cheats/
    cheats/
      EC4ED46BBC4A9EBB.txt   cheats for this build of the game
  cheats-enabled.txt         written by the menu: which cheats are on
```

A file has a `[Name]` line per cheat, followed by lines of eight-digit hex words. All opcodes are supported. `{Name}`
marks a master code, which always runs. Sections without code, such as credits, are dropped.

A cheat file is named after the build of the game it is for: the first 16 hex digits of the build ID of `main`. For
the 2.0.0 update that is `EC4ED46BBC4A9EBB`, which the Cheats tab also shows. Files for other builds don't load,
because their addresses point at something else in this one. The 1.0.1 cheats that circulate for this game are in
that group, so their offsets have to be found again in 2.0.0.

Cheats run 12 times a second, as they do under Atmosphere. The cheats of one file share registers within a pass.
Memory region 0 is `main`, and pointers read from the game can be followed as they are. The pause and resume opcodes
(`FF0`, `FF1`) do nothing. The debug log opcode (`FFF`) writes to `logs/xcx.log` when its value changes.

A write to memory that can't be written is skipped and the game keeps running; the cheat's description then says so.

**Reload cheats** reads the files again, for adding or editing a cheat while the game runs.

### Cheats that change code

Most cheats for this game change its code (opcode `04000000` into `main`). On an emulator that works because it runs
the game's ARM code. Here that code was compiled to x86-64 during setup, so the setup builds such cheats into the game
instead: `tools/cheats.py` turns each one into a patch set that the Cheats tab switches on and off while the game runs.

- Put the cheat file in `mods/<name>/cheats/`, then run the setup again (Install or Update). It rebuilds the game with
  the cheats in; that takes a few minutes. A cheat added or edited later shows "needs the setup again" until then.
- Cheats that branch into a code cave (a "MUST BE ON" section that writes code past `main`) are supported: the cave's
  code is built in at the cheat's site, with its own branches (if/else, loops, more than one way back), `adrp`, and a
  call or a jump back out as its last instruction. A cave that ends by calling a function of the build it was written
  for, in place of the call it replaced, calls this build's function instead (Max Arts and Skills).
- Button cheats (`8` opcode around the code writes) act only while their buttons are held. A cheat that waits for
  L + R + ZL + ZR together (Custom Augments) gets them: while it is switched on, holding the four does not open the
  Quit Game prompt, which would keep them from the game and the cheats.
- Cheats that mix code changes with other opcodes (button conditions, data the cave and the cheat share, such as
  Hover or the item cheats) run in the interpreter, which keeps their code changes aside: each state of the
  code they can write is a patch set, and the one that matches what the cheat last wrote is on.
- A cheat the setup can't build in shows as unavailable, with the reason: a call in the middle of a cave, or code
  changes with too many states.
- Two cheats of one file that change the same instruction, each with its own words (Infinite HP and Infinite TP both
  branch into one code cave and fill in their own store there), get a combination set too: while both are on, it runs
  the cave with both changes. Cheats whose changes disagree on a word (Damage Dealt x4 and x16) don't combine: the
  first one in the file wins. Cheats of two different files never combine.
- The setup lists what it built in `build-cache/cheats.status` next to `xcx.exe`.

The 1.0.2 cheats work on 2.0.0: their addresses are the same. Rename the file to `EC4ED46BBC4A9EBB.txt`.

## Checks

`xcx.exe --probe-cheats` runs the format and the interpreter against a buffer and needs no game files.
