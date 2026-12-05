# What KotOR.js can teach us

[KotOR.js](https://github.com/KobaltBlu/KotOR.js) is a TypeScript
reimplementation of the Odyssey engine. Like xoreos it is GPL-3.0, so its
logic can be carried over with credit. Much of its newer code reads as if
it came from studying the original executable: comments name the original
functions, and its tests use concrete numbers. Those parts are a good
reference where we have no game data to check against. Its older code
(e.g. `getTalentBest`) is simpler than ours and is not.

Compared against KotOR.js `master` as of 2026-12-05. Paths below are in
`src/` of that repository.

## Already applied

| Area | KotOR.js | Change here |
|---|---|---|
| Container credits | `engine/actions/item-transfer.ts` | Credits items (baseitems `itemtype` 23 / row 57) taken from a container become party gold instead of an inventory item. |
| Kill experience | `engine/module/creature/death-experience.ts` | xptable.2da read by position (row = level − 1, CR n → column n + 1), CR truncated, level from experience, npc.2da rows 9/10 `PercentXP`, rounded up, any hostile death counts. |
| Script natives | `engine/nwscript/NWScriptDefK1.ts` | Confirms `VectorToAngle` 0–360, decimal `StringToInt`, zero `VectorNormalize`. |

## Worth doing next

1. **Corpse loot through body bags** (`engine/module/creature/CreatureDeathCorpseService.ts`,
   `Placeable.spawnBodyBagFrom`, `Placeable` transfer code around `g_i_credits001`).
   - A dead non-party creature spawns a body bag placeable (`bodybag.2da`,
     row from the UTC `BodyBag` or appearance `body_bag`) when it has
     droppable items, equipped or carried, or credits, or when its row has
     `corpse` set.
   - The bag gets only **droppable** items (`Dropable` from the item's
     `ItemList`/`Equip_ItemList` entry, else the UTI's, default 0) plus the
     creature's gold as a `g_i_credits001` stack.
   - Looting goes through the bag. A corpse without one has nothing to loot,
     e.g. the Endar Spire Sith's special one-damage blasters.
   - Here, a corpse opens its whole inventory: non-droppable items
     (creature hides, special weapons) are shown, and equipped items and
     gold are left out. Fixing this needs per-entry droppable flags in
     `Inventory` (saved with the creature) or a separate saved loot inventory.
2. **Pazaak** (`engine/managers/PazaakManager.ts`, `engine/minigames/`).
   KotOR.js plays the real game: a shuffled 40-card main deck (four of each
   1–10) that lasts across sets, four side cards dealt from the player's own
   10-card side deck, opponent decks from `pazaakdecks.2da`, a stepped AI,
   and the TLK set/match messages (32334–32338). It also handles wager limits
   (never more than the player's credits) and the win/loss payout. Ours draws
   uniformly from 1–10, uses invented side decks, and includes KotOR II's
   Flip/Double cards, which KotOR I doesn't have.
3. **Credits sequence** (`engine/games/kotor/menu/MenuCredits.ts`).
   `credits` GUI: each `credits.2da` `Name` strref fades in for 1 s, holds
   until 3 s, then the next; the last section scrolls (interval 305 / list
   height) over the `credits` music; a click ends it.
   `IsCreditSequenceInProgress` reports it. Ours is a no-op.
4. **Game over and revival** (`engine/managers/GameOverManager.ts`).
   Fallen companions get up after 5 s with no hostile (reputation ≤ 10)
   *seeing* the party, scanned once a second. Members more than 40 m from
   the leader are then pulled back into formation. A full party wipe plays
   a slow-motion death fade before the game-over box. Ours revives after
   two calm heartbeats, has no regroup and no slow-motion.
5. **Status summary** (`MenuStatusSummary`, `StatusSummaryManager`,
   `UINotificationManager`). This covers feedback for credits, items and XP
   gained, and the HUD notification icons. We have floating text and the
   message log only.

## Checked and not taken

- **AI talents:** KotOR.js `getTalentBest` returns the lowest `maxCR` and
  ignores the inclusion/exclusion arguments; ours (highest `maxcr` not
  above nCRMax) is the more plausible reading of "best".
- **`Random(n)` with negative n:** KotOR.js returns a negative roll; we
  return 0. Neither is verified.
- **Tutorial windows:** KotOR.js knows the same two K1 mappings (2 → 42,
  0 → 9) that we already use.
