#ifndef NET_MINECRAFT_WORLD_ITEM__EnderPearlItem_H__
#define NET_MINECRAFT_WORLD_ITEM__EnderPearlItem_H__

#include "Item.h"
#include "../level/Level.h"
#include "../entity/player/Player.h"
#include "../entity/projectile/EnderPearl.h"

class EnderPearlItem : public Item {
public:
    EnderPearlItem(int id) : Item(id) { maxStackSize = 16; }

    ItemInstance* use(ItemInstance* instance, Level* level, Player* player) {
        if (!player->abilities.instabuild) instance->count--;
        level->playSound(player, "random.bow", 0.5f, 0.4f);
        if (!level->isClientSide) level->addEntity(new EnderPearl(level, player));
        return instance;
    }
};

#endif
