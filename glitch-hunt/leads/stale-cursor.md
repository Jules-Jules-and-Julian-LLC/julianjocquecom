# Stale Cursor: how it works, and its sisters (first draft, being refined)

Status: mechanism read from the decompilation (US build of /home/user/zeldaret/mm). Native runs pending.

- Root cause: KaleidoScope_UpdateItemCursor starts from the cached pauseCtx->cursorItem[PAUSE_ITEM] (z_kaleido_item.c:372)
  and skips the re-read from inventory.items[cursorPoint] when the stick is pushed off the top or bottom row
  (536-568 leave moveCursorResult = SPECIAL_POS; 573-577 re-read in every other case), while cursorSlot is always fresh (570, 597).
- Inventory_UpdateBottleItem (z_parameter.c:3222-3234) writes the cached cursorItem on every bottle change, even with the menu closed (3228).
- Equip then stores item id and slot separately (z_kaleido_item.c:650-652), and the next bottle action writes to the wrong slot.
