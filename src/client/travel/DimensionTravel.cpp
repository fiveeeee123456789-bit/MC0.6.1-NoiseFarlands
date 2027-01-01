// 主世界 <-> 末地。主世界的 Level 原样留在内存里（不 tick），末地是另一个 Level。
#include "../Minecraft.h"
#include "EndLevelStorage.h"

#include "../gamemode/GameMode.h"
#include "../player/LocalPlayer.h"
#include "../renderer/LevelRenderer.h"
#include "../particle/ParticleEngine.h"
#include "../../network/RakNetInstance.h"
#include "../../network/ServerSideNetworkHandler.h"
#include "../../network/packet/RespawnPacket.h"
#include "../../server/ServerLevel.h"
#include "../../world/level/dimension/TheEndDimension.h"
#include "../../world/level/chunk/ChunkSource.h"
#include "../../world/level/tile/Tile.h"
#include "../../SharedConstants.h"

// 每个游戏刻开头调用（此时没有任何实体正在 tick，可以安全换关卡）
void Minecraft::tickDimensionTravel() {
    if (!level || !player || isGeneratingLevel) return;

    const bool touching = level->portalTouched;
    level->portalTouched = false;
    const bool entered = touching && !_wasInPortal;   // 只在刚踏入时触发，避免来回弹
    _wasInPortal = touching;

    if (_pendingRespawn) {
        _pendingRespawn = false;
        if (_overworld) leaveTheEnd();
        resetPlayer(player);
        RespawnPacket packet(player);
        raknetInstance->send(packet);
        return;
    }
    if (!entered || player->health <= 0) return;

    if (level->isClientSide || level->players.size() > 1) {
        gui.addMessage("联机时暂不支持进入末地");
        return;
    }
    if (_overworld) leaveTheEnd();
    else enterTheEnd();
    _wasInPortal = true;
}

// 把玩家从当前 Level 摘下、挂到目标 Level，并让渲染器指向目标
void Minecraft::switchActiveLevel(Level* target, double x, double y, double z) {
    gameMode->stopDestroyBlock();
    cameraTargetPlayer = player;
    level->detachPlayer(player);
    hitResult = HitResult();   // 旧关卡里的实体指针不能再用

    level = target;
    level->portalTouched = false;
    level->raknetInstance = raknetInstance;
    player->level = level;
    player->setPos(x, y, z);
    player->setVelocity(BigWorldCoordinate(0.0), BigWorldCoordinate(0.0), BigWorldCoordinate(0.0));
    player->fallDistance = 0;

    // 先同步生成落点周围的区块，防止掉进虚空
    const int64_t cx = Mth::floor64(x) >> 4, cz = Mth::floor64(z) >> 4;
    for (int64_t dx = -2; dx <= 2; ++dx)
        for (int64_t dz = -2; dz <= 2; ++dz)
            level->getChunk(cx + dx, cz + dz);

    level->addEntity(player);
    gameMode->initLevel(level);
    levelRenderer->setLevel(level);
    particleEngine->setLevel(level);
    if (netCallback)
        ((ServerSideNetworkHandler*)netCallback)->setActiveLevel(level, _overworld == NULL);
}

void Minecraft::enterTheEnd() {
    ExternalFileLevelStorage* main = dynamic_cast<ExternalFileLevelStorage*>(level->getLevelStorage());
    if (!main) { gui.addMessage("当前存档不支持进入末地"); return; }

    // 返回点：床 / 出生点
    const Pos back = player->hasRespawnPosition() ? player->getRespawnPosition() : level->getSharedSpawnPos();
    const double rx = back.x + 0.5, ry = back.y + 1.0 + player->heightOffset, rz = back.z + 0.5;

    level->getChunkSource()->saveAll(true);
    level->saveGame();

    Level* overworld = level;
    EndLevelStorage* storage = new EndLevelStorage("DIM1", main->getLevelPath(), overworld, rx, ry, rz);
    ServerLevel* end = new ServerLevel(storage, overworld->getLevelData()->getLevelName(),
        LevelSettings(overworld->getSeed(), overworld->getLevelData()->getGameType()),
        SharedConstants::GeneratorVersion, new TheEndDimension());
    end->adventureSettings = overworld->adventureSettings;
    _overworld = overworld;

    // 原版落点：主岛外的黑曜石平台
    switchActiveLevel(end, 100.5, 49.0 + player->heightOffset + 0.05, 0.5);
    for (int dx = -2; dx <= 2; ++dx) {
        for (int dz = -2; dz <= 2; ++dz) {
            end->setTile(100 + dx, 48, dz, Tile::obsidian->id);
            for (int dy = 0; dy < 3; ++dy) end->setTile(100 + dx, 49 + dy, dz, 0);
        }
    }
    end->loadEntities();
}

void Minecraft::leaveTheEnd() {
    Level* end = level;
    end->getChunkSource()->saveAll(true);
    end->saveGame();

    Level* overworld = _overworld;
    overworld->getLevelData()->setTime(end->getLevelData()->getTime());
    _overworld = NULL;

    const Pos p = player->hasRespawnPosition() ? player->getRespawnPosition() : overworld->getSharedSpawnPos();
    switchActiveLevel(overworld, p.x + 0.5, p.y + 1.0 + player->heightOffset, p.z + 0.5);
    player->resetPos(false);   // 落点被挡住时向上找空位

    LevelStorage* storage = end->getLevelStorage();
    delete end;
    delete storage;
    overworld->saveLevelData();
}
