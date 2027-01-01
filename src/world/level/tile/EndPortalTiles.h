#ifndef NET_MINECRAFT_WORLD_LEVEL_TILE__EndPortalTiles_H__
#define NET_MINECRAFT_WORLD_LEVEL_TILE__EndPortalTiles_H__

#include "Tile.h"
#include "../Level.h"
#include "../material/Material.h"
#include "../../entity/Entity.h"

// 末地传送门框架。data 的第 3 位(4) 表示已镶嵌末影之眼。
class EndPortalFrameTile : public Tile {
public:
    static const int EYE_BIT = 4;
    static const int TEX_TOP = 14 + 9 * 16;
    static const int TEX_SIDE = 15 + 9 * 16;
    static const int TEX_EYE = 14 + 10 * 16;
    static const int TEX_BOTTOM = 15 + 10 * 16;   // 末地石

    bool drawingEye;   // 渲染器正在画眼睛那一小块

    EndPortalFrameTile(int id) : Tile(id, TEX_SIDE, Material::stone), drawingEye(false) {
        setFrameShape();
    }

    void setFrameShape() { setShape(0, 0, 0, 1, 13 / 16.0f, 1); }
    void setEyeShape()   { setShape(4 / 16.0f, 13 / 16.0f, 4 / 16.0f, 12 / 16.0f, 1, 12 / 16.0f); }

    void updateShape(LevelSource*, int64_t, int64_t, int64_t) { setFrameShape(); }
    void updateDefaultShape() { setFrameShape(); }
    int getRenderShape() { return Tile::SHAPE_END_FRAME; }
    bool isSolidRender() { return false; }
    bool isCubeShaped() { return false; }

    int getTexture(int face, int) { return getTexture(face); }
    int getTexture(int face) {
        if (drawingEye) return TEX_EYE;
        if (face == 0) return TEX_BOTTOM;
        if (face == 1) return TEX_TOP;
        return TEX_SIDE;
    }
};

// 传送门本体：薄薄的一层，无碰撞；玩家掉进去就切换维度。
class EndPortalTile : public Tile {
public:
    // 占位贴图（黑曜石染色）。提供 end_portal.png 后换成专用图集格子。
    static const int TEX = 5 + 2 * 16;

    EndPortalTile(int id) : Tile(id, TEX, Material::stone) { setPortalShape(); }

    void setPortalShape() { setShape(0, 11 / 16.0f, 0, 1, 12 / 16.0f, 1); }
    void updateShape(LevelSource*, int64_t, int64_t, int64_t) { setPortalShape(); }
    void updateDefaultShape() { setPortalShape(); }

    int getRenderShape() { return Tile::SHAPE_INVISIBLE; }   // 表面由 EndPortalRenderer 逐帧绘制
    bool isSolidRender() { return false; }
    bool isCubeShaped() { return false; }
    bool mayPick() { return false; }
    AABB* getAABB(Level*, int64_t, int64_t, int64_t) { return NULL; }
    int getResourceCount(Random*) { return 0; }
    int getColor(LevelSource*, int64_t, int64_t, int64_t) { return 0x2a8078; }
    bool shouldRenderFace(LevelSource*, int64_t, int64_t, int64_t, int face) { return face < 2; }

    void entityInside(Level* level, int64_t, int64_t, int64_t, Entity* entity) {
        if (entity && entity->isPlayer()) level->portalTouched = true;
    }
};

#endif
