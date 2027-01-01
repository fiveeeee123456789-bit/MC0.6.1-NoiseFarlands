#ifndef NET_MINECRAFT_WORLD_ENTITY_PLAYER__JInventory_H__
#define NET_MINECRAFT_WORLD_ENTITY_PLAYER__JInventory_H__

//package net.minecraft.world.entity.player;

#include "../../inventory/FillingContainer.h"
#include <vector>

class Tile;
class Entity;
class Player;
class ListTag;
class CompoundTag;

class Inventory: public FillingContainer
{
	typedef FillingContainer super;
public:
	static const int INVENTORY_SIZE_DEMO = 27;
	static const int MAX_SELECTION_SIZE = 9; // Including "More..." right now
	static const int POP_TIME_DURATION = 5;

    Inventory(Player* player, bool creativeMode);
	~Inventory();

	void clearInventoryWithDefault();

	// 切换创造/生存。生存背包原样收起来，切回时恢复。
	void setCreative(bool creative);
	bool isCreative() const { return _isCreative; }
	// 存档读写的永远是生存背包，创造模式的清单不落盘
	ListTag* save(ListTag* listTag);
	void load(ListTag* inventoryList);
	//
	// Selection slots
	//
	void			selectSlot(int slot);
    ItemInstance*	getSelected();
    
	static int		getSelectionSize();
	// Special for this "selection based" inventory
	bool			moveToSelectionSlot(int selectionSlot, int inventorySlot, bool propagate);
	bool			moveToSelectedSlot(int inventorySlot, bool propagate);
	bool			moveToEmptySelectionSlot(int inventorySlot);

	bool			removeItem(const ItemInstance* samePtr);

	void			doDrop(ItemInstance* item, bool randomly);
	bool			stillValid(Player* player);
	bool			add(ItemInstance* item);

	int				getAttackDamage(Entity* entity);
	float			getDestroySpeed(Tile* tile);
	bool			canDestroy(Tile* tile);
private:
	void			setupDefault();
	void			swapSurvival();     // 当前内容 <-> 收起来的生存背包
	ItemList		_stashItems;
	std::vector<int>	_stashLinks;
public:
	//ItemList armor;

    int selected;
    Player* player;
};

#endif /*NET_MINECRAFT_WORLD_ENTITY_PLAYER__JInventory_H__*/
