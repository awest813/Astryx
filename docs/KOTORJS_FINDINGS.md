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
| Corpse loot | `engine/module/creature/CreatureDeathCorpseService.ts`, `Placeable` transfer code | A destroyable dead creature outside the party offers only droppable items (entry `Dropable`, else the UTI's, else not), carried and equipped, plus its UTC `Gold`. No body bag model is spawned; the corpse is used instead. What creatures carry is saved with the area. |
| Pazaak | `engine/managers/PazaakManager.ts`, `engine/minigames/`, `MenuPazaakGame.ts` | Shuffled 40-card main deck across sets, four side cards dealt from the side deck, the player always opens, one side card a turn, bust checked at the end of the turn, auto-stand on 20 or nine cards, no full-board win (KotOR II only), the stepped opponent AI, `pazaakdecks.2da` decks, set/match messages and sounds, the wager capped at the player's credits. KotOR II's Flip/Double cards are gone. No setup or wager screen yet. |
| Credits | `engine/games/kotor/menu/MenuCredits.ts` | `StartCreditSequence` rolls the `credits` GUI: each `credits.2da` `Name` section fades in 1 s, holds until 3 s, fades out, the next follows at 2 s; the last scrolls all sections (305 / list height seconds a line) over the `credits` music; a click ends it. `IsCreditSequenceInProgress` reports it. |
| Script natives | `engine/nwscript/NWScriptDefK1.ts` | Confirms `VectorToAngle` 0–360, decimal `StringToInt`, zero `VectorNormalize`. |

## Worth doing next

1. **Game over and revival** (`engine/managers/GameOverManager.ts`).
   Fallen companions get up after 5 s with no hostile (reputation ≤ 10)
   *seeing* the party, scanned once a second. Members more than 40 m from
   the leader are then pulled back into formation. A full party wipe plays
   a slow-motion death fade before the game-over box. Ours revives after
   two calm heartbeats, has no regroup and no slow-motion.
2. **Status summary** (`MenuStatusSummary`, `StatusSummaryManager`,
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
