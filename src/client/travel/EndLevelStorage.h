#ifndef NET_MINECRAFT_CLIENT_TRAVEL__EndLevelStorage_H__
#define NET_MINECRAFT_CLIENT_TRAVEL__EndLevelStorage_H__

#include <vector>
#include "../../world/level/Level.h"
#include "../../world/level/storage/ExternalFileLevelStorage.h"
#include "../../world/entity/player/Player.h"

// 末地的区块和实体存到 <存档>/DIM1/。
// level.dat 仍写主世界那一份（玩家位置记为返回点），在末地里闪退也不会丢背包。
class EndLevelStorage : public ExternalFileLevelStorage {
public:
    EndLevelStorage(const std::string& id, const std::string& overworldPath, Level* overworld,
                    double returnX, double returnY, double returnZ)
    :   ExternalFileLevelStorage(id, overworldPath + "/DIM1"),
        _overworld(overworld), _data(*overworld->getLevelData()),
        _rx(returnX), _ry(returnY), _rz(returnZ) {}

    LevelData* prepareLevel(Level* level) override {
        ExternalFileLevelStorage::prepareLevel(level);
        return &_data;
    }

    void saveLevelData(LevelData& endData, std::vector<Player*>* players) override {
        LevelData* data = _overworld->getLevelData();
        data->setTime(endData.getTime());
        Player* p = (players && !players->empty()) ? (*players)[0] : NULL;
        if (!p) { _overworld->getLevelStorage()->saveLevelData(*data, players); return; }
        const double x = p->x, y = p->y, z = p->z;
        p->setPos(_rx, _ry, _rz);
        _overworld->getLevelStorage()->saveLevelData(*data, players);
        p->setPos(x, y, z);
    }

private:
    Level* _overworld;
    LevelData _data;
    double _rx, _ry, _rz;
};

#endif
