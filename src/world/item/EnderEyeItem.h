#ifndef NET_MINECRAFT_WORLD_ITEM__EnderEyeItem_H__
#define NET_MINECRAFT_WORLD_ITEM__EnderEyeItem_H__

#include "Item.h"
#include "../level/Level.h"
#include "../level/tile/Tile.h"
#include "../level/tile/EndPortalTiles.h"
#include "../level/tile/EndPortalRing.h"

class EnderEyeItem : public Item {
    typedef Item super;
public:
    EnderEyeItem(int id) : super(id) {}

    bool useOn(ItemInstance* item, Player*, Level* level, int x, int y, int z, int, float, float, float) {
        if (level->getTile(x, y, z) != Tile::endPortalFrame->id) return false;
        const int data = level->getData(x, y, z);
        if (data & EndPortalFrameTile::EYE_BIT) return false;
        if (level->isClientSide) return true;

        level->setData(x, y, z, data | EndPortalFrameTile::EYE_BIT);
        item->count--;

        int64_t cx, cz;
        auto hasEye = [level, y](int64_t bx, int64_t bz) {
            return level->getTile(bx, y, bz) == Tile::endPortalFrame->id
                && (level->getData(bx, y, bz) & EndPortalFrameTile::EYE_BIT) != 0;
        };
        if (findEndPortalRing(hasEye, x, z, cx, cz)) {
            for (int dx = -1; dx <= 1; ++dx)
                for (int dz = -1; dz <= 1; ++dz)
                    level->setTile(cx + dx, y, cz + dz, Tile::endPortal->id);
        }
        return true;
    }
};

#endif
