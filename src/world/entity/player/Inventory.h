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
	// ---- 原版操作逻辑 ----
	// 打开物品栏时调用：保证快捷栏是 count 个固定格子
	void prepareHotbar(int count);
	int hotbarSlot(int i) const;                 // 快捷栏第 i 格对应的实际格号
	bool isHotbarSlot(int slot) const;
	// 点击一个格子。cursor 是手上拿着的物品；secondary = 右键 / 长按
	void clickSlot(int slot, ItemInstance*& cursor, bool secondary);
	static void clickStack(ItemInstance*& here, ItemInstance*& cursor, bool secondary);
	bool isCreativeHotbarSlot(int slot) const { return _creativeHotbar >= 0 && slot >= _creativeHotbar && slot < _creativeHotbar + MAX_SELECTION_SIZE; }
	// 创造模式快捷栏单独存盘
	ListTag* saveCreativeHotbar(ListTag* tag);
	void loadCreativeHotbar(ListTag* tag);
	void quickMove(int slot);                    // 快捷栏 <-> 背包
	static bool sameItem(const ItemInstance* a, const ItemInstance* b);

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
	int					_creativeHotbar = -1;   // 创造模式快捷栏的起始格号
	int					_hotbarCount = 0;
public:
	//ItemList armor;

    int selected;
    Player* player;
};

#endif /*NET_MINECRAFT_WORLD_ENTITY_PLAYER__JInventory_H__*/
