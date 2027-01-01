#ifndef NET_MINECRAFT_WORLD_LEVEL_TILE__RedstoneTorchTile_H__
#define NET_MINECRAFT_WORLD_LEVEL_TILE__RedstoneTorchTile_H__

#include "TorchTile.h"

// 红石火把（装饰 + 祭坛材料，本版本没有红石电路）
class RedstoneTorchTile : public TorchTile {
public:
    RedstoneTorchTile(int id, int tex) : TorchTile(id, tex) {}
    void animateTick(Level* level, int x, int y, int z, Random* random) {
        if (random->nextInt(3) != 0) return;
        const int dir = level->getData(x, y, z);
        float px = x + 0.5f, py = y + 0.7f, pz = z + 0.5f;
        if (dir >= 1 && dir <= 4) py += 0.22f;
        if (dir == 1) px -= 0.27f; else if (dir == 2) px += 0.27f;
        else if (dir == 3) pz -= 0.27f; else if (dir == 4) pz += 0.27f;
        level->addParticle(PARTICLETYPE(reddust), px, py, pz, 0, 0, 0);
    }
};

#endif
