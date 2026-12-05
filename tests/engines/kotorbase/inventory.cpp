/* xoreos - A reimplementation of BioWare's Aurora engine
 *
 * xoreos is the legal property of its developers, whose names
 * can be found in the AUTHORS file distributed with this source
 * distribution.
 *
 * xoreos is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 3
 * of the License, or (at your option) any later version.
 *
 * xoreos is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with xoreos. If not, see <http://www.gnu.org/licenses/>.
 */

/** @file
 *  Unit tests for KotORBase::Inventory — item add/remove/query operations.
 *
 *  These tests exercise the pure data logic of the Inventory class without
 *  requiring any live game data (GFF files, models, etc.).  They guard the
 *  milestone-critical inventory path used during footlocker looting and the
 *  ActionPickUpItem executor.
 */

#include "gtest/gtest.h"

#include "src/engines/kotorbase/creature.h"
#include "src/engines/kotorbase/inventory.h"
#include "src/engines/kotorbase/itemactions.h"

using Engines::KotORBase::Creature;
using Engines::KotORBase::Inventory;
using Engines::KotORBase::dropInventoryItem;

namespace {

class TestCreature : public Creature {
public:
	TestCreature() : Creature() {}

protected:
	void getPartModelsPC(Creature::PartModels &parts, uint32_t state, uint8_t textureVariation) override {
		(void)parts;
		(void)state;
		(void)textureVariation;
	}
};

} // End of anonymous namespace

// ---------------------------------------------------------------------------
// Initial state
// ---------------------------------------------------------------------------

GTEST_TEST(KotORInventory, defaultIsEmpty) {
	Inventory inv;
	EXPECT_TRUE(inv.getItems().empty());
}

GTEST_TEST(KotORInventory, hasItemReturnsFalseOnEmpty) {
	Inventory inv;
	EXPECT_FALSE(inv.hasItem("g_i_boots01"));
}

// ---------------------------------------------------------------------------
// addItem
// ---------------------------------------------------------------------------

GTEST_TEST(KotORInventory, addSingleItem) {
	Inventory inv;
	inv.addItem("g_i_boots01");

	EXPECT_TRUE(inv.hasItem("g_i_boots01"));
	EXPECT_EQ(inv.getItems().at("g_i_boots01").count, 1);
}

GTEST_TEST(KotORInventory, addItemWithExplicitCount) {
	Inventory inv;
	inv.addItem("medpac", 3);

	EXPECT_TRUE(inv.hasItem("medpac"));
	EXPECT_EQ(inv.getItems().at("medpac").count, 3);
}

GTEST_TEST(KotORInventory, addItemStacksOnDuplicate) {
	Inventory inv;
	inv.addItem("medpac");
	inv.addItem("medpac");

	EXPECT_EQ(inv.getItems().at("medpac").count, 2);
}

GTEST_TEST(KotORInventory, addMultipleStacksAndCount) {
	Inventory inv;
	inv.addItem("medpac", 2);
	inv.addItem("medpac", 3);

	EXPECT_EQ(inv.getItems().at("medpac").count, 5);
}

GTEST_TEST(KotORInventory, addDifferentItemsAreIndependent) {
	Inventory inv;
	inv.addItem("g_i_boots01");
	inv.addItem("g_i_glove01");

	EXPECT_TRUE(inv.hasItem("g_i_boots01"));
	EXPECT_TRUE(inv.hasItem("g_i_glove01"));
	EXPECT_EQ(inv.getItems().size(), (size_t)2);
}

GTEST_TEST(KotORInventory, addEmptyTagIsNoOp) {
	Inventory inv;
	inv.addItem("");  // should not assert or modify state

	EXPECT_TRUE(inv.getItems().empty());
}

// ---------------------------------------------------------------------------
// removeItem
// ---------------------------------------------------------------------------

GTEST_TEST(KotORInventory, removeLastCopyErasesEntry) {
	Inventory inv;
	inv.addItem("medpac");
	inv.removeItem("medpac");

	EXPECT_FALSE(inv.hasItem("medpac"));
	EXPECT_TRUE(inv.getItems().empty());
}

GTEST_TEST(KotORInventory, removeReducesCount) {
	Inventory inv;
	inv.addItem("medpac", 5);
	inv.removeItem("medpac", 2);

	EXPECT_EQ(inv.getItems().at("medpac").count, 3);
}

GTEST_TEST(KotORInventory, removeExactCountErasesEntry) {
	Inventory inv;
	inv.addItem("medpac", 3);
	inv.removeItem("medpac", 3);

	EXPECT_FALSE(inv.hasItem("medpac"));
}

GTEST_TEST(KotORInventory, removeMoreThanPresentErasesEntry) {
	// Removing more than the count erases the entry rather than going negative.
	Inventory inv;
	inv.addItem("medpac", 2);
	inv.removeItem("medpac", 10);

	EXPECT_FALSE(inv.hasItem("medpac"));
}

GTEST_TEST(KotORInventory, removeAbsentItemIsNoOp) {
	Inventory inv;
	inv.addItem("g_i_boots01");
	inv.removeItem("other_item");

	EXPECT_TRUE(inv.hasItem("g_i_boots01"));
	EXPECT_EQ(inv.getItems().size(), (size_t)1);
}

GTEST_TEST(KotORInventory, removeEmptyTagIsNoOp) {
	Inventory inv;
	inv.addItem("g_i_boots01");
	inv.removeItem("");

	EXPECT_EQ(inv.getItems().size(), (size_t)1);
}

// ---------------------------------------------------------------------------
// removeAllItems
// ---------------------------------------------------------------------------

GTEST_TEST(KotORInventory, removeAllClearsInventory) {
	Inventory inv;
	inv.addItem("g_i_boots01");
	inv.addItem("medpac", 3);
	inv.removeAllItems();

	EXPECT_TRUE(inv.getItems().empty());
}

// ---------------------------------------------------------------------------
// ItemGroup tag field
// ---------------------------------------------------------------------------

GTEST_TEST(KotORInventory, itemGroupTagMatchesKey) {
	Inventory inv;
	inv.addItem("g_i_boots01");

	const auto &group = inv.getItems().at("g_i_boots01");
	EXPECT_EQ(group.tag, Common::UString("g_i_boots01"));
}

// ---------------------------------------------------------------------------
// Assignment operator
// ---------------------------------------------------------------------------

GTEST_TEST(KotORInventory, assignmentCopiesItems) {
	Inventory src;
	src.addItem("medpac", 2);
	src.addItem("g_i_boots01");

	Inventory dst;
	dst = src;

	EXPECT_TRUE(dst.hasItem("medpac"));
	EXPECT_EQ(dst.getItems().at("medpac").count, 2);
	EXPECT_TRUE(dst.hasItem("g_i_boots01"));
}

GTEST_TEST(KotORItemActions, dropInventoryItemRemovesStack) {
	TestCreature creature;
	creature.getCreatureInfo().addInventoryItem("medpac", 2);

	const auto result = dropInventoryItem(creature, "medpac", 1);
	EXPECT_TRUE(result.success);
	EXPECT_EQ(creature.getInventory().getItems().at("medpac").count, 1);
}

GTEST_TEST(KotORItemActions, dropAbsentItemFails) {
	TestCreature creature;
	const auto result = dropInventoryItem(creature, "missing_item", 1);
	EXPECT_FALSE(result.success);
}

GTEST_TEST(KotORInventory, assignmentIsIndependent) {
	// Modifying the copy must not affect the original
	Inventory src;
	src.addItem("medpac", 2);

	Inventory dst;
	dst = src;
	dst.removeAllItems();

	EXPECT_TRUE(src.hasItem("medpac"));
}

GTEST_TEST(KotORInventory, takeItemsMovesItems) {
	Inventory container, party;
	container.addItem("medpac", 3);

	EXPECT_EQ(takeInventoryItems(container, party, "medpac", 3), 3);
	EXPECT_FALSE(container.hasItem("medpac"));
	EXPECT_EQ(party.getItems().at("medpac").count, 3);
	EXPECT_EQ(party.getGold(), 0u);
}

GTEST_TEST(KotORInventory, takeCreditsGivesGold) {
	// Credits in a container become party gold, not an inventory item.
	Inventory container, party;
	party.setGold(10);
	container.addItem("g_i_credits002", 2);

	EXPECT_EQ(takeInventoryItems(container, party, "g_i_credits002", 2, 25), 2);
	EXPECT_FALSE(container.hasItem("g_i_credits002"));
	EXPECT_FALSE(party.hasItem("g_i_credits002"));
	EXPECT_EQ(party.getGold(), 60u);
}

GTEST_TEST(KotORInventory, takeAbsentCreditsGivesNothing) {
	Inventory container, party;

	EXPECT_EQ(takeInventoryItems(container, party, "g_i_credits002", 1, 25), 0);
	EXPECT_EQ(party.getGold(), 0u);
}

// ---------------------------------------------------------------------------
// Corpse loot (droppable items and gold, as KotOR.js' body bags)
// ---------------------------------------------------------------------------

namespace {

using Engines::KotORBase::InventorySlot;
using Engines::KotORBase::kInventorySlotBody;
using Engines::KotORBase::kInventorySlotRightWeapon;

/** A dead creature carrying a medpac (droppable), a creature hide (not),
 *  wearing droppable armour and a non-droppable blaster, with 40 credits. */
void makeCorpse(TestCreature &corpse) {
	auto &info = corpse.getCreatureInfo();
	info.addInventoryItem("g_i_medpac01", 2);
	info.addInventoryItem("g_i_crhide001");
	info.equipItem("g_a_class4001", kInventorySlotBody);
	info.equipItem("g_w_sithblstr", kInventorySlotRightWeapon);
	info.getInventory().setGold(40);

	info.setItemDroppable("g_i_medpac01", true);
	info.setItemDroppable("g_i_crhide001", false);
	info.setItemDroppable("g_a_class4001", true);
	info.setItemDroppable("g_w_sithblstr", false);

	corpse.setCurrentHitPoints(0);
	corpse.handleDeath();
}

} // End of anonymous namespace

GTEST_TEST(KotORCorpseLoot, collectsDroppableItemsAndGold) {
	TestCreature corpse;
	makeCorpse(corpse);

	const Inventory loot = corpse.buildLoot();
	EXPECT_EQ(loot.getItems().size(), 2u);
	EXPECT_EQ(loot.getItems().at("g_i_medpac01").count, 2);
	EXPECT_EQ(loot.getItems().at("g_a_class4001").count, 1); // Equipped
	EXPECT_FALSE(loot.hasItem("g_i_crhide001"));
	EXPECT_FALSE(loot.hasItem("g_w_sithblstr"));
	EXPECT_EQ(loot.getGold(), 40u);
	EXPECT_TRUE(corpse.hasLoot());
}

GTEST_TEST(KotORCorpseLoot, onlyDestroyableCorpsesHaveLoot) {
	TestCreature living;
	living.getCreatureInfo().addInventoryItem("g_i_medpac01");
	living.getCreatureInfo().setItemDroppable("g_i_medpac01", true);
	living.setMaxHitPoints(10);
	living.setCurrentHitPoints(10);
	EXPECT_FALSE(living.hasLoot());

	TestCreature kept;
	makeCorpse(kept);
	kept.setDestroyable(false, true, true);
	EXPECT_FALSE(kept.hasLoot());

	TestCreature nothing;
	nothing.getCreatureInfo().addInventoryItem("g_i_crhide001");
	nothing.getCreatureInfo().setItemDroppable("g_i_crhide001", false);
	nothing.setCurrentHitPoints(0);
	nothing.handleDeath();
	EXPECT_FALSE(nothing.hasLoot());
}

GTEST_TEST(KotORCorpseLoot, takingEverythingLeavesTheRest) {
	TestCreature corpse;
	makeCorpse(corpse);

	const Inventory before = corpse.buildLoot();
	Inventory after = before;
	after.removeAllItems(); // Take all, gold included

	corpse.applyLootChanges(before, after);

	const auto &info = corpse.getCreatureInfo();
	EXPECT_FALSE(info.getInventory().hasItem("g_i_medpac01"));
	EXPECT_TRUE(info.getInventory().hasItem("g_i_crhide001"));      // Scripts still see it
	EXPECT_FALSE(info.isInventorySlotEquipped(kInventorySlotBody));
	EXPECT_TRUE(info.isInventorySlotEquipped(kInventorySlotRightWeapon));
	EXPECT_EQ(info.getInventory().getGold(), 0u);
	EXPECT_FALSE(corpse.hasLoot());
}

GTEST_TEST(KotORCorpseLoot, partialTakeAndGive) {
	TestCreature corpse;
	makeCorpse(corpse);

	const Inventory before = corpse.buildLoot();
	Inventory after = before;
	after.removeItem("g_i_medpac01", 1);
	after.addItem("g_i_adrnaline001"); // Given in "Give Items" mode

	corpse.applyLootChanges(before, after);

	const auto &info = corpse.getCreatureInfo();
	EXPECT_EQ(info.getInventory().getItems().at("g_i_medpac01").count, 1);
	EXPECT_TRUE(info.isInventorySlotEquipped(kInventorySlotBody));
	EXPECT_EQ(info.getInventory().getGold(), 40u);

	// What was given can be taken back.
	const Inventory again = corpse.buildLoot();
	EXPECT_TRUE(again.hasItem("g_i_adrnaline001"));
	EXPECT_EQ(again.getItems().at("g_i_medpac01").count, 1);
}

GTEST_TEST(KotORCorpseLoot, inventoryChanges) {
	Inventory before, after;
	before.addItem("a", 3);
	before.addItem("b", 1);
	after.addItem("a", 1);
	after.addItem("c", 2);

	const auto changes = Engines::KotORBase::inventoryChanges(before, after);
	EXPECT_EQ(changes.size(), 3u);
	EXPECT_EQ(changes.at("a"), -2);
	EXPECT_EQ(changes.at("b"), -1);
	EXPECT_EQ(changes.at("c"), 2);
	EXPECT_TRUE(Engines::KotORBase::inventoryChanges(before, before).empty());
}
