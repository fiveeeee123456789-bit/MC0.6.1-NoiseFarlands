#include "HimEvents.h"
#include "Level.h"
#include "tile/Tile.h"
#include "tile/DoorTile.h"
#include "../entity/Mob.h"
#include "../entity/player/Player.h"
#include "../entity/player/Inventory.h"
#include "../entity/MobFactory.h"
#include "../../client/Minecraft.h"
#include "../../util/Mth.h"
#include <cmath>
#include <string>

namespace {

void say(const std::string& text) {
    if (Minecraft::instance) Minecraft::instance->gui.addMessage(text);
}

std::string garbage(Level* level, int length) {
    static const char* GLYPHS[] = { "#", "@", "%", "&", "?", "!", "/", "\\", "|", "=", "0", "1", "7", "x",
        "看", "后", "面", "眼", "死", "无", "他", "我", "你" };
    std::string out;
    for (int i = 0; i < length; ++i) out += GLYPHS[level->random.nextInt(23)];
    return out;
}

void playBehind(Level* level, Player* p, const char* sound, float distance, float volume) {
    const float yaw = p->yRot * Mth::DEGRAD;
    level->playSound((float)p->x + Mth::sin(yaw) * distance, (float)p->y - 1.5f,
                     (float)p->z - Mth::cos(yaw) * distance, sound, volume, 0.8f + level->random.nextFloat() * 0.3f);
}

// 对玩家附近所有指定方块执行 fn
template <class Fn>
int forNearby(Level* level, Player* p, int tile, int radius, Fn fn) {
    const int px = (int)std::floor(p->x), py = (int)p->y, pz = (int)std::floor(p->z);
    int found = 0;
    for (int x = px - radius; x <= px + radius; ++x)
        for (int z = pz - radius; z <= pz + radius; ++z)
            for (int y = py - 5; y <= py + 5; ++y)
                if (y >= 0 && y < 128 && level->getTile(x, y, z) == tile) { fn(x, y, z); ++found; }
    return found;
}

} // namespace

namespace HimEvents {

bool trigger(Level* level, int event) {
    if (level->players.empty()) return false;
    Player* p = level->players[0];
    switch (event) {
        case CHAT: {
            static const char* LINES[] = { "<Him> 我一直在看着你", "<Him> 别回头", "<Him> 你挖得太深了",
                "<Him> 这不是你的世界", "<Him> ...", "<Him> 我在你后面", "已移除 Herobrine", "<???> 为什么要召唤我" };
            say(LINES[level->random.nextInt(8)]);
            return true;
        }
        case JOIN:
            say("Him 加入了游戏");
            level->himLeaveTicks = 20 * 6;
            return true;
        case GARBLE:
            say("<" + garbage(level, 3) + "> " + garbage(level, 10 + level->random.nextInt(12)));
            level->glitchTicks = 30;
            return true;
        case STEPS:
            level->himStepTicks = 50;
            return true;
        case DOORS: {
            const int door = Tile::door_wood->id;
            return forNearby(level, p, door, 10, [level](int x, int y, int z) {
                if (level->getTile(x, y - 1, z) == Tile::door_wood->id) return;   // 只处理下半扇
                ((DoorTile*)Tile::door_wood)->setOpen(level, x, y, z, level->random.nextInt(2) == 0);
                level->playSound((float)x, (float)y, (float)z, "random.door_open", 1, 1);
            }) > 0;
        }
        case TORCHES:
            return forNearby(level, p, Tile::torch->id, 12, [level](int x, int y, int z) {
                level->setTileAndData(x, y, z, Tile::redstoneTorch->id, level->getData(x, y, z));
            }) > 0;
        case EYES:
            level->blackoutTicks = 35;
            playBehind(level, p, "random.fuse", 2, 0.6f);
            return true;
        case STARE:
            level->himStareTicks = 20 * 8;
            return true;
        case HOTBAR:
            level->himHotbarTicks = 20;
            return true;
        case NOISE: {
            static const char* SOUNDS[] = { "random.door_open", "random.door_close", "random.glass", "mob.zombie", "step.wood" };
            playBehind(level, p, SOUNDS[level->random.nextInt(5)], 6, 1.5f);
            return true;
        }
    }
    return false;
}

void tick(Level* level) {
    if (level->players.empty()) return;
    Player* p = level->players[0];
    if (level->glitchTicks > 0) --level->glitchTicks;
    if (level->blackoutTicks > 0) --level->blackoutTicks;
    if (level->himLeaveTicks > 0 && --level->himLeaveTicks == 0) say("Him 离开了游戏");
    if (level->himStepTicks > 0) {
        // 脚步声越来越近
        if (--level->himStepTicks % 8 == 0) playBehind(level, p, "step.stone", 1.5f + level->himStepTicks * 0.12f, 1.0f);
    }
    if (level->himHotbarTicks > 0 && --level->himHotbarTicks % 3 == 0)
        p->inventory->selectSlot(level->random.nextInt(5));
    if (level->himStareTicks > 0) {
        --level->himStareTicks;
        // 周围的生物停下来，一齐转向玩家
        for (size_t i = 0; i < level->entities.size(); ++i) {
            Entity* e = level->entities[i];
            if (e->removed || !e->isMob() || e->isPlayer() || e->getEntityTypeId() == MobTypes::Him) continue;
            const double dx = p->x - e->x, dz = p->z - e->z;
            if (dx * dx + dz * dz > 32 * 32) continue;
            e->yRot = (float)(Mth::atan2((float)dz, (float)dx) * 180 / Mth::PI) - 90;
            ((Mob*)e)->yBodyRot = e->yRot;
            e->xd = 0;
            e->zd = 0;
        }
    }
}

void random(Level* level) {
    for (int i = 0; i < 6; ++i)
        if (trigger(level, level->random.nextInt(COUNT))) return;
}

}
