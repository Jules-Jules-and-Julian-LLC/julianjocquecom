# Hot spring water that never cools (stale pause cursor + misfiled bottle timer)

STATUS: early draft, being refined (native proof being built in leads/harness-hotwater/).

Read from code so far:
1. The pause cursor keeps last frame's item for one frame when you push up on the top row or down on the bottom row.
2. Filling or emptying a bottle overwrites that remembered item, so for one frame the menu can equip the bottle's
   contents with somebody else's inventory slot.
3. Hot water's 60 second timer is filed under (slot - 18) with no range check, and only ids 0 to 5 are ever counted down.
