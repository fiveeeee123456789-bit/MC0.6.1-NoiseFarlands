#ifndef NET_MINECRAFT_WORLD_LEVEL_DIMENSION__TheEndDimension_H__
#define NET_MINECRAFT_WORLD_LEVEL_DIMENSION__TheEndDimension_H__

#include "Dimension.h"
#include "../Level.h"
#include "../levelgen/TheEndLevelSource.h"

class TheEndDimension : public Dimension {
public:
    TheEndDimension() { id = Dimension::THE_END; }

    ChunkSource* createRandomLevelSource() {
        TheEndLevelSource* source = new TheEndLevelSource(level, level->getSeed());
        source->setExitPortal(true);
        return source;
    }
    float getTimeOfDay(long, float) { return 0; }   // 时间静止
    bool mayRespawn() { return false; }
    bool isNaturalDimension() { return false; }
};

#endif
