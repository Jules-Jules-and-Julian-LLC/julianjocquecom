# Damage overwrite (spin attack + poured spring water): cause and sister glitches

STATUS: early draft, being refined (native proof not run yet).

Short version of the cause (from reading the code): it is a stale pointer, not a sword-table bug.
1. The spin wave is its own actor, EnMThunder. When its cylinder touches the boulder, the boulder stores a POINTER to
   the wave's collider element (`acHitElem`), not a copy of its damage flags.
2. Using a bottle sets PLAYER_STATE1_10000000, which freezes the boulder (PROP) but not the wave (ITEMACTION).
3. The wave dies and its 0x1D0-byte heap block is freed while the boulder still holds the pointer.
4. The poured water, ObjAqua (0x1A0 bytes), is the next allocation that fits, so it lands on the same address. Its
   collider sits at the same offset (0x144) and its attack flags are 0xF7CFFFFF, i.e. nearly every damage type.
5. When the bottle animation ends the boulder unfreezes, follows the pointer and reads bit 31 = powder keg.
