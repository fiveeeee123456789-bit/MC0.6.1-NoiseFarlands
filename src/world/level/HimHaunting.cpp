#include "HimHaunting.h"
#include "Level.h"
#include "tile/Tile.h"
#include "tile/LeafTile.h"
#include "material/Material.h"
#include "../entity/monster/Him.h"
#include "../entity/MobFactory.h"
#include "../entity/player/Player.h"
#include <cmath>

namespace {

Him* findHim(Level* level) {
    for (size_t i = 0; i < level->entities.size(); ++i) {
        Entity* e = level->entities[i];
        if (!e->removed && e->getEntityTypeId() == MobTypes::Him) return (Him*)e;
    }
    return NULL;
}

Him* spawnAt(Level* level, double x, double y, double z) {
    Mob* mob = MobFactory::CreateMob(MobTypes::Him, level);
    if (!mob) return NULL;
    mob->moveTo(x, y, z, 0, 0);
    if (level->addEntity(mob)) return (Him*)mob;
    delete mob;
    return NULL;
}

void vanish(Level* level, Him* him) {
    for (int i = 0; i < 16; ++i)
        level->addParticle(PARTICLETYPE(largesmoke), (float)him->x, (float)him->y + (i % 8) * 0.25f, (float)him->z, 0, 0.02f, 0);
    him->remove();
}

bool loaded(Level* level, int x, int z) { return level->hasChunk(x >> 4, z >> 4); }

// 在玩家周围 [minDist, maxDist] 处随机取一列
bool pickColumn(Level* level, Player* p, int minDist, int maxDist, int& x, int& z) {
    const float angle = level->random.nextFloat() * 6.2831853f;
    const int dist = minDist + level->random.nextInt(maxDist - minDist + 1);
    x = (int)std::floor(p->x + std::cos(angle) * dist);
    z = (int)std::floor(p->z + std::sin(angle) * dist);
    return loaded(level, x, z);
}

bool natural(int id) {
    return id == Tile::rock->id || id == Tile::dirt->id || id == Tile::grass->id ||
           id == Tile::gravel->id || id == Tile::sand->id || id == Tile::sandStone->id;
}

bool trySighting(Level* level, Player* p) {
    int x, z;
    if (!pickColumn(level, p, 24, 44, x, z)) return false;
    const int y = level->getHeightmap(x, z);
    if (y < 1 || y > 125 || level->getTile(x, y, z) != 0 || level->getTile(x, y + 1, z) != 0) return false;
    if (!level->isSolidBlockingTile(x, y - 1, z)) return false;
    return spawnAt(level, x + 0.5, y, z + 0.5) != NULL;
}

// 无叶树林：摘掉一片区域内的所有树叶
bool stripTrees(Level* level, Player* p) {
    int cx, cz;
    if (!pickColumn(level, p, 28, 56, cx, cz)) return false;
    const int cy = level->getHeightmap(cx, cz);
    int removed = 0;
    for (int x = cx - 8; x <= cx + 8; ++x)
        for (int z = cz - 8; z <= cz + 8; ++z) {
            if (!loaded(level, x, z)) continue;
            for (int y = cy - 6; y <= cy + 10; ++y)
                if (y > 0 && y < 128 && level->getTile(x, y, z) == Tile::leaves->id) {
                    level->setTile(x, y, z, 0);
                    ++removed;
                }
        }
    return removed > 0;
}

// 2x2 矿道：从山坡水平挖进去，只挖天然方块
bool digTunnel(Level* level, Player* p) {
    int x, z;
    if (!pickColumn(level, p, 28, 56, x, z)) return false;
    static const int DIR[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
    const int d = level->random.nextInt(4);
    const int dx = DIR[d][0], dz = DIR[d][1], sx = dz ? 1 : 0, sz = dx ? 1 : 0;
    // 洞口底面取当前地表下 3 格；往前走应当钻进更高的地形
    const int y = level->getHeightmap(x, z);
    if (y < 8 || y > 110 || level->getHeightmap(x + dx * 8, z + dz * 8) < y + 2) return false;
    const int length = 12 + level->random.nextInt(13);
    int dug = 0;
    for (int i = 0; i < length; ++i) {
        for (int w = 0; w < 2; ++w) {
            const int bx = x + dx * i + sx * w, bz = z + dz * i + sz * w;
            if (!loaded(level, bx, bz)) return dug > 0;
            for (int h = 0; h < 2; ++h)
                if (natural(level->getTile(bx, y + h, bz))) { level->setTile(bx, y + h, bz, 0); ++dug; }
        }
        const int tx = x + dx * i, tz = z + dz * i;
        if (i % 7 == 3 && level->getTile(tx, y, tz) == 0 && level->isSolidBlockingTile(tx, y - 1, tz))
            level->setTileAndData(tx, y, tz, Tile::redstoneTorch->id, 5);
    }
    return dug > 0;
}

// 水面上的沙金字塔
bool buildPyramid(Level* level, Player* p) {
    int cx, cz;
    if (!pickColumn(level, p, 32, 60, cx, cz)) return false;
    int top = 127;
    while (top > 1 && level->getTile(cx, top, cz) == 0) --top;
    const int surface = level->getTile(cx, top, cz);
    if (surface != Tile::water->id && surface != Tile::calmWater->id) return false;
    for (int layer = 0; layer < 5; ++layer) {
        const int r = 4 - layer;
        for (int x = cx - r; x <= cx + r; ++x)
            for (int z = cz - r; z <= cz + r; ++z) {
                if (!loaded(level, x, z)) continue;
                const int id = level->getTile(x, top + layer, z);
                if (id == 0 || id == Tile::water->id || id == Tile::calmWater->id)
                    level->setTile(x, top + layer, z, Tile::sandStone->id);
            }
    }
    return true;
}

bool leaveTorch(Level* level, Player* p) {
    int x, z;
    if (!pickColumn(level, p, 20, 40, x, z)) return false;
    const int y = level->getHeightmap(x, z);
    if (y < 1 || y > 126 || level->getTile(x, y, z) != 0 || !level->isSolidBlockingTile(x, y - 1, z)) return false;
    level->setTileAndData(x, y, z, Tile::redstoneTorch->id, 5);
    return true;
}

void awaken(Level* level, Him* him) {
    // 天黑
    const long day = Level::TICKS_PER_DAY;
    const long now = level->getTime();
    level->setTime(now - now % day + day * 7 / 10);
    // 落雷
    level->boltTicks = 14;
    level->boltX = him->x;
    level->boltY = him->y;
    level->boltZ = him->z;
    level->playSound((float)him->x, (float)him->y, (float)him->z, "random.explode", 4.0f, 0.5f);
    level->getLevelData()->himState = HimHaunting::HAUNTING;
}

} // namespace

namespace HimHaunting {

bool summonFromAltar(Level* level, int x, int y, int z) {
    if (level->isClientSide || level->getLevelData()->himState != NONE) return false;
    if (!spawnAt(level, x + 0.5, y, z + 0.5)) return false;
    level->getLevelData()->himState = AWAKENING;
    level->getLevelData()->himX = x;
    level->getLevelData()->himZ = z;
    return true;
}

void summonFromEgg(Level* level, double x, double y, double z) {
    if (level->isClientSide || findHim(level)) return;
    if (spawnAt(level, x, y, z)) level->getLevelData()->himState = HAUNTING;
}

void tick(Level* level) {
    if (level->boltTicks > 0) --level->boltTicks;
    LevelData* data = level->getLevelData();
    if (data->himState == NONE || level->players.empty()) return;
    Player* p = level->players[0];
    Him* him = findHim(level);

    if (data->himState == AWAKENING) {
        if (!him) { data->himState = HAUNTING; return; }   // 走下祭坛前就不在了：直接进入出没阶段
        // 朝玩家方向走下祭坛
        const double ax = data->himX + 0.5, az = data->himZ + 0.5;
        double dx = p->x - ax, dz = p->z - az;
        const double len = std::sqrt(dx * dx + dz * dz);
        if (len < 0.5) { dx = 1; dz = 0; } else { dx /= len; dz /= len; }
        const double out = std::sqrt((him->x - ax) * (him->x - ax) + (him->z - az) * (him->z - az));
        if (out < 2.2) him->setPos(him->x + dx * 0.04, him->y, him->z + dz * 0.04);
        else awaken(level, him);
        return;
    }

    if (him) {
        const double dx = him->x - p->x, dy = him->y + 1.6 - p->y, dz = him->z - p->z;
        const double dist = std::sqrt(dx * dx + dy * dy + dz * dz);
        const float yaw = p->yRot * Mth::DEGRAD, pitch = p->xRot * Mth::DEGRAD;
        const double dot = (-Mth::sin(yaw) * Mth::cos(pitch) * dx - Mth::sin(pitch) * dy
                           + Mth::cos(yaw) * Mth::cos(pitch) * dz) / (dist + 0.001);
        if (dot > 0.98) ++level->himSeen;
        ++level->himAge;
        // 走近、被打、被盯住约两秒，或偷看够久了，就消失
        if (dist < 16 || him->disturbed || level->himSeen > 40 || level->himAge > 20 * 45) vanish(level, him);
        return;
    }
    level->himSeen = level->himAge = 0;

    if (--level->himSightDelay <= 0)
        level->himSightDelay = trySighting(level, p) ? 20 * (60 + level->random.nextInt(120)) : 100;
    if (--level->himBuildDelay <= 0) {
        bool done = false;
        switch (level->random.nextInt(4)) {
            case 0: done = stripTrees(level, p); break;
            case 1: done = digTunnel(level, p); break;
            case 2: done = buildPyramid(level, p); break;
            default: done = leaveTorch(level, p); break;
        }
        level->himBuildDelay = done ? 20 * (150 + level->random.nextInt(150)) : 100;
    }
}

}
