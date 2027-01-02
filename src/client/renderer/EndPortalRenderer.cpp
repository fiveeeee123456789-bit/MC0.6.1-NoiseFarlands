#include "EndPortalRenderer.h"
#include "Tesselator.h"
#include "Textures.h"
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

void renderEndPortals(Level* level, Textures* textures, Mob* camera, float a) {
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

    // 原版做法：同一张星空贴图叠很多层，越深的层视差越小、颜色越暗
    static const unsigned char COLOR[8][3] = {
        { 32, 110, 140 }, { 45, 150, 140 }, { 60, 190, 170 }, { 80, 140, 200 },
        { 100, 210, 190 }, { 70, 110, 190 }, { 140, 220, 210 }, { 120, 180, 220 } };
    const float time = getTimeS();
    glEnable2(GL_TEXTURE_2D);
    textures->loadAndBindTexture("environment/end_portal.png");
    glTexParameteri2(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri2(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glEnable2(GL_BLEND);
    glBlendFunc2(GL_ONE, GL_ONE);
    glDepthMask(false);
    t.begin();
    for (size_t i = 0; i < blocks.size(); ++i) {
        const Block& b = blocks[i];
        const float plane = (float)(b.y + 0.75 - cy);        // 相机坐标下的高度（在相机下方为负）
        if (plane > -0.05f) continue;
        const float x0 = (float)(b.x - cx), z0 = (float)(b.z - cz);
        for (int layer = 0; layer < 8; ++layer) {
            const float depth = 1.5f + (7 - layer) * 2.5f;
            const float s = (plane - depth) / plane;          // 视线延伸到该层的放大倍数
            const float size = 4.0f + (7 - layer) * 1.5f;     // 贴图覆盖的世界尺寸
            const float angle = layer * 2.4f, drift = time * (0.15f + layer * 0.03f);
            const double ox = cx + std::cos(angle) * drift, oz = cz + std::sin(angle) * drift;
            // 取小数部分，避免远处坐标丢精度
            double u = (x0 * s + ox) / size, v = (z0 * s + oz) / size;
            u -= std::floor(u);
            v -= std::floor(v);
            const float du = s / size;
            const float k = 0.25f + layer * 0.07f;
            t.color((int)(COLOR[layer][0] * k), (int)(COLOR[layer][1] * k), (int)(COLOR[layer][2] * k), 255);
            const float y = plane + 0.002f;
            t.vertexUV(x0, y, z0, (float)u, (float)v);
            t.vertexUV(x0, y, z0 + 1, (float)u, (float)v + du);
            t.vertexUV(x0 + 1, y, z0 + 1, (float)u + du, (float)v + du);
            t.vertexUV(x0 + 1, y, z0, (float)u + du, (float)v);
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

void renderRain(Level* level, Textures* textures, Mob* camera, float a) {
    if (level->stormTicks <= 0) return;
    const double cx = camera->xOld + (camera->x - camera->xOld) * a;
    const double cy = camera->yOld + (camera->y - camera->yOld) * a;
    const double cz = camera->zOld + (camera->z - camera->zOld) * a;
    const float yaw = camera->yRot * Mth::DEGRAD;
    const float sx = std::cos(yaw) * 0.22f, sz = std::sin(yaw) * 0.22f;   // 雨丝面向相机
    const float time = getTimeS();

    Tesselator& t = Tesselator::instance;
    textures->loadAndBindTexture("environment/rain.png");
    glEnable2(GL_BLEND);
    glBlendFunc2(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable2(GL_CULL_FACE);
    glDisable2(GL_ALPHA_TEST);
    glDepthMask(false);
    t.begin();
    t.color(190, 205, 255, 110);
    const int64_t bx = Mth::floor64(cx), bz = Mth::floor64(cz);
    for (int64_t x = bx - 6; x <= bx + 6; ++x)
        for (int64_t z = bz - 6; z <= bz + 6; ++z) {
            if (!level->hasChunk(x >> 4, z >> 4)) continue;
            const int ground = level->getHeightmap(x, z);       // 屋顶下面不下雨
            const float phase = hash((int)x, (int)z, 5);
            for (int k = 0; k < 4; ++k) {
                float top = 12.0f - std::fmod(time * 9.0f + phase * 12.0f + k * 3.0f, 12.0f);
                const double wy = cy - 4 + top;
                if (wy - 2 < ground) continue;
                const float px = (float)(x + 0.5 - cx) + (phase - 0.5f) * 0.6f, pz = (float)(z + 0.5 - cz);
                const float y0 = (float)(wy - cy), y1 = y0 - 2.0f;
                const float u = (int)(phase * 4 + k) % 4 * 0.25f;
                t.vertexUV(px - sx * 0.5f, y0, pz - sz * 0.5f, u, 4 / 32.0f);
                t.vertexUV(px - sx * 0.5f, y1, pz - sz * 0.5f, u, 28 / 32.0f);
                t.vertexUV(px + sx * 0.5f, y1, pz + sz * 0.5f, u + 0.25f, 28 / 32.0f);
                t.vertexUV(px + sx * 0.5f, y0, pz + sz * 0.5f, u + 0.25f, 4 / 32.0f);
            }
        }
    t.draw();
    glDepthMask(true);
    glDisable2(GL_BLEND);
    glEnable2(GL_ALPHA_TEST);
    glEnable2(GL_CULL_FACE);
}

void renderEndSky(Textures* textures) {
    Tesselator& t = Tesselator::instance;
    glDisable2(GL_FOG);
    glDisable2(GL_ALPHA_TEST);
    glDisable2(GL_BLEND);
    glDisable2(GL_CULL_FACE);
    glDepthMask(false);
    glEnable2(GL_TEXTURE_2D);
    textures->loadAndBindTexture("environment/end_sky.png");
    glTexParameteri2(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri2(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    t.begin();
    t.color(40, 40, 40, 255);
    const float d = 60, r = 16;
    for (int face = 0; face < 6; ++face) {
        static const signed char P[6][4][3] = {
            {{-1,-1,-1},{-1,-1,1},{1,-1,1},{1,-1,-1}}, {{-1,1,1},{-1,1,-1},{1,1,-1},{1,1,1}},
            {{-1,1,-1},{-1,-1,-1},{1,-1,-1},{1,1,-1}}, {{1,1,1},{1,-1,1},{-1,-1,1},{-1,1,1}},
            {{-1,1,1},{-1,-1,1},{-1,-1,-1},{-1,1,-1}}, {{1,1,-1},{1,-1,-1},{1,-1,1},{1,1,1}} };
        static const float U[4][2] = { {0,0}, {0,1}, {1,1}, {1,0} };
        for (int k = 0; k < 4; ++k)
            t.vertexUV(P[face][k][0] * d, P[face][k][1] * d, P[face][k][2] * d, U[k][0] * r, U[k][1] * r);
    }
    t.draw();
    glDepthMask(true);
    glEnable2(GL_CULL_FACE);
    glEnable2(GL_ALPHA_TEST);
    glEnable2(GL_FOG);
}
