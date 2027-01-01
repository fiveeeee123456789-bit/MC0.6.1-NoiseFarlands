#ifndef NET_MINECRAFT_WORLD_ITEM__HimEggItem_H__
#define NET_MINECRAFT_WORLD_ITEM__HimEggItem_H__

#include "Item.h"
#include "../level/Level.h"
#include "../entity/MobFactory.h"

// 在 (x, y, z) 处生成一只 Him
inline bool spawnHim(Level* level, double x, double y, double z) {
    if (level->isClientSide) return true;
    Mob* mob = MobFactory::CreateMob(MobTypes::Him, level);
    if (!mob) return false;
    mob->moveTo(x, y, z, 0, 0);
    if (level->addEntity(mob)) return true;
    delete mob;
    return false;
}

class HimEggItem : public Item {
public:
    HimEggItem(int id) : Item(id) {}

    bool useOn(ItemInstance* item, Player*, Level* level, int x, int y, int z, int face, float, float, float) {
        static const int OFF[6][3] = { {0,-2,0}, {0,1,0}, {0,0,-1}, {0,0,1}, {-1,0,0}, {1,0,0} };
        if (face < 0 || face > 5) return false;
        if (!spawnHim(level, x + OFF[face][0] + 0.5, y + OFF[face][1], z + OFF[face][2] + 0.5)) return false;
        item->count--;
        return true;
    }
};

// Him 祭坛：3x3 金块底座，上面中心是地狱岩、四边中点各一个红石火把；
// 点燃地狱岩后召唤。(x, y, z) 是火所在的位置。
inline void trySummonHim(Level* level, int x, int y, int z) {
    const int top = y - 1;   // 地狱岩所在层
    if (level->getTile(x, top, z) != Tile::netherrack->id) return;
    for (int dx = -1; dx <= 1; ++dx)
        for (int dz = -1; dz <= 1; ++dz)
            if (level->getTile(x + dx, top - 1, z + dz) != Tile::goldBlock->id) return;
    static const int SIDE[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
    for (int i = 0; i < 4; ++i)
        if (level->getTile(x + SIDE[i][0], top, z + SIDE[i][1]) != Tile::redstoneTorch->id) return;
    level->setTile(x, y, z, 0);                 // 熄灭，祭坛可以重复使用
    spawnHim(level, x + 0.5, y, z + 0.5);
}

#endif
