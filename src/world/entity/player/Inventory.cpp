#include "Inventory.h"
#include "../../level/material/Material.h"
#include "../../level/tile/QuartzBlockTile.h"
#include "../../level/tile/TreeTile.h"
#include "../../level/tile/StoneSlabTile.h"
#include "../../item/DyePowderItem.h"
#include "../../item/crafting/Recipe.h"
#include "../../item/CoalItem.h"
#include "../../level/tile/SandStoneTile.h"

Inventory::Inventory( Player* player, bool creativeMode )
:   super(	36 + Inventory::MAX_SELECTION_SIZE,
			MAX_SELECTION_SIZE,
			ContainerType::INVENTORY,
			creativeMode),
	player(player),
	selected(0)
{
	setupDefault();
	if (!_isCreative) compressLinkedSlotList(0);
}

Inventory::~Inventory() {
	for (size_t i = 0; i < _stashItems.size(); ++i) delete _stashItems[i];
}

void Inventory::swapSurvival() {
	const int base = 36 + MAX_SELECTION_SIZE;
	if (_stashItems.empty()) {
		_stashItems.assign(base, (ItemInstance*)NULL);
		_stashLinks.assign(MAX_SELECTION_SIZE, -1);
	}
	items.swap(_stashItems);
	for (int i = 0; i < MAX_SELECTION_SIZE; ++i)
		std::swap(linkedSlots[i].inventorySlot, _stashLinks[i]);
	numTotalSlots = (int)items.size();
}

void Inventory::setCreative(bool creative) {
	if (creative == _isCreative) return;
	_creativeHotbar = -1;
	if (creative) {
		swapSurvival();                 // 生存内容进 stash，items 换成暂存区
		for (size_t i = 0; i < items.size(); ++i) delete items[i];
		items.assign(36 + MAX_SELECTION_SIZE, (ItemInstance*)NULL);
		numTotalSlots = (int)items.size();
		_isCreative = true;
		setupDefault();
	} else {
		for (size_t i = 0; i < items.size(); ++i) { delete items[i]; items[i] = NULL; }
		swapSurvival();                 // 取回生存内容
		_isCreative = false;
	}
	selected = 0;
}

bool Inventory::sameItem(const ItemInstance* a, const ItemInstance* b) {
	return a && b && a->id == b->id && a->getAuxValue() == b->getAuxValue();
}

void Inventory::prepareHotbar(int count) {
	if (count < 1 || count > MAX_SELECTION_SIZE) count = MAX_SELECTION_SIZE;
	_hotbarCount = count;
	const int first = MAX_SELECTION_SIZE;

	if (_isCreative) {
		if (_creativeHotbar < 0) {          // 在清单后面追加独立的快捷栏格子
			const int start = (int)items.size();
			std::vector<ItemInstance*> copies(MAX_SELECTION_SIZE, (ItemInstance*)NULL);
			for (int i = 0; i < MAX_SELECTION_SIZE; ++i)
				if (ItemInstance* linked = getLinked(i)) copies[i] = new ItemInstance(*linked);
			items.insert(items.end(), copies.begin(), copies.end());
			numTotalSlots = (int)items.size();
			_creativeHotbar = start;
		}
	} else {
		// 快捷栏内容排到最前面的 count 格，其余依次往后
		std::vector<ItemInstance*> hot(count, (ItemInstance*)NULL), rest;
		std::vector<bool> used(items.size(), false);
		for (int i = 0; i < count; ++i) {
			const int s = linkedSlots[i].inventorySlot;
			if (s >= first && s < (int)items.size() && !used[s]) { hot[i] = items[s]; used[s] = true; }
		}
		for (int s = first; s < (int)items.size(); ++s)
			if (!used[s] && items[s]) rest.push_back(items[s]);

		std::vector<ItemInstance*> out(items.size(), (ItemInstance*)NULL);
		for (int i = 0; i < count; ++i) out[first + i] = hot[i];
		size_t r = 0;
		for (int s = first + count; s < (int)out.size() && r < rest.size(); ++s) out[s] = rest[r++];
		for (int s = first; s < first + count && r < rest.size(); ++s)
			if (!out[s]) out[s] = rest[r++];
		items.swap(out);
	}
	for (int i = 0; i < MAX_SELECTION_SIZE; ++i)
		linkedSlots[i].inventorySlot = i < count ? hotbarSlot(i) : -1;
	if (selected >= count) selected = 0;
}

int Inventory::hotbarSlot(int i) const {
	return (_isCreative ? _creativeHotbar : (int)MAX_SELECTION_SIZE) + i;
}

bool Inventory::isHotbarSlot(int slot) const {
	const int first = hotbarSlot(0);
	return slot >= first && slot < first + _hotbarCount;
}

void Inventory::clickSlot(int slot, ItemInstance*& cursor, bool secondary) {
	if (slot < MAX_SELECTION_SIZE || slot >= (int)items.size()) return;
	clickStack(items[slot], cursor, secondary);
}

void Inventory::clickStack(ItemInstance*& here, ItemInstance*& cursor, bool secondary) {
	if (!cursor) {
		if (!here) return;
		if (secondary && here->count > 1) {          // 拿起一半（向上取整）
			cursor = new ItemInstance(*here);
			cursor->count = (here->count + 1) / 2;
			here->count -= cursor->count;
		} else {
			cursor = here;
			here = NULL;
		}
		return;
	}
	if (!here) {
		if (secondary && cursor->count > 1) {        // 放下一个
			here = new ItemInstance(*cursor);
			here->count = 1;
			--cursor->count;
		} else {
			here = cursor;
			cursor = NULL;
		}
		return;
	}
	if (sameItem(here, cursor) && here->getMaxStackSize() > 1) {   // 合并
		int move = here->getMaxStackSize() - here->count;
		if (move > cursor->count) move = cursor->count;
		if (secondary && move > 1) move = 1;
		if (move > 0) {
			here->count += move;
			cursor->count -= move;
		}
		if (cursor->count <= 0) { delete cursor; cursor = NULL; }
		return;
	}
	std::swap(here, cursor);
}

void Inventory::quickMove(int slot) {
	if (slot < MAX_SELECTION_SIZE || slot >= (int)items.size() || !items[slot]) return;
	const bool fromHotbar = isHotbarSlot(slot);
	const int from = fromHotbar ? hotbarSlot(_hotbarCount) : hotbarSlot(0);
	const int to = fromHotbar ? (int)items.size() : hotbarSlot(0) + _hotbarCount;
	ItemInstance*& source = items[slot];
	// 先合并到同类堆叠，再找空格
	for (int s = from; s < to && source; ++s) {
		ItemInstance* target = items[s];
		if (!sameItem(target, source)) continue;
		int move = target->getMaxStackSize() - target->count;
		if (move > source->count) move = source->count;
		if (move <= 0) continue;
		target->count += move;
		source->count -= move;
		if (source->count <= 0) { delete source; source = NULL; }
	}
	for (int s = from; s < to && source; ++s)
		if (!items[s]) { items[s] = source; source = NULL; }
}

ListTag* Inventory::saveCreativeHotbar(ListTag* listTag) {
	if (!_isCreative || _creativeHotbar < 0) return listTag;
	for (int i = 0; i < MAX_SELECTION_SIZE; ++i) {
		ItemInstance* item = items[_creativeHotbar + i];
		if (!item) continue;
		CompoundTag* tag = new CompoundTag();
		tag->putByte("Slot", (char)i);
		item->save(tag);
		listTag->add(tag);
	}
	return listTag;
}

void Inventory::loadCreativeHotbar(ListTag* listTag) {
	if (!_isCreative || _creativeHotbar < 0) return;
	for (int i = 0; i < listTag->size(); ++i) {
		CompoundTag* tag = (CompoundTag*)listTag->get(i);
		const int slot = tag->getByte("Slot");
		if (slot < 0 || slot >= MAX_SELECTION_SIZE) continue;
		ItemInstance* item = ItemInstance::fromTag(tag);
		if (!item) continue;
		delete items[_creativeHotbar + slot];
		items[_creativeHotbar + slot] = item;
		linkedSlots[slot].inventorySlot = _creativeHotbar + slot;
	}
}

ListTag* Inventory::save(ListTag* listTag) {
	if (!_isCreative) return super::save(listTag);
	swapSurvival();
	_isCreative = false;
	super::save(listTag);
	_isCreative = true;
	swapSurvival();
	return listTag;
}

void Inventory::load(ListTag* inventoryList) {
	if (!_isCreative) { super::load(inventoryList); return; }
	swapSurvival();
	_isCreative = false;
	super::load(inventoryList);
	_isCreative = true;
	swapSurvival();
}

ItemInstance* Inventory::getSelected() {
	return getLinked(selected);
}

void Inventory::selectSlot( int slot ) {
	if (slot < MAX_SELECTION_SIZE && slot >= 0)
		selected = slot;
}

bool Inventory::moveToSelectedSlot( int inventorySlot, bool propagate ) {
	return linkSlot(selected, inventorySlot, propagate);
}

int Inventory::getSelectionSize() {
	return MAX_SELECTION_SIZE;
}

void Inventory::setupDefault() {
	_creativeHotbar = -1;
	clearInventory();
	int Sel[MAX_SELECTION_SIZE] = {0};

#ifdef DEMO_MODE
	if (_isCreative) {
		Sel[0] = addItem(new ItemInstance(Item::shovel_stone));
		addItem(new ItemInstance(Item::pickAxe_stone));
		addItem(new ItemInstance(Item::hatchet_stone));
		addItem(new ItemInstance((Item*)Item::shears));
		addItem(new ItemInstance(Tile::ladder));
		Sel[3] = addItem(new ItemInstance(Tile::torch));
		addItem(new ItemInstance(Item::door_wood));

		Sel[4] = addItem(new ItemInstance(Tile::stoneBrick));
		Sel[5] = addItem(new ItemInstance(Tile::wood));
		Sel[2] = addItem(new ItemInstance(Tile::redBrick));
		Sel[1] = addItem(new ItemInstance(Tile::dirt));
		addItem(new ItemInstance(Tile::sandStone));
		addItem(new ItemInstance(Tile::gravel));
		addItem(new ItemInstance(Tile::rock));
		addItem(new ItemInstance(Tile::sand));
		//addItem(new ItemInstance(Tile::clay));

		addItem(new ItemInstance(Tile::cloth, 1, 15));
		addItem(new ItemInstance(Tile::cloth, 1, 14));
		addItem(new ItemInstance(Tile::cloth, 1, 13));
		Sel[7] = addItem(new ItemInstance(Tile::cloth, 1, 12));
		addItem(new ItemInstance(Tile::cloth, 1, 11));
		addItem(new ItemInstance(Tile::cloth, 1, 10));
		Sel[8] = addItem(new ItemInstance(Tile::cloth, 1, 9));
		addItem(new ItemInstance(Tile::cloth, 1, 8));
		Sel[6] = addItem(new ItemInstance(Tile::glass));
		addItem(new ItemInstance(Tile::thinGlass));
		addItem(new ItemInstance(Tile::stairs_stone));
        addItem(new ItemInstance(Tile::bookshelf));
        addItem(new ItemInstance(Tile::workBench));
		addItem(new ItemInstance(Tile::chest));
		addItem(new ItemInstance(Tile::furnace));

		addItem(new ItemInstance(((Tile*)Tile::flower)));
		addItem(new ItemInstance(Tile::cactus));

		//
		// Those below are inactive due to demo
		//
		addItem(new ItemInstance(Item::sword_stone));
		addItem(new ItemInstance(Tile::treeTrunk, 1, 0));
		addItem(new ItemInstance(Tile::treeTrunk, 1, 1));
		addItem(new ItemInstance(Tile::treeTrunk, 1, 2));
		addItem(new ItemInstance(Tile::fence));
		addItem(new ItemInstance(Tile::fenceGate));
		addItem(new ItemInstance(Item::reeds));
		addItem(new ItemInstance(((Tile*)Tile::rose)));
		addItem(new ItemInstance(((Tile*)Tile::mushroom2)));
		addItem(new ItemInstance(((Tile*)Tile::mushroom1)));
		addItem(new ItemInstance(Tile::cloth, 1, 7));
		addItem(new ItemInstance(Tile::cloth, 1, 6));
		addItem(new ItemInstance(Tile::cloth, 1, 5));
		addItem(new ItemInstance(Tile::cloth, 1, 4));
		addItem(new ItemInstance(Tile::cloth, 1, 3));
		addItem(new ItemInstance(Tile::stairs_wood));
		addItem(new ItemInstance(Tile::goldBlock));
		addItem(new ItemInstance(Tile::ironBlock));
		addItem(new ItemInstance(Tile::emeraldBlock));
		addItem(new ItemInstance(Tile::lapisBlock));
		addItem(new ItemInstance(Tile::obsidian));
		addItem(new ItemInstance((Tile*)Tile::leaves, 1, 0));
		addItem(new ItemInstance((Tile*)Tile::leaves, 1, 1));
		addItem(new ItemInstance((Tile*)Tile::leaves, 1, 2));
		addItem(new ItemInstance(Tile::stoneSlabHalf));
	} else {
#if defined(WIN32)
		// Survival
		addItem(new ItemInstance((Item*)Item::shears));
		addItem(new ItemInstance(Tile::redBrick));
		addItem(new ItemInstance(Tile::glass));
#endif
	}
#else
	if (_isCreative) {
		// Blocks
		Sel[1] = addItem(new ItemInstance(Tile::stoneBrick));
		addItem(new ItemInstance(Tile::stoneBrickSmooth, 1, 0));
		addItem(new ItemInstance(Tile::stoneBrickSmooth, 1, 1));
		addItem(new ItemInstance(Tile::stoneBrickSmooth, 1, 2));
		addItem(new ItemInstance(Tile::mossStone));
		Sel[5] =  addItem(new ItemInstance(Tile::wood));
		Sel[2] = addItem(new ItemInstance(Tile::redBrick));

#ifdef RPI
		Sel[3] = addItem(new ItemInstance(Tile::rock));
#else
		Sel[0] = addItem(new ItemInstance(Tile::rock));
#endif
		Sel[4] = addItem(new ItemInstance(Tile::dirt));
		addItem(new ItemInstance(Tile::grass));
		addItem(new ItemInstance(Tile::clay));
		addItem(new ItemInstance(Tile::sandStone, 1, 0));
		addItem(new ItemInstance(Tile::sandStone, 1, 1));
		addItem(new ItemInstance(Tile::sandStone, 1, 2));
		addItem(new ItemInstance(Tile::sand));
		addItem(new ItemInstance(Tile::gravel));
		
		Sel[7] = addItem(new ItemInstance(Tile::treeTrunk, 1, 0));
		addItem(new ItemInstance(Tile::treeTrunk, 1, 1));
		addItem(new ItemInstance(Tile::treeTrunk, 1, 2));
		addItem(new ItemInstance(Tile::netherBrick));
		addItem(new ItemInstance(Tile::netherrack));
		addItem(new ItemInstance(Tile::stairs_stone));
		addItem(new ItemInstance(Tile::stairs_wood));
		Sel[6] = addItem(new ItemInstance(Tile::stairs_brick));
		addItem(new ItemInstance(Tile::stairs_sandStone));
		addItem(new ItemInstance(Tile::stairs_stoneBrickSmooth));
		addItem(new ItemInstance(Tile::stairs_netherBricks));
		addItem(new ItemInstance(Tile::stairs_quartz));
		addItem(new ItemInstance(Tile::stoneSlabHalf, 1, StoneSlabTile::STONE_SLAB));
		addItem(new ItemInstance(Tile::stoneSlabHalf, 1, StoneSlabTile::COBBLESTONE_SLAB));
		addItem(new ItemInstance(Tile::stoneSlabHalf, 1, StoneSlabTile::WOOD_SLAB));
		addItem(new ItemInstance(Tile::stoneSlabHalf, 1, StoneSlabTile::BRICK_SLAB));
		addItem(new ItemInstance(Tile::stoneSlabHalf, 1, StoneSlabTile::SAND_SLAB));
		addItem(new ItemInstance(Tile::stoneSlabHalf, 1, StoneSlabTile::SMOOTHBRICK_SLAB));

		addItem(new ItemInstance(Tile::quartzBlock, 1, QuartzBlockTile::TYPE_DEFAULT));
		addItem(new ItemInstance(Tile::quartzBlock, 1, QuartzBlockTile::TYPE_LINES));
		addItem(new ItemInstance(Tile::quartzBlock, 1, QuartzBlockTile::TYPE_CHISELED));

		// 末地传送门
		addItem(new ItemInstance(Tile::endPortalFrame));
		addItem(new ItemInstance(Item::eyeOfEnder));

		// Him 祭坛材料与生物蛋
		addItem(new ItemInstance(Tile::redstoneTorch));
		addItem(new ItemInstance(Tile::netherrack));
		addItem(new ItemInstance(Item::himEgg));
		addItem(new ItemInstance(Item::enderPearl));
		addItem(new ItemInstance(Item::redstoneDust));
		addItem(new ItemInstance(Item::blazeRod));
		addItem(new ItemInstance(Item::blazePowder));

		
		
		// Ores
		addItem(new ItemInstance(Tile::coalOre));
		addItem(new ItemInstance(Tile::ironOre));
		addItem(new ItemInstance(Tile::goldOre));
		addItem(new ItemInstance(Tile::emeraldOre));
		addItem(new ItemInstance(Tile::lapisOre));
		addItem(new ItemInstance(Tile::redStoneOre));

		addItem(new ItemInstance(Tile::goldBlock));
		addItem(new ItemInstance(Tile::ironBlock));
		addItem(new ItemInstance(Tile::emeraldBlock));
		addItem(new ItemInstance(Tile::lapisBlock));
		addItem(new ItemInstance(Tile::obsidian));
		addItem(new ItemInstance(Tile::snow));
		addItem(new ItemInstance(Tile::glass));
        addItem(new ItemInstance(Tile::lightGem));

		addItem(new ItemInstance(Tile::netherReactor));
		
		addItem(new ItemInstance(Tile::cloth, 1, 0));
		addItem(new ItemInstance(Tile::cloth, 1, 7));
		addItem(new ItemInstance(Tile::cloth, 1, 6));
		addItem(new ItemInstance(Tile::cloth, 1, 5));
		addItem(new ItemInstance(Tile::cloth, 1, 4));
		addItem(new ItemInstance(Tile::cloth, 1, 3));
		addItem(new ItemInstance(Tile::cloth, 1, 2));
		addItem(new ItemInstance(Tile::cloth, 1, 1));

		addItem(new ItemInstance(Tile::cloth, 1, 15));
		addItem(new ItemInstance(Tile::cloth, 1, 14));
		addItem(new ItemInstance(Tile::cloth, 1, 13));
		addItem(new ItemInstance(Tile::cloth, 1, 12));
		addItem(new ItemInstance(Tile::cloth, 1, 11));
		addItem(new ItemInstance(Tile::cloth, 1, 10));
		addItem(new ItemInstance(Tile::cloth, 1, 9));
		addItem(new ItemInstance(Tile::cloth, 1, 8));
		addItem(new ItemInstance(Tile::ladder));
#ifdef RPI
		addItem(new ItemInstance(Tile::torch));
#else
		Sel[3] = addItem(new ItemInstance(Tile::torch));
#endif
		addItem(new ItemInstance(Tile::thinGlass));

		addItem(new ItemInstance(Item::door_wood));
		addItem(new ItemInstance(Tile::trapdoor));
		addItem(new ItemInstance(Tile::fence));
		addItem(new ItemInstance(Tile::fenceGate));

		addItem(new ItemInstance(Item::bed));
		addItem(new ItemInstance(Tile::bookshelf));
		addItem(new ItemInstance(Item::painting));
		addItem(new ItemInstance(Tile::workBench));
		addItem(new ItemInstance(Tile::stonecutterBench));
		addItem(new ItemInstance(Tile::chest));
		addItem(new ItemInstance(Tile::furnace));
		addItem(new ItemInstance(Tile::tnt));

		addItem(new ItemInstance(((Tile*)Tile::flower)));
		addItem(new ItemInstance(((Tile*)Tile::rose)));
		addItem(new ItemInstance(((Tile*)Tile::mushroom1)));
		addItem(new ItemInstance(((Tile*)Tile::mushroom2)));
		addItem(new ItemInstance(Tile::cactus));
		addItem(new ItemInstance(Tile::melon));
		addItem(new ItemInstance(Item::reeds));
		Sel[8] = addItem(new ItemInstance(Tile::sapling, 1, 0));
		addItem(new ItemInstance(Tile::sapling, 1, 1));
		addItem(new ItemInstance(Tile::sapling, 1, 2));
		addItem(new ItemInstance((Tile*)Tile::leaves, 1, 0));
		addItem(new ItemInstance((Tile*)Tile::leaves, 1, 1));
		addItem(new ItemInstance((Tile*)Tile::leaves, 1, 2));

		addItem(new ItemInstance(Item::seeds_wheat));
		addItem(new ItemInstance(Item::seeds_melon));
		addItem(new ItemInstance(Item::dye_powder, 1, DyePowderItem::WHITE));
		addItem(new ItemInstance(Item::hoe_iron));
		// 搜索附近添加其他工具的代码，例如在某个 Sel[x] = ... 附近
addItem(new ItemInstance(Item::negativePickaxe, 1, 356));
#ifdef RPI
		Sel[0] = addItem(new ItemInstance(Item::sword_iron));
#else
		addItem(new ItemInstance(Item::sword_iron));
#endif
		addItem(new ItemInstance(Item::bow));
		addItem(new ItemInstance(Item::sign));
		// 补全所有尚未添加的方块（包括水、岩浆、火、隐形基岩等“黑名单”方块）
for (int id = 1; id < 256; ++id) {
    if (!Tile::tiles[id]) continue;          // 只处理有效方块
    bool already = false;
    for (size_t i = 0; i < items.size(); ++i) {
        if (items[i] && items[i]->id == id) {
            already = true;
            break;
        }
    }
    if (!already) {
        addItem(new ItemInstance(id, 1, 0));
    }
}
		// ====================== 补全所有已注册的物品（id 256 ~ 511） ======================
for (int id = 256; id < 512; ++id) {
    Item* item = Item::items[id];
    if (!item) continue;

    // 跳过已经在前面选择条或背包中的物品
    bool already = false;
    for (int j = 0; j < (int)items.size(); ++j) {
        if (items[j] && items[j]->id == id) {
            already = true;
            break;
        }
    }
    if (already) continue;

    addItem(new ItemInstance(item, 1));
}
	} else {
#if defined(WIN32)
		// Survival
		// addItem(new ItemInstance(Item::ironIngot, 64));
		// addItem(new ItemInstance(Item::ironIngot, 34));
		// addItem(new ItemInstance(Tile::stonecutterBench));
		// addItem(new ItemInstance(Tile::workBench));
		// addItem(new ItemInstance(Tile::furnace));
		// addItem(new ItemInstance(Tile::wood, 54));
		// addItem(new ItemInstance(Item::stick, 14));
		// addItem(new ItemInstance(Item::coal, 31));
		// addItem(new ItemInstance(Tile::sand, 6));
		// addItem(new ItemInstance(Item::dye_powder, 23, DyePowderItem::PURPLE));
#endif
	}
#endif
	for (unsigned int i = 0; i < items.size(); ++i) {
		ItemInstance* item = items[i];

		if (i < MAX_SELECTION_SIZE) {
			if (item)
				LOGE("Error: Should not have items on slot %i\n", i);

			items[i] = NULL;
			continue;
		}

		if (item && _isCreative)
			item->count = 5;
	}

	if (_isCreative) {
		// 和原版一样：快捷栏开局为空，物品都在创造清单里
		_creativeHotbar = (int)items.size();
		items.resize(items.size() + MAX_SELECTION_SIZE, (ItemInstance*)NULL);
		numTotalSlots = (int)items.size();
		for (int i = 0; i < MAX_SELECTION_SIZE; ++i)
			linkedSlots[i] = LinkedSlot(_creativeHotbar + i);
	} else {
		for (int i = 0; i < MAX_SELECTION_SIZE; ++i)
			linkedSlots[i] = LinkedSlot(Sel[i]);
	}

	//LOGI("Inventory has %d items\n", (int)items.size());
}

void Inventory::clearInventoryWithDefault()
{
	clearInventory();
	setupDefault();
}

int Inventory::getAttackDamage( Entity* entity )
{
	ItemInstance* item = getSelected();
	if (item != NULL) return item->getAttackDamage(entity);
	return 1;
}

bool Inventory::canDestroy( Tile* tile )
{
	if (tile->material->isAlwaysDestroyable()) return true;

	ItemInstance* item = getSelected();
	if (item != NULL) return item->canDestroySpecial(tile);
	return false;
}

float Inventory::getDestroySpeed( Tile* tile )
{
	ItemInstance* item = getSelected();
	if (item && item->id >= 256) {
		return Item::items[item->id]->getDestroySpeed(NULL, tile);
	}
	return 1.0f;
}

bool Inventory::moveToSelectionSlot( int selectionSlot, int inventorySlot, bool propagate ) {
	return linkSlot(selectionSlot, inventorySlot, propagate);
}

bool Inventory::moveToEmptySelectionSlot( int inventorySlot ) {
	return linkEmptySlot(inventorySlot);
}

void Inventory::doDrop( ItemInstance* item, bool randomly )
{
	player->drop(item, randomly);
}

bool Inventory::stillValid(Player* player) {
	if (this->player->removed) return false;
	if (player->distanceToSqr(this->player) > 8 * 8) return false;
	return true;
}

bool Inventory::add( ItemInstance* item ){
	if (_isCreative || player->hasFakeInventory)
		return true;

	return super::add(item);
}

bool Inventory::removeItem( const ItemInstance* samePtr ) {
	for (int i = MAX_SELECTION_SIZE; i < (int)items.size(); ++i) {
		if (items[i] == samePtr) {
			clearSlot(i);
			return true;
		}
	}
	return false;
}
