#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS__ArmorSlots_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS__ArmorSlots_H__

#include <utility>
#include "../../player/LocalPlayer.h"
#include "../../../world/item/ArmorItem.h"
#include "../../../world/item/ItemInstance.h"

// 物品栏里的盔甲格操作（slot: 0 头 1 胸 2 腿 3 脚）
inline bool isArmorFor(const ItemInstance* item, int slot) {
    return item && ItemInstance::isArmorItem(item) && ((const ArmorItem*)item->getItem())->slot == slot;
}

inline void clickArmorSlot(Player* player, int slot, ItemInstance*& cursor) {
    ItemInstance* worn = player->getArmor(slot);
    if (cursor && !isArmorFor(cursor, slot)) return;
    ItemInstance* taken = worn ? new ItemInstance(*worn) : NULL;
    player->setArmor(slot, cursor);
    delete cursor;
    cursor = taken;
}

#endif
