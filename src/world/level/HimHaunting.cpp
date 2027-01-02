#include "HimHaunting.h"
#include "HimEvents.h"
#include "Level.h"
#include "tile/Tile.h"
#include "tile/LeafTile.h"
#include "material/Material.h"
#include "../entity/monster/Him.h"
#include "../entity/MobFactory.h"
#include "../entity/player/Player.h"
#include <cmath>
#include <cstdio>
#include "dimension/Dimension.h"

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

void strike(Level* level, double x, double y, double z) {
    level->boltTicks = 14;
    level->boltX = x;
    level->boltY = y;
    level->boltZ = z;
    level->playSound((float)x, (float)y, (float)z, "random.explode", 4.0f, 0.5f);
}

void startStorm(Level* level) {
    level->stormTicks = 20 * 120;
    level->refreshSky();
}

// 把 Him 放到玩家眼前
void faceToFace(Level* level, Him* him, Player* p) {
    const float yaw = p->yRot * Mth::DEGRAD;
    him->moveTo(p->x - Mth::sin(yaw) * 1.1f, p->y - 1.62f, p->z + Mth::cos(yaw) * 1.1f, p->yRot + 180, 0);
    him->yBodyRot = p->yRot + 180;
}

// 突脸：约 1.5 秒后消失
bool jumpScare(Level* level, Player* p) {
    Him* him = findHim(level);
    if (!him) him = spawnAt(level, p->x, p->y - 1.62f, p->z);
    if (!him) return false;
    faceToFace(level, him, p);
    level->scareTicks = 30;
    return true;
}

// 召唤瞬间：天黑、下雨、落雷、突脸
bool manifest(Level* level, double x, double y, double z) {
    level->getLevelData()->himState = HimHaunting::HAUNTING;
    const long day = Level::TICKS_PER_DAY;
    const long now = level->getTime();
    level->setTime(now - now % day + day * 7 / 10);
    startStorm(level);
    strike(level, x, y, z);
    level->himSightDelay = 20 * 60;
    level->himBuildDelay = 20 * 90;
    return level->players.empty() || jumpScare(level, level->players[0]);
}

} // namespace

namespace HimHaunting {

bool summonFromAltar(Level* level, int x, int y, int z) {
    if (level->isClientSide || level->getLevelData()->himState != NONE) return false;
    level->getLevelData()->himX = x;
    level->getLevelData()->himZ = z;
    return manifest(level, x + 0.5, y, z + 0.5);
}

void summonFromEgg(Level* level, double x, double y, double z) {
    if (level->isClientSide || findHim(level)) return;
    manifest(level, x, y, z);
}

void tick(Level* level) {
    if (level->boltTicks > 0) --level->boltTicks;
    HimEvents::tick(level);
    if (level->getLevelData()->himState == HAUNTING && --level->himEventDelay <= 0) {
        HimEvents::random(level);
        level->himEventDelay = 20 * (30 + level->random.nextInt(70));
    }
    if (level->stormTicks > 0) {
        --level->stormTicks;
        // 雷雨中偶尔在远处落雷
        if (!level->players.empty() && level->boltTicks == 0 && level->random.nextInt(160) == 0) {
            Player* p = level->players[0];
            strike(level, p->x + level->random.nextInt(48) - 24, p->y - 2, p->z + level->random.nextInt(48) - 24);
        }
        if (level->stormTicks == 0) level->refreshSky();
    }
    if (level->players.empty()) return;
    Player* p = level->players[0];
    Him* him = findHim(level);

    if (level->scareTicks > 0) {
        if (him) faceToFace(level, him, p);
        if (--level->scareTicks == 0 && him) vanish(level, him);
        return;
    }
    LevelData* data = level->getLevelData();
    if (data->himState == NONE) {
        if (him && him->disturbed) vanish(level, him);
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
        if (dist < 16) jumpScare(level, p);                 // 走得太近：突脸
        else if (him->disturbed || level->himSeen > 40 || level->himAge > 20 * 45) vanish(level, him);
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

std::string debug(Level* level, int action) {
    if (level->isClientSide || level->players.empty() || level->dimension->id == Dimension::THE_END)
        return "只能在主世界的单人游戏里使用";
    Player* p = level->players[0];
    Him* him = findHim(level);
    bool ok = true;
    // 随机选点可能失败，多试几次
    auto retry = [&](bool (*build)(Level*, Player*)) {
        for (int i = 0; i < 40; ++i) if (build(level, p)) return true;
        return false;
    };
    switch (action) {
        case D_SUMMON:
            if (him) him->remove();
            ok = manifest(level, p->x - Mth::sin(p->yRot * Mth::DEGRAD) * 6, p->y - 1.6, p->z + Mth::cos(p->yRot * Mth::DEGRAD) * 6);
            break;
        case D_SCARE: ok = jumpScare(level, p); break;
        case D_SIGHT:
            if (him) him->remove();
            level->himSeen = level->himAge = 0;
            ok = retry(trySighting);
            level->getLevelData()->himState = HAUNTING;
            break;
        case D_STRIP: ok = retry(stripTrees); break;
        case D_TUNNEL: ok = retry(digTunnel); break;
        case D_PYRAMID: ok = retry(buildPyramid); break;
        case D_TORCH: ok = retry(leaveTorch); break;
        case D_STORM:
            if (level->stormTicks > 0) { level->stormTicks = 0; level->refreshSky(); }
            else { startStorm(level); strike(level, p->x + 8, p->y - 2, p->z); }
            break;
        case D_ALTAR: {
            // 在面前搭好祭坛，只差用打火石点燃地狱岩
            const int x = (int)std::floor(p->x - Mth::sin(p->yRot * Mth::DEGRAD) * 4);
            const int z = (int)std::floor(p->z + Mth::cos(p->yRot * Mth::DEGRAD) * 4);
            const int y = (int)std::floor(p->y - 1.6);
            for (int dx = -1; dx <= 1; ++dx)
                for (int dz = -1; dz <= 1; ++dz) {
                    level->setTile(x + dx, y, z + dz, Tile::goldBlock->id);
                    level->setTile(x + dx, y + 1, z + dz, 0);
                    level->setTile(x + dx, y + 2, z + dz, 0);
                }
            level->setTile(x, y + 1, z, Tile::netherrack->id);
            static const int SIDE[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
            for (int i = 0; i < 4; ++i)
                level->setTileAndData(x + SIDE[i][0], y + 1, z + SIDE[i][1], Tile::redstoneTorch->id, 5);
            break;
        }
        case D_RESET:
            level->getLevelData()->himState = NONE;
            level->stormTicks = level->scareTicks = 0;
            level->refreshSky();
            if (him) him->remove();
            break;
        case D_BOLT:
            strike(level, p->x - Mth::sin(p->yRot * Mth::DEGRAD) * 10, p->y - 2, p->z + Mth::cos(p->yRot * Mth::DEGRAD) * 10);
            break;
        case D_VANISH:
            ok = him != NULL;
            level->scareTicks = 0;
            if (him) vanish(level, him);
            break;
        case D_DAY: {
            const long day = Level::TICKS_PER_DAY;
            level->setTime(level->getTime() - level->getTime() % day + day / 10);
            level->refreshSky();
            break;
        }
    }
    return ok ? "已执行" : "没找到合适的位置（换个地形再试）";
}

std::string status(Level* level) {
    char buf[160];
    Him* him = findHim(level);
    int dist = -1;
    if (him && !level->players.empty()) {
        const double dx = him->x - level->players[0]->x, dz = him->z - level->players[0]->z;
        dist = (int)std::sqrt(dx * dx + dz * dz);
    }
    snprintf(buf, sizeof(buf), "状态:%s 距离:%d 偷看:%ds 痕迹:%ds 雷雨:%ds",
        level->getLevelData()->himState == NONE ? "未召唤" : "出没中", dist,
        level->himSightDelay / 20, level->himBuildDelay / 20, level->stormTicks / 20);
    return buf;
}

}
