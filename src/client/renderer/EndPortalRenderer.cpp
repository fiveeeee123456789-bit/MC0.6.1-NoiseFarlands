#include "EndPortalRenderer.h"
#include "Tesselator.h"
#include "gles.h"
#include "../../world/level/Level.h"
#include "../../world/level/tile/Tile.h"
#include "../../world/entity/Mob.h"
#include "../../util/Mth.h"
#include "../../platform/time.h"
#include <cmath>
#include <vector>

namespace {
struct Block { int64_t x; int y; int64_t z; };

float hash(int x, int y, int layer) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)layer * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xffff) / 65536.0f;
}

void quad(Tesselator& t, float x0, float z0, float x1, float z1, float y) {
    t.vertex(x0, y, z0); t.vertex(x0, y, z1); t.vertex(x1, y, z1); t.vertex(x1, y, z0);
}
}

void renderEndPortals(Level* level, Mob* camera, float a) {
    static std::vector<Block> blocks;
    static Level* scanned = NULL;
    static int age = 0;

    const double cx = camera->xOld + (camera->x - camera->xOld) * a;
    const double cy = camera->yOld + (camera->y - camera->yOld) * a;
    const double cz = camera->zOld + (camera->z - camera->zOld) * a;

    // 传送门很少变化：每 30 帧在附近找一次
    if (level != scanned || ++age >= 30) {
        scanned = level;
        age = 0;
        blocks.clear();
        const int64_t bx = Mth::floor64(cx), bz = Mth::floor64(cz);
        const int by = (int)cy;
        for (int64_t x = bx - 20; x <= bx + 20; ++x)
            for (int64_t z = bz - 20; z <= bz + 20; ++z)
                for (int y = by - 16; y <= by + 8; ++y)
                    if (y >= 0 && y < 128 && level->getTile(x, y, z) == Tile::endPortal->id) {
                        Block b = { x, y, z };
                        blocks.push_back(b);
                    }
    }
    if (blocks.empty()) return;

    Tesselator& t = Tesselator::instance;
    glDisable2(GL_TEXTURE_2D);
    glDisable2(GL_CULL_FACE);
    glDisable2(GL_ALPHA_TEST);

    t.begin();
    t.color(6, 10, 18, 255);
    for (size_t i = 0; i < blocks.size(); ++i) {
        const float x = (float)(blocks[i].x - cx), z = (float)(blocks[i].z - cz);
        quad(t, x, z, x + 1, z + 1, (float)(blocks[i].y + 0.75 - cy));
    }
    t.draw();

    static const unsigned char COLOR[6][3] = {
        { 60, 140, 130 }, { 40, 110, 150 }, { 90, 170, 140 }, { 70, 90, 150 }, { 120, 200, 190 }, { 40, 120, 90 } };
    const float time = getTimeS();
    glEnable2(GL_BLEND);
    glBlendFunc2(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(false);
    t.begin();
    for (size_t i = 0; i < blocks.size(); ++i) {
        const Block& b = blocks[i];
        const float plane = (float)(b.y + 0.75 - cy);        // 相机坐标下的高度（在相机下方为负）
        if (plane > -0.05f) continue;
        const float x0 = (float)(b.x - cx), z0 = (float)(b.z - cz);
        for (int layer = 0; layer < 12; ++layer) {
            const float depth = 1.0f + layer * 1.7f;
            float s = (plane - depth) / plane;                // 视线延伸到该层的放大倍数
            if (s > 8.0f) s = 8.0f;
            const float cell = 0.7f + layer * 0.12f;
            // 星星在世界坐标里缓慢漂移
            const float angle = layer * 2.4f;
            const double ox = cx + std::cos(angle) * time * 0.12, oz = cz + std::sin(angle) * time * 0.12;
            const int i0 = (int)std::floor((x0 * s + ox) / cell), i1 = (int)std::floor(((x0 + 1) * s + ox) / cell);
            const int j0 = (int)std::floor((z0 * s + oz) / cell), j1 = (int)std::floor(((z0 + 1) * s + oz) / cell);
            const unsigned char* c = COLOR[layer % 6];
            t.color(c[0], c[1], c[2], 230 - layer * 13);
            const float half = 0.045f - layer * 0.0022f;
            for (int u = i0; u <= i1; ++u)
                for (int v = j0; v <= j1; ++v) {
                    const float px = (float)(((u + hash(u, v, layer)) * cell - ox) / s);
                    const float pz = (float)(((v + hash(v, u, layer + 31)) * cell - oz) / s);
                    if (px < x0 + half || px > x0 + 1 - half || pz < z0 + half || pz > z0 + 1 - half) continue;
                    const float len = (hash(u, v, layer + 7) > 0.5f) ? 2.2f : 1.0f;
                    quad(t, px - half * len, pz - half, px + half * len, pz + half, plane + 0.002f);
                }
        }
    }
    t.draw();

    glDepthMask(true);
    glBlendFunc2(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable2(GL_BLEND);
    glEnable2(GL_ALPHA_TEST);
    glEnable2(GL_CULL_FACE);
    glEnable2(GL_TEXTURE_2D);
}

void renderHimLightning(Level* level, Mob* camera, float a) {
    if (level->boltTicks <= 0 || level->boltTicks % 4 == 1) return;   // 闪烁
    const float bx = (float)(level->boltX - (camera->xOld + (camera->x - camera->xOld) * a));
    const float by = (float)(level->boltY - (camera->yOld + (camera->y - camera->yOld) * a));
    const float bz = (float)(level->boltZ - (camera->zOld + (camera->z - camera->zOld) * a));

    Tesselator& t = Tesselator::instance;
    glDisable2(GL_TEXTURE_2D);
    glDisable2(GL_CULL_FACE);
    glEnable2(GL_BLEND);
    glBlendFunc2(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(false);
    t.begin();
    for (int pass = 0; pass < 2; ++pass) {          // 外层辉光 + 内芯
        const float w = pass ? 0.08f : 0.35f;
        t.color(pass ? 255 : 150, pass ? 255 : 170, 255, pass ? 255 : 110);
        float x = bx, z = bz;
        for (int i = 0; i < 12; ++i) {
            const float nx = bx + (hash(i, 7, 1) - 0.5f) * 3.0f, nz = bz + (hash(i, 13, 2) - 0.5f) * 3.0f;
            const float y0 = by + i * 5.0f, y1 = y0 + 5.0f;
            t.vertex(x - w, y0, z); t.vertex(x + w, y0, z); t.vertex(nx + w, y1, nz); t.vertex(nx - w, y1, nz);
            t.vertex(x, y0, z - w); t.vertex(x, y0, z + w); t.vertex(nx, y1, nz + w); t.vertex(nx, y1, nz - w);
            x = nx;
            z = nz;
        }
    }
    t.draw();
    glDepthMask(true);
    glBlendFunc2(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable2(GL_BLEND);
    glEnable2(GL_CULL_FACE);
    glEnable2(GL_TEXTURE_2D);
}
