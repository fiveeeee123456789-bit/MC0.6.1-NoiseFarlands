#include "TileRenderer.h"
#include "Chunk.h"
#include "../Minecraft.h"
#include "Tesselator.h"
#include "SmoothLight.h"
#include "../../world/level/tile/EndPortalTiles.h"

#include "../../world/level/LevelSource.h"
#include "../../world/level/tile/Tile.h"
#include "../../world/level/tile/DoorTile.h"
#include "../../world/level/tile/LiquidTile.h"
#include "../../world/level/tile/FenceTile.h"
#include "../../world/level/tile/FenceGateTile.h"
#include "../../world/level/tile/ThinFenceTile.h"
#include "../../world/level/tile/BedTile.h"
#include "../../world/level/tile/StemTile.h"
#include "../../world/level/tile/StairTile.h"
#include "../../world/Direction.h"
#include "../../world/Facing.h"
#include "tileentity/TileEntityRenderer.h"
#include "EntityTileRenderer.h"

// ========== 条纹修复开关 ==========
bool TileRenderer::stripeRepairEnabled = false;

// ========== 辅助函数：根据修复开关决定渲染用的坐标 ==========
static inline void getRenderCoords(int64_t x, int64_t y, int64_t z, float& outX, float& outY, float& outZ) {
    if (TileRenderer::stripeRepairEnabled) {
        // 关键：使用 uint64_t 确保负数也能正确取模（得到 0~15 之间的值）
        outX = (float)((uint64_t)x & 15ULL);
        outY = (float)y;   // Y 轴通常不会溢出，但保持类型一致
        outZ = (float)((uint64_t)z & 15ULL);
    } else {
        outX = (float)x;
        outY = (float)y;
        outZ = (float)z;
    }
}

TileRenderer::TileRenderer( LevelSource* level /* = NULL */ )
:	level(level),
	fixedTexture(-1),
	xFlipTexture(false),
	noCulling(false),
	applyAmbienceOcclusion(false),
	_flipQuad(false),
	_cacheX(0), _cacheY(0), _cacheZ(0)
{
}

bool TileRenderer::tesselateBlockInWorld(Tile* tt, int64_t x, int64_t y, int64_t z) {
	int64_t col = tt->getColor(level, x, y, z);
	float r = ((col >> 16) & 0xff) / 255.0f;
	float g = ((col >> 8) & 0xff) / 255.0f;
	float b = ((col) & 0xff) / 255.0f;

	if (Minecraft::useAmbientOcclusion) {
		return tesselateBlockInWorldWithAmbienceOcclusion(tt, x, y, z, r, g, b);
	} else {
		return tesselateBlockInWorld(tt, x, y, z, r, g, b);
	}
}

bool TileRenderer::tesselateBlockInWorld( Tile* tt, int64_t x, int64_t y, int64_t z, float r, float g, float b )
{
	applyAmbienceOcclusion = false;
	float xf, yf, zf;
	getRenderCoords(x, y, z, xf, yf, zf);

	Tesselator& t = Tesselator::instance;

	bool changed = false;
	float c10 = 0.5f;
	float c11 = 1;
	float c2 = 0.8f;
	float c3 = 0.6f;

	float r11 = c11 * r;
	float g11 = c11 * g;
	float b11 = c11 * b;

	if (tt == (Tile*)Tile::grass) {
		r = g = b = 1.0f;
	}

	float r10 = c10 * r;
	float r2 = c2 * r;
	float r3 = c3 * r;
	float g10 = c10 * g;
	float g2 = c2 * g;
	float g3 = c3 * g;
	float b10 = c10 * b;
	float b2 = c2 * b;
	float b3 = c3 * b;

	float centerBrightness = tt->getBrightness(level, x, y, z);

	if (noCulling || tt->shouldRenderFace(level, x, y - 1, z, Facing::DOWN)) {
		float br = tt->getBrightness(level, x, y - 1, z);
		t.color(r10 * br, g10 * br, b10 * br);
		renderFaceDown(tt, xf, yf, zf, tt->getTexture(level, x, y, z, 0));
		changed = true;
	}
	if (noCulling || tt->shouldRenderFace(level, x, y + 1, z, Facing::UP)) {
		float br = tt->getBrightness(level, x, y + 1, z);
		if (tt->yy1 != 1 && !tt->material->isLiquid()) br = centerBrightness;
		t.color(r11 * br, g11 * br, b11 * br);
		renderFaceUp(tt, xf, yf, zf, tt->getTexture(level, x, y, z, 1));
		changed = true;
	}
	if (noCulling || tt->shouldRenderFace(level, x, y, z - 1, Facing::NORTH)) {
		float br = tt->getBrightness(level, x, y, z - 1);
		if (tt->zz0 > 0) br = centerBrightness;
		t.color(r2 * br, g2 * br, b2 * br);
		renderNorth(tt, xf, yf, zf, tt->getTexture(level, x, y, z, 2));
		changed = true;
	}
	if (noCulling || tt->shouldRenderFace(level, x, y, z + 1, Facing::SOUTH)) {
		float br = tt->getBrightness(level, x, y, z + 1);
		if (tt->zz1 < 1) br = centerBrightness;
		t.color(r2 * br, g2 * br, b2 * br);
		renderSouth(tt, xf, yf, zf, tt->getTexture(level, x, y, z, 3));
		changed = true;
	}
	if (noCulling || tt->shouldRenderFace(level, x - 1, y, z, Facing::WEST)) {
		float br = tt->getBrightness(level, x - 1, y, z);
		if (tt->xx0 > 0) br = centerBrightness;
		t.color(r3 * br, g3 * br, b3 * br);
		renderWest(tt, xf, yf, zf, tt->getTexture(level, x, y, z, 4));
		changed = true;
	}
	if (noCulling || tt->shouldRenderFace(level, x + 1, y, z, Facing::EAST)) {
		float br = tt->getBrightness(level, x + 1, y, z);
		if (tt->xx1 < 1) br = centerBrightness;
		t.color(r3 * br, g3 * br, b3 * br);
		renderEast(tt, xf, yf, zf, tt->getTexture(level, x, y, z, 5));
		changed = true;
	}
	return changed;
}

void TileRenderer::tesselateInWorld( Tile* tile, int64_t x, int64_t y, int64_t z, int64_t fixedTexture )
{
	this->fixedTexture = fixedTexture;
	tesselateInWorld(tile, x, y, z);
	this->fixedTexture = -1;
}

bool TileRenderer::tesselateInWorld( Tile* tt, int64_t x, int64_t y, int64_t z )
{
	int64_t shape = tt->getRenderShape();
	tt->updateShape(level, x, y, z);

	if (shape == Tile::SHAPE_BLOCK) {
		return tesselateBlockInWorld(tt, x, y, z);
	} else if (shape == Tile::SHAPE_END_FRAME) {
		EndPortalFrameTile* frame = (EndPortalFrameTile*)tt;
		bool changed = tesselateBlockInWorld(tt, x, y, z);
		if (level->getData(x, y, z) & EndPortalFrameTile::EYE_BIT) {
			frame->setEyeShape();
			frame->drawingEye = true;
			changed |= tesselateBlockInWorld(tt, x, y, z);
			frame->drawingEye = false;
			frame->setFrameShape();
		}
		return changed;
	} else if (shape == Tile::SHAPE_FIRE) {
		// 四片向内倾斜的火焰，两面都画
		Tesselator& t = Tesselator::instance;
		float ox, oy, oz;
		getRenderCoords(x, y, z, ox, oy, oz);
		t.color(1.0f, 1.0f, 1.0f);
		for (int side = 0; side < 4; ++side) {
			const int tex = (side & 1) ? 15 + 2 * 16 : 15 + 1 * 16;
			const float u0 = (tex % 16) * 16 / 256.0f, u1 = u0 + 15.99f / 256.0f;
			const float v0 = (tex / 16) * 16 / 256.0f, v1 = v0 + 15.99f / 256.0f;
			const float lean = 0.3f, h = 1.35f;
			float ax, az, bx, bz, ix = 0, iz = 0;
			if (side == 0)      { ax = 0; az = 0; bx = 1; bz = 0; iz = lean; }
			else if (side == 1) { ax = 1; az = 0; bx = 1; bz = 1; ix = -lean; }
			else if (side == 2) { ax = 1; az = 1; bx = 0; bz = 1; iz = -lean; }
			else                { ax = 0; az = 1; bx = 0; bz = 0; ix = lean; }
			const float p[4][5] = {
				{ ox + ax + ix, oy + h, oz + az + iz, u0, v0 }, { ox + ax, oy, oz + az, u0, v1 },
				{ ox + bx, oy, oz + bz, u1, v1 }, { ox + bx + ix, oy + h, oz + bz + iz, u1, v0 } };
			for (int k = 0; k < 4; ++k) t.vertexUV(p[k][0], p[k][1], p[k][2], p[k][3], p[k][4]);
			for (int k = 3; k >= 0; --k) t.vertexUV(p[k][0], p[k][1], p[k][2], p[k][3], p[k][4]);
		}
		return true;
	} else if (shape == Tile::SHAPE_WATER) {
		return tesselateWaterInWorld(tt, x, y, z);
    } else if (shape == Tile::SHAPE_CACTUS) {
        return tesselateCactusInWorld(tt, x, y, z);
	} else if (shape == Tile::SHAPE_CROSS_TEXTURE) {
		return tesselateCrossInWorld(tt, x, y, z);
	} else if(shape == Tile::SHAPE_STEM) {
		return tesselateStemInWorld(tt, x, y, z);
	} else if (shape == Tile::SHAPE_ROWS) {
        return tesselateRowInWorld(tt, x, y, z);
	} else if (shape == Tile::SHAPE_TORCH) {
		return tesselateTorchInWorld(tt, x, y, z);
	} else if (shape == Tile::SHAPE_LADDER) {
		return tesselateLadderInWorld(tt, x, y, z);
	} else if (shape == Tile::SHAPE_DOOR) {
		return tesselateDoorInWorld(tt, x, y, z);
	} else if (shape == Tile::SHAPE_STAIRS) {
		return tesselateStairsInWorld((StairTile*)tt, x, y, z);
    } else if (shape == Tile::SHAPE_FENCE) {
        return tesselateFenceInWorld((FenceTile*)tt, x, y, z);
	} else if (shape == Tile::SHAPE_FENCE_GATE) {
		return tesselateFenceGateInWorld((FenceGateTile*) tt, x, y, z);
	} else if (shape == Tile::SHAPE_IRON_FENCE) {
		return tesselateThinFenceInWorld((ThinFenceTile*) tt, x, y, z);
	} else if(shape == Tile::SHAPE_BED) {
		return tesselateBedInWorld(tt, x, y, z);
	} else {
		return false;
	}
}

void TileRenderer::tesselateInWorldNoCulling( Tile* tile, int64_t x, int64_t y, int64_t z )
{
	noCulling = true;
	tesselateInWorld(tile, x, y, z);
	noCulling = false;
}

bool TileRenderer::tesselateTorchInWorld( Tile* tt, int64_t x, int64_t y, int64_t z )
{
	int64_t dir = level->getData(x, y, z);
	Tesselator& t = Tesselator::instance;

	float br = tt->getBrightness(level, x, y, z);
	if (Tile::lightEmission[tt->id] > 0) br = 1.0f;
	t.color(br, br, br);

	float r = 0.40f;
	float r2 = 0.5f - r;
	float h = 0.20f;

	float xf, yf, zf;
	getRenderCoords(x, y, z, xf, yf, zf);

	if (dir == 1) {
		tesselateTorch(tt, xf - r2, yf + h, zf, -r, 0);
	} else if (dir == 2) {
		tesselateTorch(tt, xf + r2, yf + h, zf, +r, 0);
	} else if (dir == 3) {
		tesselateTorch(tt, xf, yf + h, zf - r2, 0, -r);
	} else if (dir == 4) {
		tesselateTorch(tt, xf, yf + h, zf + r2, 0, +r);
	} else {
		tesselateTorch(tt, xf, yf, zf, 0, 0);
	}
	return true;
}

bool TileRenderer::tesselateLadderInWorld( Tile* tt, int64_t x, int64_t y, int64_t z )
{
	Tesselator& t = Tesselator::instance;
	int64_t tex = tt->getTexture(0);
	if (fixedTexture >= 0) tex = fixedTexture;

	float br = tt->getBrightness(level, x, y, z);
	t.color(br, br, br);
	int64_t xt = ((tex & 0xf) << 4);
	int64_t yt = tex & 0xf0;
	float u0 = (xt) / 256.0f;
	float u1 = (xt + 15.99f) / 256.0f;
	float v0 = (yt) / 256.0f;
	float v1 = (yt + 15.99f) / 256.0f;

	int64_t face = level->getData(x, y, z);
	float o = 0 / 16.0f;
	float r = 0.05f;

	float xf, yf, zf;
	getRenderCoords(x, y, z, xf, yf, zf);

	if (face == 5) {
		t.vertexUV(xf + r, yf + 1 + o, zf + 1 + o, u0, v0);
		t.vertexUV(xf + r, yf + 0 - o, zf + 1 + o, u0, v1);
		t.vertexUV(xf + r, yf + 0 - o, zf + 0 - o, u1, v1);
		t.vertexUV(xf + r, yf + 1 + o, zf + 0 - o, u1, v0);
	}
	if (face == 4) {
		t.vertexUV(xf + 1 - r, yf + 0 - o, zf + 1 + o, u1, v1);
		t.vertexUV(xf + 1 - r, yf + 1 + o, zf + 1 + o, u1, v0);
		t.vertexUV(xf + 1 - r, yf + 1 + o, zf + 0 - o, u0, v0);
		t.vertexUV(xf + 1 - r, yf + 0 - o, zf + 0 - o, u0, v1);
	}
	if (face == 3) {
		t.vertexUV(xf + 1 + o, yf + 0 - o, zf + r, u1, v1);
		t.vertexUV(xf + 1 + o, yf + 1 + o, zf + r, u1, v0);
		t.vertexUV(xf + 0 - o, yf + 1 + o, zf + r, u0, v0);
		t.vertexUV(xf + 0 - o, yf + 0 - o, zf + r, u0, v1);
	}
	if (face == 2) {
		t.vertexUV(xf + 1 + o, yf + 1 + o, zf + 1 - r, u0, v0);
		t.vertexUV(xf + 1 + o, yf + 0 - o, zf + 1 - r, u0, v1);
		t.vertexUV(xf + 0 - o, yf + 0 - o, zf + 1 - r, u1, v1);
		t.vertexUV(xf + 0 - o, yf + 1 + o, zf + 1 - r, u1, v0);
	}
	return true;
}

bool TileRenderer::tesselateCrossInWorld( Tile* tt, int64_t x, int64_t y, int64_t z )
{
	Tesselator& t = Tesselator::instance;
	float br = tt->getBrightness(level, x, y, z);
	int64_t col = tt->getColor(level, x, y, z);
	float r = ((col >> 16) & 0xff) / 255.0f;
	float g = ((col >> 8) & 0xff) / 255.0f;
	float b = ((col) & 0xff) / 255.0f;
	t.color(br * r, br * g, br * b);

	float xf, yf, zf;
	getRenderCoords(x, y, z, xf, yf, zf);

	if (tt == Tile::tallgrass) {
		long seed = (x * 3129871) ^ (z * 116129781l) ^ (y);
		seed = seed * seed * 42317861 + seed * 11;
		xf += ((((seed >> 16) & 0xf) / 15.0f) - 0.5f) * 0.5f;
		yf += ((((seed >> 20) & 0xf) / 15.0f) - 1.0f) * 0.2f;
		zf += ((((seed >> 24) & 0xf) / 15.0f) - 0.5f) * 0.5f;
	}

	tesselateCrossTexture(tt, level->getData(x, y, z), xf, yf, zf);
	return true;
}

bool TileRenderer::tesselateStemInWorld( Tile* _tt, int64_t x, int64_t y, int64_t z ) {
	StemTile* tt = (StemTile*) _tt;
	Tesselator& t = Tesselator::instance;
	float br = tt->getBrightness(level, x, y, z);
	int64_t col = tt->getColor(level, x, y, z);
	float r = ((col >> 16) & 0xff) / 255.0f;
	float g = ((col >> 8) & 0xff) / 255.0f;
	float b = ((col) & 0xff) / 255.0f;
	t.color(br * r, br * g, br * b);

	float xf, yf, zf;
	getRenderCoords(x, y, z, xf, yf, zf);

	tt->updateShape(level, x, y, z);
	int64_t dir = tt->getConnectDir(level, x, y, z);
	if (dir < 0) {
		tesselateStemTexture(tt, level->getData(x, y, z), tt->yy1, xf, yf - 1 / 16.0f, zf);
	} else {
		tesselateStemTexture(tt, level->getData(x, y, z), 0.5f, xf, yf - 1 / 16.0f, zf);
		tesselateStemDirTexture(tt, level->getData(x, y, z), dir, tt->yy1, xf, yf - 1 / 16.0f, zf);
	}
	return true;
}

void TileRenderer::tesselateTorch( Tile* tt, float x, float y, float z, float xxa, float zza )
{
	// 此函数接收的已经是局部坐标，无需再转
	Tesselator& t = Tesselator::instance;
	int64_t tex = tt->getTexture(0);
	if (fixedTexture >= 0) tex = fixedTexture;
	int64_t xt = (tex & 0xf) << 4;
	int64_t yt = tex & 0xf0;
	float u0 = (xt) / 256.0f;
	float u1 = (xt + 15.99f) / 256.0f;
	float v0 = (yt) / 256.0f;
	float v1 = (yt + 15.99f) / 256.0f;

	float uc0 = u0 + 7 / 256.0f;
	float vc0 = v0 + 6 / 256.0f;
	float uc1 = u0 + 9 / 256.0f;
	float vc1 = v0 + 8 / 256.0f;
	x += 0.5f;
	z += 0.5f;

	float x0 = x - 0.5f;
	float x1 = x + 0.5f;
	float z0 = z - 0.5f;
	float z1 = z + 0.5f;
	float r = 1 / 16.0f;
	float h = 10.0f / 16.0f;

	t.vertexUV(x + xxa * (1 - h) - r, y + h, z + zza * (1 - h) - r, uc0, vc0);
	t.vertexUV(x + xxa * (1 - h) - r, y + h, z + zza * (1 - h) + r, uc0, vc1);
	t.vertexUV(x + xxa * (1 - h) + r, y + h, z + zza * (1 - h) + r, uc1, vc1);
	t.vertexUV(x + xxa * (1 - h) + r, y + h, z + zza * (1 - h) - r, uc1, vc0);

	t.vertexUV(x - r, y + 1, z0, u0, v0);
	t.vertexUV(x - r + xxa, y + 0, z0 + zza, u0, v1);
	t.vertexUV(x - r + xxa, y + 0, z1 + zza, u1, v1);
	t.vertexUV(x - r, y + 1, z1, u1, v0);

	t.vertexUV(x + r, y + 1, z1, u0, v0);
	t.vertexUV(x + xxa + r, y + 0, z1 + zza, u0, v1);
	t.vertexUV(x + xxa + r, y + 0, z0 + zza, u1, v1);
	t.vertexUV(x + r, y + 1, z0, u1, v0);

	t.vertexUV(x0, y + 1, z + r, u0, v0);
	t.vertexUV(x0 + xxa, y + 0, z + r + zza, u0, v1);
	t.vertexUV(x1 + xxa, y + 0, z + r + zza, u1, v1);
	t.vertexUV(x1, y + 1, z + r, u1, v0);

	t.vertexUV(x1, y + 1, z - r, u0, v0);
	t.vertexUV(x1 + xxa, y + 0, z - r + zza, u0, v1);
	t.vertexUV(x0 + xxa, y + 0, z - r + zza, u1, v1);
	t.vertexUV(x0, y + 1, z - r, u1, v0);
}

void TileRenderer::tesselateCrossTexture( Tile* tt, int64_t data, float x, float y, float z )
{
	Tesselator& t = Tesselator::instance;
	int64_t tex = tt->getTexture(0, data);
	if (fixedTexture >= 0) tex = fixedTexture;
	int64_t xt = (tex & 0xf) << 4;
	int64_t yt = tex & 0xf0;
	float u0 = (xt) / 256.0f;
	float u1 = (xt + 15.99f) / 256.0f;
	float v0 = (yt) / 256.0f;
	float v1 = (yt + 15.99f) / 256.0f;

	float x0 = x + 0.5f - 0.45f;
	float x1 = x + 0.5f + 0.45f;
	float z0 = z + 0.5f - 0.45f;
	float z1 = z + 0.5f + 0.45f;

	t.vertexUV(x0, y + 1, z0, u0, v0);
	t.vertexUV(x0, y + 0, z0, u0, v1);
	t.vertexUV(x1, y + 0, z1, u1, v1);
	t.vertexUV(x1, y + 1, z1, u1, v0);

	t.vertexUV(x1, y + 1, z1, u0, v0);
	t.vertexUV(x1, y + 0, z1, u0, v1);
	t.vertexUV(x0, y + 0, z0, u1, v1);
	t.vertexUV(x0, y + 1, z0, u1, v0);

	t.vertexUV(x0, y + 1, z1, u0, v0);
	t.vertexUV(x0, y + 0, z1, u0, v1);
	t.vertexUV(x1, y + 0, z0, u1, v1);
	t.vertexUV(x1, y + 1, z0, u1, v0);

	t.vertexUV(x1, y + 1, z0, u0, v0);
	t.vertexUV(x1, y + 0, z0, u0, v1);
	t.vertexUV(x0, y + 0, z1, u1, v1);
	t.vertexUV(x0, y + 1, z1, u1, v0);
}

void TileRenderer::tesselateStemTexture( Tile* tt, int64_t data, float h, float x, float y, float z ) {
	Tesselator& t = Tesselator::instance;
	int64_t tex = tt->getTexture(0, data);
	if(fixedTexture >= 0) tex = fixedTexture;
	int64_t xt = (tex & 0xf) << 4;
	int64_t yt = tex & 0xf0;
	float u0 = (xt) / 256.0f;
	float u1 = (xt + 15.99f) / 256.0f;
	float v0 = (yt) / 256.0f;
	float v1 = (yt + 15.99f * h) / 256.0f;

	float x0 = x + 0.5f - 0.45f;
	float x1 = x + 0.5f + 0.45f;
	float z0 = z + 0.5f - 0.45f;
	float z1 = z + 0.5f + 0.45f;

	t.vertexUV(x0, y + h, z0, u0, v0);
	t.vertexUV(x0, y + 0, z0, u0, v1);
	t.vertexUV(x1, y + 0, z1, u1, v1);
	t.vertexUV(x1, y + h, z1, u1, v0);

	t.vertexUV(x1, y + h, z1, u0, v0);
	t.vertexUV(x1, y + 0, z1, u0, v1);
	t.vertexUV(x0, y + 0, z0, u1, v1);
	t.vertexUV(x0, y + h, z0, u1, v0);

	t.vertexUV(x0, y + h, z1, u0, v0);
	t.vertexUV(x0, y + 0, z1, u0, v1);
	t.vertexUV(x1, y + 0, z0, u1, v1);
	t.vertexUV(x1, y + h, z0, u1, v0);

	t.vertexUV(x1, y + h, z0, u0, v0);
	t.vertexUV(x1, y + 0, z0, u0, v1);
	t.vertexUV(x0, y + 0, z1, u1, v1);
	t.vertexUV(x0, y + h, z1, u1, v0);
}

void TileRenderer::tesselateStemDirTexture( Tile* tt, int64_t data, int64_t dir, float h, float x, float y, float z ) {
	Tesselator& t = Tesselator::instance;
	int64_t tex = tt->getTexture(0, data) + 16;
	if (fixedTexture >= 0) tex = fixedTexture;
	int64_t xt = (tex & 0xf) << 4;
	int64_t yt = tex & 0xf0;
	float u0 = (xt) / 256.0f;
	float u1 = (xt + 15.99f) / 256.0f;
	float v0 = (yt) / 256.0f;
	float v1 = (yt + 15.99f * h) / 256.0f;

	float x0 = x + 0.5f - 0.5f;
	float x1 = x + 0.5f + 0.5f;
	float z0 = z + 0.5f - 0.5f;
	float z1 = z + 0.5f + 0.5f;
	float xm = x + 0.5f;
	float zm = z + 0.5f;

	if ((dir + 1) / 2 % 2 == 1) {
		float tmp = u1;
		u1 = u0;
		u0 = tmp;
	}
	if (dir < 2) {
		t.vertexUV(x0, y + h, zm, u0, v0);
		t.vertexUV(x0, y + 0, zm, u0, v1);
		t.vertexUV(x1, y + 0, zm, u1, v1);
		t.vertexUV(x1, y + h, zm, u1, v0);
		t.vertexUV(x1, y + h, zm, u1, v0);
		t.vertexUV(x1, y + 0, zm, u1, v1);
		t.vertexUV(x0, y + 0, zm, u0, v1);
		t.vertexUV(x0, y + h, zm, u0, v0);
	} else {
		t.vertexUV(xm, y + h, z1, u0, v0);
		t.vertexUV(xm, y + 0, z1, u0, v1);
		t.vertexUV(xm, y + 0, z0, u1, v1);
		t.vertexUV(xm, y + h, z0, u1, v0);
		t.vertexUV(xm, y + h, z0, u1, v0);
		t.vertexUV(xm, y + 0, z0, u1, v1);
		t.vertexUV(xm, y + 0, z1, u0, v1);
		t.vertexUV(xm, y + h, z1, u0, v0);
	}
}

float TileRenderer::getWaterHeight( int64_t x, int64_t y, int64_t z, const Material* m )
{
    int64_t count = 0;
    float h = 0;
    for (int64_t i = 0; i < 4; i++) {
        int64_t xx = x - (i & 1);
        int64_t yy = y;
        int64_t zz = z - ((i >> 1) & 1);
        if (level->getMaterial(xx, yy + 1, zz) == m) {
            return 1;
        }
        const Material* tm = level->getMaterial(xx, yy, zz);
        if (tm == m) {
            int64_t d = level->getData(xx, yy, zz);
            if (d >= 8 || d == 0) {
                h += (LiquidTile::getHeight(d)) * 10;
                count += 10;
            }
            h += LiquidTile::getHeight(d);
            count++;
        } else if (!tm->isSolid()) {
            h += 1;
            count++;
        }
    }
    return 1 - h / count;
}

bool TileRenderer::tesselateWaterInWorld( Tile* tt, int64_t x, int64_t y, int64_t z )
{
    Tesselator& t = Tesselator::instance;
    float xf, yf, zf;
    getRenderCoords((int64_t)x, y, (int64_t)z, xf, yf, zf);

    bool up = tt->shouldRenderFace(level, x, y + 1, z, 1);
    bool down = tt->shouldRenderFace(level, x, y - 1, z, 0);

    bool dirs[4];
    dirs[0] = tt->shouldRenderFace(level, x, y, z - 1, 2);
    dirs[1] = tt->shouldRenderFace(level, x, y, z + 1, 3);
    dirs[2] = tt->shouldRenderFace(level, x - 1, y, z, 4);
    dirs[3] = tt->shouldRenderFace(level, x + 1, y, z, 5);

    if (!up && !down && !dirs[0] && !dirs[1] && !dirs[2] && !dirs[3]) return false;

    bool changed = false;
    float c10 = 0.5f;
    float c11 = 1;
    float c2 = 0.8f;
    float c3 = 0.6f;

    const float yo0 = 0;
    const float yo1 = 1;

    const Material* m = tt->material;
    int64_t data = level->getData(x, y, z);

    float h0 = getWaterHeight(x, y, z, m);
    float h1 = getWaterHeight(x, y, z + 1, m);
    float h2 = getWaterHeight(x + 1, y, z + 1, m);
    float h3 = getWaterHeight(x + 1, y, z, m);

    if (noCulling || up) {
        changed = true;
        int64_t tex = tt->getTexture(1, data);
        float angle = (float) LiquidTile::getSlopeAngle(level, x, y, z, m);
        if (angle > -999) {
            tex = tt->getTexture(2, data);
        }
        int64_t xt = (tex & 0xf) << 4;
        int64_t yt = tex & 0xf0;

        float uc = (xt + 0.5f * 16) / 256.0f;
        float vc = (yt + 0.5f * 16) / 256.0f;
        if (angle < -999) {
            angle = 0;
        } else {
            uc = (xt + 1 * 16) / 256.0f;
            vc = (yt + 1 * 16) / 256.0f;
        }
        float s = (Mth::sin(angle) * 8) / 256.5f;
        float c = (Mth::cos(angle) * 8) / 256.5f;

        float br = tt->getBrightness(level, x, y, z);
        t.color(c11 * br, c11 * br, c11 * br);
        t.vertexUV(xf + 0, yf + h0, zf + 0, uc - c - s, vc - c + s);
        t.vertexUV(xf + 0, yf + h1, zf + 1, uc - c + s, vc + c + s);
        t.vertexUV(xf + 1, yf + h2, zf + 1, uc + c + s, vc + c - s);
        t.vertexUV(xf + 1, yf + h3, zf + 0, uc + c - s, vc - c - s);
    }

    if (noCulling || down) {
        float br = tt->getBrightness(level, x, y - 1, z);
        t.color(c10 * br, c10 * br, c10 * br);
        renderFaceDown(tt, xf, yf, zf, tt->getTexture(0));
        changed = true;
    }

    for (int64_t face = 0; face < 4; face++) {
        int64_t xt = x;
        int64_t yt = y;
        int64_t zt = z;

        if (face == 0) zt--;
        if (face == 1) zt++;
        if (face == 2) xt--;
        if (face == 3) xt++;

        int64_t tex = tt->getTexture(face + 2, data);
        int64_t xTex = (tex & 0xf) << 4;
        int64_t yTex = tex & 0xf0;

        if (noCulling || dirs[face]) {
            float hh0;
            float hh1;
            float x0, z0, x1, z1;
            if (face == 0) {
                hh0 = h0;
                hh1 = h3;
                x0 = xf;
                x1 = xf + 1;
                z0 = zf;
                z1 = zf;
            } else if (face == 1) {
                hh0 = h2;
                hh1 = h1;
                x0 = xf + 1;
                x1 = xf;
                z0 = zf + 1;
                z1 = zf + 1;
            } else if (face == 2) {
                hh0 = h1;
                hh1 = h0;
                x0 = xf;
                x1 = xf;
                z0 = zf + 1;
                z1 = zf;
            } else {
                hh0 = h3;
                hh1 = h2;
                x0 = xf + 1;
                x1 = xf + 1;
                z0 = zf;
                z1 = zf + 1;
            }

            changed = true;
            float u0 = (xTex + 0 * 16) / 256.0f;
            float u1 = (xTex + 1 * 16 - 0.01f) / 256.0f;
            float v01 = (yTex + (1 - hh0) * 16) / 256.0f;
            float v02 = (yTex + (1 - hh1) * 16) / 256.0f;
            float v1 = (yTex + 1 * 16 - 0.01f) / 256.0f;

            float br = tt->getBrightness(level, xt, yt, zt);
            if (face < 2) br *= c2;
            else br *= c3;

            t.color(c11 * br, c11 * br, c11 * br);
            t.vertexUV(x0, yf + hh0, z0, u0, v01);
            t.vertexUV(x1, yf + hh1, z1, u1, v02);
            t.vertexUV(x1, yf + 0, z1, u1, v1);
            t.vertexUV(x0, yf + 0, z0, u0, v1);
        }
    }

    tt->yy0 = yo0;
    tt->yy1 = yo1;
    return changed;
}

void TileRenderer::renderBlock(Tile* tt, LevelSource* level, int64_t x, int64_t y, int64_t z) {
    float c10 = 0.5f;
    float c11 = 1;
    float c2 = 0.8f;
    float c3 = 0.6f;

    Tesselator& t = Tesselator::instance;
    t.begin();

    float center = tt->getBrightness(level, x, y, z);
    float br = tt->getBrightness(level, x, y - 1, z);
    if (br < center) br = center;
    t.color(c10 * br, c10 * br, c10 * br);
    renderFaceDown(tt, -0.5f, -0.5f, -0.5f, tt->getTexture(0));

    br = tt->getBrightness(level, x, y + 1, z);
    if (br < center) br = center;
    t.color(c11 * br, c11 * br, c11 * br);
    renderFaceUp(tt, -0.5f, -0.5f, -0.5f, tt->getTexture(1));

    br = tt->getBrightness(level, x, y, z - 1);
    if (br < center) br = center;
    t.color(c2 * br, c2 * br, c2 * br);
    renderNorth(tt, -0.5f, -0.5f, -0.5f, tt->getTexture(2));

    br = tt->getBrightness(level, x, y, z + 1);
    if (br < center) br = center;
    t.color(c2 * br, c2 * br, c2 * br);
    renderSouth(tt, -0.5f, -0.5f, -0.5f, tt->getTexture(3));

    br = tt->getBrightness(level, x - 1, y, z);
    if (br < center) br = center;
    t.color(c3 * br, c3 * br, c3 * br);
    renderWest(tt, -0.5f, -0.5f, -0.5f, tt->getTexture(4));

    br = tt->getBrightness(level, x + 1, y, z);
    if (br < center) br = center;
    t.color(c3 * br, c3 * br, c3 * br);
    renderEast(tt, -0.5f, -0.5f, -0.5f, tt->getTexture(5));
    t.draw();
}

// ---------------- 平滑光照 ----------------
void TileRenderer::beginSection(int64_t x0, int64_t y0, int64_t z0) {
	_cacheX = x0 - 2; _cacheY = y0 - 2; _cacheZ = z0 - 2;
	_cacheLight.resize(CACHE * CACHE * CACHE);
	_cacheFlags.assign(CACHE * CACHE * CACHE, 0);
}

int TileRenderer::cacheIndex(int64_t x, int64_t y, int64_t z) const {
	const int64_t i = x - _cacheX, j = y - _cacheY, k = z - _cacheZ;
	if (_cacheFlags.empty() || i < 0 || i >= CACHE || j < 0 || j >= CACHE || k < 0 || k >= CACHE) return -1;
	return (int)((i * CACHE + k) * CACHE + j);
}

float TileRenderer::cachedLight(int64_t x, int64_t y, int64_t z) {
	const int i = cacheIndex(x, y, z);
	if (i < 0) return level->getBrightness(x, (int)y, z);
	if (!(_cacheFlags[i] & 1)) {
		_cacheLight[i] = level->getBrightness(x, (int)y, z);
		_cacheFlags[i] |= 1;
	}
	return _cacheLight[i];
}

bool TileRenderer::cachedSolid(int64_t x, int64_t y, int64_t z) {
	const int i = cacheIndex(x, y, z);
	if (i < 0) return level->isSolidRenderTile(x, (int)y, z);
	if (!(_cacheFlags[i] & 2))
		_cacheFlags[i] |= 2 | (level->isSolidRenderTile(x, (int)y, z) ? 4 : 0);
	return (_cacheFlags[i] & 4) != 0;
}

struct TileLightSampler {
	TileRenderer* r;
	float light(int64_t x, int64_t y, int64_t z) { return r->cachedLight(x, y, z); }
	bool solid(int64_t x, int64_t y, int64_t z) { return r->cachedSolid(x, y, z); }
};

void TileRenderer::emitQuad(const QuadVertex (&q)[4]) {
	Tesselator& t = Tesselator::instance;
	const int start = _flipQuad ? 1 : 0;   // 换起点即换对角线，绕向不变
	for (int i = 0; i < 4; ++i) {
		const int k = (start + i) & 3;
		t.color(_vc[k][0], _vc[k][1], _vc[k][2]);
		t.vertexUV(q[k].x, q[k].y, q[k].z, q[k].u, q[k].v);
	}
}

bool TileRenderer::tesselateBlockInWorldWithAmbienceOcclusion( Tile* tt, int64_t pX, int64_t pY, int64_t pZ, float pBaseRed, float pBaseGreen, float pBaseBlue )
{
	static const int STEP[6][3] = { {0,-1,0}, {0,1,0}, {0,0,-1}, {0,0,1}, {-1,0,0}, {1,0,0} };
	static const float SHADE[6] = { 0.5f, 1.0f, 0.8f, 0.8f, 0.6f, 0.6f };

	float xf, yf, zf;
	getRenderCoords(pX, pY, pZ, xf, yf, zf);
	const float lo[3] = { (float)tt->xx0, (float)tt->yy0, (float)tt->zz0 };
	const float hi[3] = { (float)tt->xx1, (float)tt->yy1, (float)tt->zz1 };
	TileLightSampler sampler = { this };
	bool changed = false;

	for (int face = 0; face < 6; ++face) {
		if (!noCulling && !tt->shouldRenderFace(level, pX + STEP[face][0], pY + STEP[face][1], pZ + STEP[face][2], face))
			continue;
		const SmoothLight::Face f = SmoothLight::compute(sampler, face, lo, hi, pX, pY, pZ);
		const bool tint = tt->tex != 3 || face == 1;   // 草方块只给顶面染色
		for (int k = 0; k < 4; ++k) {
			const float l = f.light[k] * SHADE[face];
			_vc[k][0] = (tint ? pBaseRed : 1.0f) * l;
			_vc[k][1] = (tint ? pBaseGreen : 1.0f) * l;
			_vc[k][2] = (tint ? pBaseBlue : 1.0f) * l;
		}
		_flipQuad = f.flip;
		applyAmbienceOcclusion = true;
		const int64_t tex = tt->getTexture(level, pX, pY, pZ, face);
		switch (face) {
			case 0: renderFaceDown(tt, xf, yf, zf, tex); break;
			case 1: renderFaceUp(tt, xf, yf, zf, tex); break;
			case 2: renderNorth(tt, xf, yf, zf, tex); break;
			case 3: renderSouth(tt, xf, yf, zf, tex); break;
			case 4: renderWest(tt, xf, yf, zf, tex); break;
			default: renderEast(tt, xf, yf, zf, tex); break;
		}
		changed = true;
	}
	applyAmbienceOcclusion = false;
	return changed;
}

bool TileRenderer::tesselateCactusInWorld(Tile* tt, int64_t x, int64_t y, int64_t z) {
    int64_t col = tt->getColor(level, x, y, z);
    float r = ((col >> 16) & 0xff) / 255.0f;
    float g = ((col >> 8) & 0xff) / 255.0f;
    float b = ((col) & 0xff) / 255.0f;
    return tesselateCactusInWorld(tt, x, y, z, r, g, b);
}

bool TileRenderer::tesselateCactusInWorld(Tile* tt, int64_t x, int64_t y, int64_t z, float r, float g, float b) {
    Tesselator& t = Tesselator::instance;
    bool changed = false;
    float c10 = 0.5f;
    float c11 = 1;
    float c2 = 0.8f;
    float c3 = 0.6f;

    float r10 = c10 * r;
    float r11 = c11 * r;
    float r2 = c2 * r;
    float r3 = c3 * r;
    float g10 = c10 * g;
    float g11 = c11 * g;
    float g2 = c2 * g;
    float g3 = c3 * g;
    float b10 = c10 * b;
    float b11 = c11 * b;
    float b2 = c2 * b;
    float b3 = c3 * b;

    float s = 1 / 16.0f;

    float xf, yf, zf;
    getRenderCoords(x, y, z, xf, yf, zf);

    float centerBrightness = tt->getBrightness(level, x, y, z);

    if (noCulling || tt->shouldRenderFace(level, x, y - 1, z, 0)) {
        float br = tt->getBrightness(level, x, y - 1, z);
        t.color(r10 * br, g10 * br, b10 * br);
        renderFaceDown(tt, xf, yf, zf, tt->getTexture(level, x, y, z, 0));
        changed = true;
    }
    if (noCulling || tt->shouldRenderFace(level, x, y + 1, z, 1)) {
        float br = tt->getBrightness(level, x, y + 1, z);
        if (tt->yy1 != 1 && !tt->material->isLiquid()) br = centerBrightness;
        t.color(r11 * br, g11 * br, b11 * br);
        renderFaceUp(tt, xf, yf, zf, tt->getTexture(level, x, y, z, 1));
        changed = true;
    }
    if (noCulling || tt->shouldRenderFace(level, x, y, z - 1, 2)) {
        float br = tt->getBrightness(level, x, y, z - 1);
        if (tt->zz0 > 0) br = centerBrightness;
        t.color(r2 * br, g2 * br, b2 * br);
        t.addOffset(0, 0, s);
        renderNorth(tt, xf, yf, zf, tt->getTexture(level, x, y, z, 2));
        t.addOffset(0, 0, -s);
        changed = true;
    }
    if (noCulling || tt->shouldRenderFace(level, x, y, z + 1, 3)) {
        float br = tt->getBrightness(level, x, y, z + 1);
        if (tt->zz1 < 1) br = centerBrightness;
        t.color(r2 * br, g2 * br, b2 * br);
        t.addOffset(0, 0, -s);
        renderSouth(tt, xf, yf, zf, tt->getTexture(level, x, y, z, 3));
        t.addOffset(0, 0, s);
        changed = true;
    }
    if (noCulling || tt->shouldRenderFace(level, x - 1, y, z, 4)) {
        float br = tt->getBrightness(level, x - 1, y, z);
        if (tt->xx0 > 0) br = centerBrightness;
        t.color(r3 * br, g3 * br, b3 * br);
        t.addOffset(s, 0, 0);
        renderWest(tt, xf, yf, zf, tt->getTexture(level, x, y, z, 4));
        t.addOffset(-s, 0, 0);
        changed = true;
    }
    if (noCulling || tt->shouldRenderFace(level, x + 1, y, z, 5)) {
        float br = tt->getBrightness(level, x + 1, y, z);
        if (tt->xx1 < 1) br = centerBrightness;
        t.color(r3 * br, g3 * br, b3 * br);
        t.addOffset(-s, 0, 0);
        renderEast(tt, xf, yf, zf, tt->getTexture(level, x, y, z, 5));
        t.addOffset(s, 0, 0);
        changed = true;
    }
    return changed;
}

bool TileRenderer::tesselateFenceInWorld(FenceTile* tt, int64_t x, int64_t y, int64_t z) {
    float xf, yf, zf;
    getRenderCoords(x, y, z, xf, yf, zf);
    // 注意：tesselateBlockInWorld 内部会再调用 getRenderCoords，但我们已经传入了全局坐标，
    // 它会再次转换，最终顶点使用局部坐标。为了效率，可以传入转换后的局部坐标，但为了简单，保持原样。
    // 这里我们直接调用原函数，因为 tesselateBlockInWorld 内部会再次调用 getRenderCoords 拿到局部坐标。
    bool changed = true;
    float a = 6 / 16.0f;
    float b = 10 / 16.0f;
    tt->setShape(a, 0, a, b, 1, b);
    tesselateBlockInWorld(tt, x, y, z);

    bool vertical = false;
    bool horizontal = false;
    bool l = tt->connectsTo(level, x - 1, y, z);
    bool r = tt->connectsTo(level, x + 1, y, z);
    bool u = tt->connectsTo(level, x, y, z - 1);
    bool d = tt->connectsTo(level, x, y, z + 1);

    if (l || r) vertical = true;
    if (u || d) horizontal = true;
    if (!vertical && !horizontal) vertical = true;

    a = 7 / 16.0f;
    b = 9 / 16.0f;
    float h0 = 12 / 16.0f;
    float h1 = 15 / 16.0f;
    float x0 = l ? 0 : a;
    float x1 = r ? 1 : b;
    float z0 = u ? 0 : a;
    float z1 = d ? 1 : b;

    if (vertical) {
        tt->setShape(x0, h0, a, x1, h1, b);
        tesselateBlockInWorld(tt, x, y, z);
    }
    if (horizontal) {
        tt->setShape(a, h0, z0, b, h1, z1);
        tesselateBlockInWorld(tt, x, y, z);
    }
    h0 = 6 / 16.0f;
    h1 = 9 / 16.0f;
    if (vertical) {
        tt->setShape(x0, h0, a, x1, h1, b);
        tesselateBlockInWorld(tt, x, y, z);
    }
    if (horizontal) {
        tt->setShape(a, h0, z0, b, h1, z1);
        tesselateBlockInWorld(tt, x, y, z);
    }
    tt->setShape(0, 0, 0, 1, 1, 1);
    return changed;
}

bool TileRenderer::tesselateFenceGateInWorld(FenceGateTile* tt, int64_t x, int64_t y, int64_t z) {
    float xf, yf, zf;
    getRenderCoords(x, y, z, xf, yf, zf);
    bool changed = true;
    int64_t data = level->getData(x, y, z);
    bool isOpen = FenceGateTile::isOpen(data);
    int64_t direction = FenceGateTile::getDirection(data);

    const float h00 = 6 / 16.0f;
    const float h01 = 9 / 16.0f;
    const float h10 = 12 / 16.0f;
    const float h11 = 15 / 16.0f;
    const float h20 = 5 / 16.0f;
    const float h21 = 16 / 16.0f;

    if (direction == Direction::EAST || direction == Direction::WEST) {
        float x0 = 7 / 16.0f;
        float x1 = 9 / 16.0f;
        float z0 = 0 / 16.0f;
        float z1 = 2 / 16.0f;
        tt->setShape(x0, h20, z0, x1, h21, z1);
        tesselateBlockInWorld(tt, x, y, z);
        z0 = 14 / 16.0f;
        z1 = 16 / 16.0f;
        tt->setShape(x0, h20, z0, x1, h21, z1);
        tesselateBlockInWorld(tt, x, y, z);
    } else {
        float x0 = 0 / 16.0f;
        float x1 = 2 / 16.0f;
        float z0 = 7 / 16.0f;
        float z1 = 9 / 16.0f;
        tt->setShape(x0, h20, z0, x1, h21, z1);
        tesselateBlockInWorld(tt, x, y, z);
        x0 = 14 / 16.0f;
        x1 = 16 / 16.0f;
        tt->setShape(x0, h20, z0, x1, h21, z1);
        tesselateBlockInWorld(tt, x, y, z);
    }
    if (!isOpen) {
        if (direction == Direction::EAST || direction == Direction::WEST) {
            float x0 = 7 / 16.0f;
            float x1 = 9 / 16.0f;
            float z0 = 6 / 16.0f;
            float z1 = 8 / 16.0f;
            tt->setShape(x0, h00, z0, x1, h11, z1);
            tesselateBlockInWorld(tt, x, y, z);
            z0 = 8 / 16.0f;
            z1 = 10 / 16.0f;
            tt->setShape(x0, h00, z0, x1, h11, z1);
            tesselateBlockInWorld(tt, x, y, z);
            z0 = 10 / 16.0f;
            z1 = 14 / 16.0f;
            tt->setShape(x0, h00, z0, x1, h01, z1);
            tesselateBlockInWorld(tt, x, y, z);
            tt->setShape(x0, h10, z0, x1, h11, z1);
            tesselateBlockInWorld(tt, x, y, z);
            z0 = 2 / 16.0f;
            z1 = 6 / 16.0f;
            tt->setShape(x0, h00, z0, x1, h01, z1);
            tesselateBlockInWorld(tt, x, y, z);
            tt->setShape(x0, h10, z0, x1, h11, z1);
            tesselateBlockInWorld(tt, x, y, z);
        } else {
            float x0 = 6 / 16.0f;
            float x1 = 8 / 16.0f;
            float z0 = 7 / 16.0f;
            float z1 = 9 / 16.0f;
            tt->setShape(x0, h00, z0, x1, h11, z1);
            tesselateBlockInWorld(tt, x, y, z);
            x0 = 8 / 16.0f;
            x1 = 10 / 16.0f;
            tt->setShape(x0, h00, z0, x1, h11, z1);
            tesselateBlockInWorld(tt, x, y, z);
            x0 = 10 / 16.0f;
            x1 = 14 / 16.0f;
            tt->setShape(x0, h00, z0, x1, h01, z1);
            tesselateBlockInWorld(tt, x, y, z);
            tt->setShape(x0, h10, z0, x1, h11, z1);
            tesselateBlockInWorld(tt, x, y, z);
            x0 = 2 / 16.0f;
            x1 = 6 / 16.0f;
            tt->setShape(x0, h00, z0, x1, h01, z1);
            tesselateBlockInWorld(tt, x, y, z);
            tt->setShape(x0, h10, z0, x1, h11, z1);
            tesselateBlockInWorld(tt, x, y, z);
        }
    } else {
        if (direction == Direction::EAST) {
            const float z00 = 0 / 16.0f;
            const float z01 = 2 / 16.0f;
            const float z10 = 14 / 16.0f;
            const float z11 = 16 / 16.0f;
            const float x0 = 9 / 16.0f;
            const float x1 = 13 / 16.0f;
            const float x2 = 15 / 16.0f;
            tt->setShape(x1, h00, z00, x2, h11, z01);
            tesselateBlockInWorld(tt, x, y, z);
            tt->setShape(x1, h00, z10, x2, h11, z11);
            tesselateBlockInWorld(tt, x, y, z);
            tt->setShape(x0, h00, z00, x1, h01, z01);
            tesselateBlockInWorld(tt, x, y, z);
            tt->setShape(x0, h00, z10, x1, h01, z11);
            tesselateBlockInWorld(tt, x, y, z);
            tt->setShape(x0, h10, z00, x1, h11, z01);
            tesselateBlockInWorld(tt, x, y, z);
            tt->setShape(x0, h10, z10, x1, h11, z11);
            tesselateBlockInWorld(tt, x, y, z);
        } else if (direction == Direction::WEST) {
            const float z00 = 0 / 16.0f;
            const float z01 = 2 / 16.0f;
            const float z10 = 14 / 16.0f;
            const float z11 = 16 / 16.0f;
            const float x0 = 1 / 16.0f;
            const float x1 = 3 / 16.0f;
            const float x2 = 7 / 16.0f;
            tt->setShape(x0, h00, z00, x1, h11, z01);
            tesselateBlockInWorld(tt, x, y, z);
            tt->setShape(x0, h00, z10, x1, h11, z11);
            tesselateBlockInWorld(tt, x, y, z);
            tt->setShape(x1, h00, z00, x2, h01, z01);
            tesselateBlockInWorld(tt, x, y, z);
            tt->setShape(x1, h00, z10, x2, h01, z11);
            tesselateBlockInWorld(tt, x, y, z);
            tt->setShape(x1, h10, z00, x2, h11, z01);
            tesselateBlockInWorld(tt, x, y, z);
            tt->setShape(x1, h10, z10, x2, h11, z11);
            tesselateBlockInWorld(tt, x, y, z);
        } else if (direction == Direction::SOUTH) {
            const float x00 = 0 / 16.0f;
            const float x01 = 2 / 16.0f;
            const float x10 = 14 / 16.0f;
            const float x11 = 16 / 16.0f;
            const float z0 = 9 / 16.0f;
            const float z1 = 13 / 16.0f;
            const float z2 = 15 / 16.0f;
            tt->setShape(x00, h00, z1, x01, h11, z2);
            tesselateBlockInWorld(tt, x, y, z);
            tt->setShape(x10, h00, z1, x11, h11, z2);
            tesselateBlockInWorld(tt, x, y, z);
            tt->setShape(x00, h00, z0, x01, h01, z1);
            tesselateBlockInWorld(tt, x, y, z);
            tt->setShape(x10, h00, z0, x11, h01, z1);
            tesselateBlockInWorld(tt, x, y, z);
            tt->setShape(x00, h10, z0, x01, h11, z1);
            tesselateBlockInWorld(tt, x, y, z);
            tt->setShape(x10, h10, z0, x11, h11, z1);
            tesselateBlockInWorld(tt, x, y, z);
        } else if (direction == Direction::NORTH) {
            const float x00 = 0 / 16.0f;
            const float x01 = 2 / 16.0f;
            const float x10 = 14 / 16.0f;
            const float x11 = 16 / 16.0f;
            const float z0 = 1 / 16.0f;
            const float z1 = 3 / 16.0f;
            const float z2 = 7 / 16.0f;
            tt->setShape(x00, h00, z0, x01, h11, z1);
            tesselateBlockInWorld(tt, x, y, z);
            tt->setShape(x10, h00, z0, x11, h11, z1);
            tesselateBlockInWorld(tt, x, y, z);
            tt->setShape(x00, h00, z1, x01, h01, z2);
            tesselateBlockInWorld(tt, x, y, z);
            tt->setShape(x10, h00, z1, x11, h01, z2);
            tesselateBlockInWorld(tt, x, y, z);
            tt->setShape(x00, h10, z1, x01, h11, z2);
            tesselateBlockInWorld(tt, x, y, z);
            tt->setShape(x10, h10, z1, x11, h11, z2);
            tesselateBlockInWorld(tt, x, y, z);
        }
    }
    tt->setShape(0, 0, 0, 1, 1, 1);
    return changed;
}

bool TileRenderer::tesselateBedInWorld(Tile *tt, int64_t x, int64_t y, int64_t z) {
    Tesselator& t = Tesselator::instance;
    int64_t data = level->getData(x, y, z);
    int64_t direction = BedTile::getDirection(data);
    bool isHead = BedTile::isHeadPiece(data);

    float c10 = 0.5f;
    float c11 = 1;
    float c2 = 0.8f;
    float c3 = 0.6f;
    float r11 = c11;
    float g11 = c11;
    float b11 = c11;
    float r10 = c10;
    float r2 = c2;
    float r3 = c3;
    float g10 = c10;
    float g2 = c2;
    float g3 = c3;
    float b10 = c10;
    float b2 = c2;
    float b3 = c3;

    float xf, yf, zf;
    getRenderCoords(x, y, z, xf, yf, zf);
    float centerBrightness = tt->getBrightness(level, x, y, z);

    // 底部
    {
        t.color(r10 * centerBrightness, g10 * centerBrightness, b10 * centerBrightness);
        int64_t tex = tt->getTexture(level, x, y, z, Facing::DOWN);
        int64_t xt = (tex & 0xf) << 4;
        int64_t yt = tex & 0xf0;
        float u0 = (xt) / 256.0f;
        float u1 = (xt + 16 - 0.01f) / 256.0f;
        float v0 = (yt) / 256.0f;
        float v1 = (yt + 16 - 0.01f) / 256.0f;
        float x0 = xf + tt->xx0;
        float x1 = xf + tt->xx1;
        float y0 = yf + tt->yy0 + 3.0f / 16.0f;
        float z0 = zf + tt->zz0;
        float z1 = zf + tt->zz1;
        t.vertexUV(x0, y0, z1, u0, v1);
        t.vertexUV(x0, y0, z0, u0, v0);
        t.vertexUV(x1, y0, z0, u1, v0);
        t.vertexUV(x1, y0, z1, u1, v1);
    }

    // 顶部
    float brightness = tt->getBrightness(level, x, y + 1, z);
    t.color(r11 * brightness, g11 * brightness, b11 * brightness);
    int64_t tex = tt->getTexture(level, x, y, z, Facing::UP);
    int64_t xt = (tex & 0xf) << 4;
    int64_t yt = tex & 0xf0;
    float u0 = (xt) / 256.0f;
    float u1 = (xt + 16) / 256.0f;
    float v0 = (yt) / 256.0f;
    float v1 = (yt + 16) / 256.0f;
    float topLeftU = u0;
    float topRightU = u1;
    float topLeftV = v0;
    float topRightV = v0;
    float bottomLeftU = u0;
    float bottomRightU = u1;
    float bottomLeftV = v1;
    float bottomRightV = v1;
    if (direction == Direction::SOUTH) {
        topRightU = u0;
        topLeftV = v1;
        bottomLeftU = u1;
        bottomRightV = v0;
    } else if (direction == Direction::NORTH) {
        topLeftU = u1;
        topRightV = v1;
        bottomRightU = u0;
        bottomLeftV = v0;
    } else if (direction == Direction::EAST) {
        topLeftU = u1;
        topRightV = v1;
        bottomRightU = u0;
        bottomLeftV = v0;
        topRightU = u0;
        topLeftV = v1;
        bottomLeftU = u1;
        bottomRightV = v0;
    }
    float x0 = xf + tt->xx0;
    float x1 = xf + tt->xx1;
    float y1 = yf + tt->yy1;
    float z0 = zf + tt->zz0;
    float z1 = zf + tt->zz1;
    t.vertexUV(x1, y1, z1, bottomLeftU, bottomLeftV);
    t.vertexUV(x1, y1, z0, topLeftU, topLeftV);
    t.vertexUV(x0, y1, z0, topRightU, topRightV);
    t.vertexUV(x0, y1, z1, bottomRightU, bottomRightV);

    int64_t skipEdge = Direction::DIRECTION_FACING[direction];
    if (isHead) skipEdge = Direction::DIRECTION_FACING[Direction::DIRECTION_OPPOSITE[direction]];
    int64_t flipEdge = Facing::WEST;
    switch (direction) {
        case Direction::NORTH: break;
        case Direction::SOUTH: flipEdge = Facing::EAST; break;
        case Direction::EAST: flipEdge = Facing::NORTH; break;
        case Direction::WEST: flipEdge = Facing::SOUTH; break;
    }

    if ((skipEdge != Facing::NORTH) && (noCulling || tt->shouldRenderFace(level, x, y, z - 1, Facing::NORTH))) {
        float br = tt->getBrightness(level, x, y, z - 1);
        if (tt->zz0 > 0) br = centerBrightness;
        t.color(r2 * br, g2 * br, b2 * br);
        xFlipTexture = (flipEdge == Facing::NORTH);
        renderNorth(tt, xf, yf, zf, tt->getTexture(level, x, y, z, 2));
    }
    if ((skipEdge != Facing::SOUTH) && (noCulling || tt->shouldRenderFace(level, x, y, z + 1, Facing::SOUTH))) {
        float br = tt->getBrightness(level, x, y, z + 1);
        if (tt->zz1 < 1) br = centerBrightness;
        t.color(r2 * br, g2 * br, b2 * br);
        xFlipTexture = (flipEdge == Facing::SOUTH);
        renderSouth(tt, xf, yf, zf, tt->getTexture(level, x, y, z, 3));
    }
    if ((skipEdge != Facing::WEST) && (noCulling || tt->shouldRenderFace(level, x - 1, y, z, Facing::WEST))) {
        float br = tt->getBrightness(level, x - 1, y, z);
        if (tt->xx0 > 0) br = centerBrightness;
        t.color(r3 * br, g3 * br, b3 * br);
        xFlipTexture = (flipEdge == Facing::WEST);
        renderWest(tt, xf, yf, zf, tt->getTexture(level, x, y, z, 4));
    }
    if ((skipEdge != Facing::EAST) && (noCulling || tt->shouldRenderFace(level, x + 1, y, z, Facing::EAST))) {
        float br = tt->getBrightness(level, x + 1, y, z);
        if (tt->xx1 < 1) br = centerBrightness;
        t.color(r3 * br, g3 * br, b3 * br);
        xFlipTexture = (flipEdge == Facing::EAST);
        renderEast(tt, xf, yf, zf, tt->getTexture(level, x, y, z, 5));
    }
    xFlipTexture = false;
    return true;
}

bool TileRenderer::tesselateStairsInWorld( StairTile* tt, int64_t x, int64_t y, int64_t z )
{
    tt->setBaseShape(level, x, y, z);
    tesselateBlockInWorld(tt, x, y, z);
    bool checkInnerPiece = tt->setStepShape(level, x, y, z);
    tesselateBlockInWorld(tt, x, y, z);
    if (checkInnerPiece && tt->setInnerPieceShape(level, x, y, z)) {
        tesselateBlockInWorld(tt, x, y, z);
    }
    return true;
}

bool TileRenderer::tesselateDoorInWorld( Tile* tt, int64_t x, int64_t y, int64_t z )
{
    Tesselator& t = Tesselator::instance;
    DoorTile* dt = (DoorTile*) tt;
    bool changed = false;
    float c10 = 0.5f;
    float c11 = 1;
    float c2 = 0.8f;
    float c3 = 0.6f;
    float xf, yf, zf;
    getRenderCoords(x, y, z, xf, yf, zf);
    float centerBrightness = tt->getBrightness(level, x, y, z);

    {
        float br = tt->getBrightness(level, x, y - 1, z);
        if (dt->yy0 > 0) br = centerBrightness;
        if (Tile::lightEmission[tt->id] > 0) br = 1.0f;
        t.color(c10 * br, c10 * br, c10 * br);
        renderFaceDown(tt, xf, yf, zf, tt->getTexture(level, x, y, z, 0));
        changed = true;
    }
    {
        float br = tt->getBrightness(level, x, y + 1, z);
        if (dt->yy1 < 1) br = centerBrightness;
        if (Tile::lightEmission[tt->id] > 0) br = 1.0f;
        t.color(c11 * br, c11 * br, c11 * br);
        renderFaceUp(tt, xf, yf, zf, tt->getTexture(level, x, y, z, 1));
        changed = true;
    }
    {
        float br = tt->getBrightness(level, x, y, z - 1);
        if (dt->zz0 > 0) br = centerBrightness;
        if (Tile::lightEmission[tt->id] > 0) br = 1.0f;
        t.color(c2 * br, c2 * br, c2 * br);
        int64_t tex = tt->getTexture(level, x, y, z, 2);
        if (tex < 0) { xFlipTexture = true; tex = -tex; }
        renderNorth(tt, xf, yf, zf, tex);
        xFlipTexture = false;
        changed = true;
    }
    {
        float br = tt->getBrightness(level, x, y, z + 1);
        if (dt->zz1 < 1) br = centerBrightness;
        if (Tile::lightEmission[tt->id] > 0) br = 1.0f;
        t.color(c2 * br, c2 * br, c2 * br);
        int64_t tex = tt->getTexture(level, x, y, z, 3);
        if (tex < 0) { xFlipTexture = true; tex = -tex; }
        renderSouth(tt, xf, yf, zf, tex);
        xFlipTexture = false;
        changed = true;
    }
    {
        float br = tt->getBrightness(level, x - 1, y, z);
        if (dt->xx0 > 0) br = centerBrightness;
        if (Tile::lightEmission[tt->id] > 0) br = 1.0f;
        t.color(c3 * br, c3 * br, c3 * br);
        int64_t tex = tt->getTexture(level, x, y, z, 4);
        if (tex < 0) { xFlipTexture = true; tex = -tex; }
        renderWest(tt, xf, yf, zf, tex);
        xFlipTexture = false;
        changed = true;
    }
    {
        float br = tt->getBrightness(level, x + 1, y, z);
        if (dt->xx1 < 1) br = centerBrightness;
        if (Tile::lightEmission[tt->id] > 0) br = 1.0f;
        t.color(c3 * br, c3 * br, c3 * br);
        int64_t tex = tt->getTexture(level, x, y, z, 5);
        if (tex < 0) { xFlipTexture = true; tex = -tex; }
        renderEast(tt, xf, yf, zf, tex);
        xFlipTexture = false;
        changed = true;
    }
    return changed;
}

bool TileRenderer::tesselateRowInWorld( Tile* tt, int64_t x, int64_t y, int64_t z ) {
    Tesselator& t = Tesselator::instance;
    float br = tt->getBrightness(level, x, y, z);
    t.color(br, br, br);
    float xf, yf, zf;
    getRenderCoords(x, y, z, xf, yf, zf);
    tesselateRowTexture(tt, level->getData(x, y, z), xf, yf - 1 / 16.0f, zf);
    return true;
}

void TileRenderer::renderFaceDown( Tile* tt, float x, float y, float z, int64_t tex )
{
    Tesselator& t = Tesselator::instance;
    if (fixedTexture >= 0) tex = fixedTexture;
    int64_t xt = (tex & 0xf) << 4;
    int64_t yt = tex & 0xf0;
    float u0 = (xt + tt->xx0 * 16) / 256.0f;
    float u1 = (xt + tt->xx1 * 16 - 0.01f) / 256.0f;
    float v0 = (yt + tt->zz0 * 16) / 256.0f;
    float v1 = (yt + tt->zz1 * 16 - 0.01f) / 256.0f;
    if (tt->xx0 < 0 || tt->xx1 > 1) {
        u0 = (xt + 0 * 15.99f) / 256.0f;
        u1 = (xt + 1 * 15.99f) / 256.0f;
    }
    if (tt->zz0 < 0 || tt->zz1 > 1) {
        v0 = (yt + 0 * 15.99f) / 256.0f;
        v1 = (yt + 1 * 15.99f) / 256.0f;
    }
    float x0 = x + tt->xx0;
    float x1 = x + tt->xx1;
    float y0 = y + tt->yy0;
    float z0 = z + tt->zz0;
    float z1 = z + tt->zz1;
    if (applyAmbienceOcclusion) {
        const QuadVertex q[4] = { {x0, y0, z1, u0, v1}, {x0, y0, z0, u0, v0}, {x1, y0, z0, u1, v0}, {x1, y0, z1, u1, v1} };
        emitQuad(q);
    } else {
        t.vertexUV(x0, y0, z1, u0, v1);
        t.vertexUV(x0, y0, z0, u0, v0);
        t.vertexUV(x1, y0, z0, u1, v0);
        t.vertexUV(x1, y0, z1, u1, v1);
    }
}

void TileRenderer::renderFaceUp( Tile* tt, float x, float y, float z, int64_t tex )
{
    Tesselator& t = Tesselator::instance;
    if (fixedTexture >= 0) tex = fixedTexture;
    int64_t xt = (tex & 0xf) << 4;
    int64_t yt = tex & 0xf0;
    float u0 = (xt + tt->xx0 * 16) / 256.0f;
    float u1 = (xt + tt->xx1 * 16 - 0.01f) / 256.0f;
    float v0 = (yt + tt->zz0 * 16) / 256.0f;
    float v1 = (yt + tt->zz1 * 16 - 0.01f) / 256.0f;
    if (tt->xx0 < 0 || tt->xx1 > 1) {
        u0 = (xt + 0 * 15.99f) / 256.0f;
        u1 = (xt + 1 * 15.99f) / 256.0f;
    }
    if (tt->zz0 < 0 || tt->zz1 > 1) {
        v0 = (yt + 0 * 15.99f) / 256.0f;
        v1 = (yt + 1 * 15.99f) / 256.0f;
    }
    float x0 = x + tt->xx0;
    float x1 = x + tt->xx1;
    float y1 = y + tt->yy1;
    float z0 = z + tt->zz0;
    float z1 = z + tt->zz1;
    if (applyAmbienceOcclusion) {
        const QuadVertex q[4] = { {x1, y1, z1, u1, v1}, {x1, y1, z0, u1, v0}, {x0, y1, z0, u0, v0}, {x0, y1, z1, u0, v1} };
        emitQuad(q);
    } else {
        t.vertexUV(x1, y1, z1, u1, v1);
        t.vertexUV(x1, y1, z0, u1, v0);
        t.vertexUV(x0, y1, z0, u0, v0);
        t.vertexUV(x0, y1, z1, u0, v1);
    }
}

void TileRenderer::renderNorth( Tile* tt, float x, float y, float z, int64_t tex )
{
    Tesselator& t = Tesselator::instance;
    if (fixedTexture >= 0) tex = fixedTexture;
    int64_t xt = (tex & 0xf) << 4;
    int64_t yt = tex & 0xf0;
    float u0 = (xt + tt->xx0 * 16) / 256.0f;
    float u1 = (xt + tt->xx1 * 16 - 0.01f) / 256.0f;
    float v0 = (yt + 16 - tt->yy1 * 16) / 256.0f;
    float v1 = (yt + 16 - tt->yy0 * 16 - 0.01f) / 256.0f;
    if (xFlipTexture) { float tmp = u0; u0 = u1; u1 = tmp; }
    if (tt->xx0 < 0 || tt->xx1 > 1) {
        u0 = (xt + 0 * 15.99f) / 256.0f;
        u1 = (xt + 1 * 15.99f) / 256.0f;
    }
    if (tt->yy0 < 0 || tt->yy1 > 1) {
        v0 = (yt + 0 * 15.99f) / 256.0f;
        v1 = (yt + 1 * 15.99f) / 256.0f;
    }
    float x0 = x + tt->xx0;
    float x1 = x + tt->xx1;
    float y0 = y + tt->yy0;
    float y1 = y + tt->yy1;
    float z0 = z + tt->zz0;
    if (applyAmbienceOcclusion) {
        const QuadVertex q[4] = { {x0, y1, z0, u1, v0}, {x1, y1, z0, u0, v0}, {x1, y0, z0, u0, v1}, {x0, y0, z0, u1, v1} };
        emitQuad(q);
    } else {
        t.vertexUV(x0, y1, z0, u1, v0);
        t.vertexUV(x1, y1, z0, u0, v0);
        t.vertexUV(x1, y0, z0, u0, v1);
        t.vertexUV(x0, y0, z0, u1, v1);
    }
}

void TileRenderer::renderSouth( Tile* tt, float x, float y, float z, int64_t tex )
{
    Tesselator& t = Tesselator::instance;
    if (fixedTexture >= 0) tex = fixedTexture;
    int64_t xt = (tex & 0xf) << 4;
    int64_t yt = tex & 0xf0;
    float u0 = (xt + tt->xx0 * 16) / 256.0f;
    float u1 = (xt + tt->xx1 * 16 - 0.01f) / 256.0f;
    float v0 = (yt + 16 - tt->yy1 * 16) / 256.0f;
    float v1 = (yt + 16 - tt->yy0 * 16 - 0.01f) / 256.0f;
    if (xFlipTexture) { float tmp = u0; u0 = u1; u1 = tmp; }
    if (tt->xx0 < 0 || tt->xx1 > 1) {
        u0 = (xt + 0 * 15.99f) / 256.0f;
        u1 = (xt + 1 * 15.99f) / 256.0f;
    }
    if (tt->yy0 < 0 || tt->yy1 > 1) {
        v0 = (yt + 0 * 15.99f) / 256.0f;
        v1 = (yt + 1 * 15.99f) / 256.0f;
    }
    float x0 = x + tt->xx0;
    float x1 = x + tt->xx1;
    float y0 = y + tt->yy0;
    float y1 = y + tt->yy1;
    float z1 = z + tt->zz1;
    if (applyAmbienceOcclusion) {
        const QuadVertex q[4] = { {x0, y1, z1, u0, v0}, {x0, y0, z1, u0, v1}, {x1, y0, z1, u1, v1}, {x1, y1, z1, u1, v0} };
        emitQuad(q);
    } else {
        t.vertexUV(x0, y1, z1, u0, v0);
        t.vertexUV(x0, y0, z1, u0, v1);
        t.vertexUV(x1, y0, z1, u1, v1);
        t.vertexUV(x1, y1, z1, u1, v0);
    }
}

void TileRenderer::renderWest( Tile* tt, float x, float y, float z, int64_t tex )
{
    Tesselator& t = Tesselator::instance;
    if (fixedTexture >= 0) tex = fixedTexture;
    int64_t xt = (tex & 0xf) << 4;
    int64_t yt = tex & 0xf0;
    float u0 = (xt + tt->zz0 * 16) / 256.0f;
    float u1 = (xt + tt->zz1 * 16 - 0.01f) / 256.0f;
    float v0 = (yt + 16 - tt->yy1 * 16) / 256.0f;
    float v1 = (yt + 16 - tt->yy0 * 16 - 0.01f) / 256.0f;
    if (xFlipTexture) { float tmp = u0; u0 = u1; u1 = tmp; }
    if (tt->zz0 < 0 || tt->zz1 > 1) {
        u0 = (xt + 0 * 15.99f) / 256.0f;
        u1 = (xt + 1 * 15.99f) / 256.0f;
    }
    if (tt->yy0 < 0 || tt->yy1 > 1) {
        v0 = (yt + 0 * 15.99f) / 256.0f;
        v1 = (yt + 1 * 15.99f) / 256.0f;
    }
    float x0 = x + tt->xx0;
    float y0 = y + tt->yy0;
    float y1 = y + tt->yy1;
    float z0 = z + tt->zz0;
    float z1 = z + tt->zz1;
    if (applyAmbienceOcclusion) {
        const QuadVertex q[4] = { {x0, y1, z1, u1, v0}, {x0, y1, z0, u0, v0}, {x0, y0, z0, u0, v1}, {x0, y0, z1, u1, v1} };
        emitQuad(q);
    } else {
        t.vertexUV(x0, y1, z1, u1, v0);
        t.vertexUV(x0, y1, z0, u0, v0);
        t.vertexUV(x0, y0, z0, u0, v1);
        t.vertexUV(x0, y0, z1, u1, v1);
    }
}

void TileRenderer::renderEast( Tile* tt, float x, float y, float z, int64_t tex )
{
    Tesselator& t = Tesselator::instance;
    if (fixedTexture >= 0) tex = fixedTexture;
    int64_t xt = (tex & 0xf) << 4;
    int64_t yt = tex & 0xf0;
    float u0 = (xt + tt->zz0 * 16) / 256.0f;
    float u1 = (xt + tt->zz1 * 16 - 0.01f) / 256.0f;
    float v0 = (yt + 16 - tt->yy1 * 16) / 256.0f;
    float v1 = (yt + 16 - tt->yy0 * 16 - 0.01f) / 256.0f;
    if (xFlipTexture) { float tmp = u0; u0 = u1; u1 = tmp; }
    if (tt->zz0 < 0 || tt->zz1 > 1) {
        u0 = (xt + 0 * 15.99f) / 256.0f;
        u1 = (xt + 1 * 15.99f) / 256.0f;
    }
    if (tt->yy0 < 0 || tt->yy1 > 1) {
        v0 = (yt + 0 * 15.99f) / 256.0f;
        v1 = (yt + 1 * 15.99f) / 256.0f;
    }
    float x1 = x + tt->xx1;
    float y0 = y + tt->yy0;
    float y1 = y + tt->yy1;
    float z0 = z + tt->zz0;
    float z1 = z + tt->zz1;
    if (applyAmbienceOcclusion) {
        const QuadVertex q[4] = { {x1, y0, z1, u0, v1}, {x1, y0, z0, u1, v1}, {x1, y1, z0, u1, v0}, {x1, y1, z1, u0, v0} };
        emitQuad(q);
    } else {
        t.vertexUV(x1, y0, z1, u0, v1);
        t.vertexUV(x1, y0, z0, u1, v1);
        t.vertexUV(x1, y1, z0, u1, v0);
        t.vertexUV(x1, y1, z1, u0, v0);
    }
}

void TileRenderer::renderTile( Tile* tile, int64_t data )
{
    // 物品栏渲染，不受条纹修复影响，保持原样
    Tesselator& t = Tesselator::instance;
    t.color(0xff, 0xff, 0xff);
    int64_t shape = tile->getRenderShape();
    if (shape == Tile::SHAPE_BLOCK || shape == Tile::SHAPE_END_FRAME) {
        tile->updateDefaultShape();
        t.addOffset(-0.5f, -0.5f, -0.5f);
        t.begin();
        renderFaceDown(tile, 0, 0, 0, tile->getTexture(0, data));
        renderFaceUp(tile, 0, 0, 0, tile->getTexture(1, data));
        renderNorth(tile, 0, 0, 0, tile->getTexture(2, data));
        renderSouth(tile, 0, 0, 0, tile->getTexture(3, data));
        renderWest(tile, 0, 0, 0, tile->getTexture(4, data));
        renderEast(tile, 0, 0, 0, tile->getTexture(5, data));
        t.draw();
        t.addOffset(0.5f, 0.5f, 0.5f);
    } else if (shape == Tile::SHAPE_CROSS_TEXTURE) {
        t.begin();
        tesselateCrossTexture(tile, data, -0.5f, -0.5f, -0.5f);
        t.draw();
    } else if(shape == Tile::SHAPE_STEM) {
        t.begin();
        tile->updateDefaultShape();
        tesselateStemTexture(tile, data, tile->yy1, -0.5f, -0.5f, -0.5f);
        t.draw();
    } else if (shape == Tile::SHAPE_CACTUS) {
        tile->updateDefaultShape();
        t.offset(-0.5f, -0.5f, -0.5f);
        float s = 1 / 16.0f;
        t.begin();
        renderFaceDown(tile, 0, 0, 0, tile->getTexture(0));
        renderFaceUp(tile, 0, 0, 0, tile->getTexture(1));
        t.addOffset(0, 0, s);
        renderNorth(tile, 0, 0, 0, tile->getTexture(2));
        t.addOffset(0, 0, -s);
        t.addOffset(0, 0, -s);
        renderSouth(tile, 0, 0, 0, tile->getTexture(3));
        t.addOffset(0, 0, s);
        t.addOffset(s, 0, 0);
        renderWest(tile, 0, 0, 0, tile->getTexture(4));
        t.addOffset(-s, 0, 0);
        t.addOffset(-s, 0, 0);
        renderEast(tile, 0, 0, 0, tile->getTexture(5));
        t.addOffset(s, 0, 0);
        t.draw();
        t.offset(0, 0, 0);
    } else if (shape == Tile::SHAPE_ROWS) {
        t.begin();
        t.normal(0, -1, 0);
        tesselateRowTexture(tile, data, -0.5f, -0.5f, -0.5f);
    } else if (shape == Tile::SHAPE_ENTITYTILE_ANIMATED) {
        EntityTileRenderer::instance->render(tile, data, 1.0f);
    } else if (shape == Tile::SHAPE_STAIRS) {
        t.addOffset(-0.5f, -0.5f, -0.5f);
        t.begin();
        for (int64_t i = 0; i < 2; i++) {
            if (i == 0) tile->setShape(0, 0, 0, 1, 1, 0.5f);
            if (i == 1) tile->setShape(0, 0, 0.5f, 1, 0.5f, 1);
            renderFaceDown(tile, 0, 0, 0, tile->getTexture(0));
            renderFaceUp(tile, 0, 0, 0, tile->getTexture(1));
            renderNorth(tile, 0, 0, 0, tile->getTexture(2));
            renderSouth(tile, 0, 0, 0, tile->getTexture(3));
            renderWest(tile, 0, 0, 0, tile->getTexture(4));
            renderEast(tile, 0, 0, 0, tile->getTexture(5));
        }
        t.draw();
        t.addOffset(0.5f, 0.5f, 0.5f);
    } else if (shape == Tile::SHAPE_FENCE) {
        t.addOffset(-0.5f, -0.5f, -0.5f);
        t.begin();
        for (int64_t i = 0; i < 4; i++) {
            float w = 2 / 16.0f;
            if (i == 0) tile->setShape(0.5f - w, 0, 0, 0.5f + w, 1, w * 2);
            if (i == 1) tile->setShape(0.5f - w, 0, 1 - w * 2, 0.5f + w, 1, 1);
            w = 1 / 16.0f;
            if (i == 2) tile->setShape(0.5f - w, 1 - w * 3, -w * 2, 0.5f + w, 1 - w, 1 + w * 2);
            if (i == 3) tile->setShape(0.5f - w, 0.5f - w * 3, -w * 2, 0.5f + w, 0.5f - w, 1 + w * 2);
            renderFaceDown(tile, 0, 0, 0, tile->getTexture(0));
            renderFaceUp(tile, 0, 0, 0, tile->getTexture(1));
            renderNorth(tile, 0, 0, 0, tile->getTexture(2));
            renderSouth(tile, 0, 0, 0, tile->getTexture(3));
            renderWest(tile, 0, 0, 0, tile->getTexture(4));
            renderEast(tile, 0, 0, 0, tile->getTexture(5));
        }
        t.draw();
        t.addOffset(0.5f, 0.5f, 0.5f);
        tile->setShape(0, 0, 0, 1, 1, 1);
    } else if (shape == Tile::SHAPE_FENCE_GATE) {
        t.addOffset(-0.5f, -0.5f, -0.5f);
        t.begin();
        for (int64_t i = 0; i < 3; i++) {
            float w = 1 / 16.0f;
            if (i == 0) tile->setShape(0.5f - w, .3f, 0, 0.5f + w, 1, w * 2);
            if (i == 1) tile->setShape(0.5f - w, .3f, 1 - w * 2, 0.5f + w, 1, 1);
            if (i == 2) tile->setShape(0.5f - w, .5f, w * 2, 0.5f + w, 1 - w, 1 - w * 2);
            renderFaceUp(tile, 0, 0, 0, tile->getTexture(0));
            renderFaceDown(tile, 0, 0, 0, tile->getTexture(1));
            renderNorth(tile, 0, 0, 0, tile->getTexture(2));
            renderSouth(tile, 0, 0, 0, tile->getTexture(3));
            renderWest(tile, 0, 0, 0, tile->getTexture(4));
            renderEast(tile, 0, 0, 0, tile->getTexture(5));
        }
        t.draw();
        t.addOffset(0.5f, 0.5f, 0.5f);
        tile->setShape(0, 0, 0, 1, 1, 1);
    }
}

bool TileRenderer::canRender( int64_t renderShape )
{
    if (renderShape == Tile::SHAPE_BLOCK) return true;
    if (renderShape == Tile::SHAPE_END_FRAME) return true;
    if (renderShape == Tile::SHAPE_CACTUS) return true;
    if (renderShape == Tile::SHAPE_STAIRS) return true;
    if (renderShape == Tile::SHAPE_FENCE) return true;
    if (renderShape == Tile::SHAPE_FENCE_GATE) return true;
    return false;
}

void TileRenderer::renderGuiTile( Tile* tile, int64_t data )
{
    // GUI 物品栏渲染，不受条纹修复影响，保持原样
    Tesselator& t = Tesselator::instance;
    int64_t shape = tile->getRenderShape();
    if (shape == Tile::SHAPE_BLOCK || shape == Tile::SHAPE_END_FRAME) {
        tile->updateDefaultShape();
        t.begin();
        t.addOffset(-0.5f, -0.5f, -0.5f);
        t.color(0xff, 0xff, 0xff);
        renderFaceUp(tile, 0, 0, 0, tile->getTexture(1, data));
        renderFaceDown(tile, 0, 0, 0, tile->getTexture(0, data));
        t.color(0x80, 0x80, 0x80);
        renderNorth(tile, 0, 0, 0, tile->getTexture(2, data));
        renderSouth(tile, 0, 0, 0, tile->getTexture(3, data));
        t.color(0xbb, 0xbb, 0xbb);
        renderEast(tile, 0, 0, 0, tile->getTexture(5, data));
        renderWest(tile, 0, 0, 0, tile->getTexture(4, data));
        t.draw();
        t.addOffset(0.5f, 0.5f, 0.5f);
    } else if (shape == Tile::SHAPE_CROSS_TEXTURE) {
        t.begin();
        tesselateCrossTexture(tile, data, -0.5f, -0.5f, -0.5f);
        t.draw();
    } else if (shape == Tile::SHAPE_CACTUS) {
        tile->updateDefaultShape();
        t.begin();
        t.offset(-0.5f, -0.5f, -0.5f);
        float s = 1 / 16.0f;
        t.color(0xff, 0xff, 0xff);
        renderFaceDown(tile, 0, 0, 0, tile->getTexture(0));
        renderFaceUp(tile, 0, 0, 0, tile->getTexture(1));
        t.color(0x80, 0x80, 0x80);
        t.addOffset(0, 0, s);
        renderNorth(tile, 0, 0, 0, tile->getTexture(2));
        t.addOffset(0, 0, -s-s);
        renderSouth(tile, 0, 0, 0, tile->getTexture(3));
        t.color(0xbb, 0xbb, 0xbb);
        t.addOffset(s, 0, s);
        renderWest(tile, 0, 0, 0, tile->getTexture(4));
        t.addOffset(-s-s, 0, 0);
        renderEast(tile, 0, 0, 0, tile->getTexture(5));
        t.draw();
        t.addOffset(s+0.5f, 0.5f, 0.5f);
    } else if (shape == Tile::SHAPE_STAIRS) {
        t.offset(-0.5f, -0.5f, -0.5f);
        t.begin();
        for (int64_t i = 0; i < 2; i++) {
            if (i == 0) tile->setShape(0, 0, 0, 1, 1, 0.5f);
            if (i == 1) tile->setShape(0, 0, 0.5f, 1, 0.5f, 1);
            t.color(0xff, 0xff, 0xff);
            renderFaceDown(tile, 0, 0, 0, tile->getTexture(0));
            renderFaceUp(tile, 0, 0, 0, tile->getTexture(1));
            t.color(0x80, 0x80, 0x80);
            renderNorth(tile, 0, 0, 0, tile->getTexture(2));
            renderSouth(tile, 0, 0, 0, tile->getTexture(3));
            t.color(0xbb, 0xbb, 0xbb);
            renderWest(tile, 0, 0, 0, tile->getTexture(4));
            renderEast(tile, 0, 0, 0, tile->getTexture(5));
        }
        t.draw();
        t.offset(0, 0, 0);
    } else if (shape == Tile::SHAPE_FENCE) {
        t.addOffset(-0.5f, -0.5f, -0.5f);
        t.begin();
        for (int64_t i = 0; i < 4; i++) {
            float w = 2 / 16.0f;
            if (i == 0) tile->setShape(0.5f - w, 0, 0, 0.5f + w, 1, w * 2);
            if (i == 1) tile->setShape(0.5f - w, 0, 1 - w * 2, 0.5f + w, 1, 1);
            w = 1 / 16.0f;
            if (i == 2) tile->setShape(0.5f - w, 1 - w * 3, -w * 2, 0.5f + w, 1 - w, 1 + w * 2);
            if (i == 3) tile->setShape(0.5f - w, 0.5f - w * 3, -w * 2, 0.5f + w, 0.5f - w, 1 + w * 2);
            t.color(0xff, 0xff, 0xff);
            renderFaceDown(tile, 0, 0, 0, tile->getTexture(0));
            renderFaceUp(tile, 0, 0, 0, tile->getTexture(1));
            t.color(0x80, 0x80, 0x80);
            renderNorth(tile, 0, 0, 0, tile->getTexture(2));
            renderSouth(tile, 0, 0, 0, tile->getTexture(3));
            t.color(0xbb, 0xbb, 0xbb);
            renderWest(tile, 0, 0, 0, tile->getTexture(4));
            renderEast(tile, 0, 0, 0, tile->getTexture(5));
        }
        t.draw();
        t.addOffset(0.5f, 0.5f, 0.5f);
        tile->setShape(0, 0, 0, 1, 1, 1);
    } else if (shape == Tile::SHAPE_FENCE_GATE) {
        t.addOffset(-0.5f, -0.5f, -0.5f);
        t.begin();
        for (int64_t i = 0; i < 3; i++) {
            float w = 1 / 16.0f;
            if (i == 0) tile->setShape(0.5f - w, .3f, 0, 0.5f + w, 1, w * 2);
            if (i == 1) tile->setShape(0.5f - w, .3f, 1 - w * 2, 0.5f + w, 1, 1);
            if (i == 2) tile->setShape(0.5f - w, .5f, 0, 0.5f + w, 1 - w, 1);
            t.color(0xff, 0xff, 0xff);
            renderFaceUp(tile, 0, 0, 0, tile->getTexture(0));
            renderFaceDown(tile, 0, 0, 0, tile->getTexture(1));
            t.color(0x80, 0x80, 0x80);
            renderNorth(tile, 0, 0, 0, tile->getTexture(2));
            renderSouth(tile, 0, 0, 0, tile->getTexture(3));
            t.color(0xbb, 0xbb, 0xbb);
            renderWest(tile, 0, 0, 0, tile->getTexture(4));
            renderEast(tile, 0, 0, 0, tile->getTexture(5));
        }
        t.draw();
        tile->setShape(0, 0, 0, 1, 1, 1);
        t.addOffset(0.5f, 0.5f, 0.5f);
    }
}

bool TileRenderer::tesselateThinFenceInWorld(ThinFenceTile* tt, int64_t x, int64_t y, int64_t z) {
    const int64_t depth = 128;
    Tesselator& t = Tesselator::instance;
    float br = tt->getBrightness(level, x, y, z);
    int64_t col = tt->getColor(level, x, y, z);
    float r = ((col >> 16) & 0xff) / 255.0f;
    float g = ((col >> 8) & 0xff) / 255.0f;
    float b = ((col) & 0xff) / 255.0f;
    t.color(br * r, br * g, br * b);

    int64_t tex = 0, edgeTex = 0;
    if (fixedTexture >= 0) {
        tex = fixedTexture;
        edgeTex = fixedTexture;
    } else {
        int64_t data = level->getData(x, y, z);
        tex = tt->getTexture(0, data);
        edgeTex = tt->getEdgeTexture();
    }
    const int64_t xt = (tex & 0xf) << 4;
    const int64_t yt = tex & 0xf0;
    float u0 = (xt) / 256.0f;
    const float u1 = (xt + 7.99f) / 256.0f;
    const float u2 = (xt + 15.99f) / 256.0f;
    const float v0 = (yt) / 256.0f;
    const float v2 = (yt + 15.99f) / 256.0f;
    const int64_t xet = (edgeTex & 0xf) << 4;
    const int64_t yet = edgeTex & 0xf0;
    const float iu0 = (xet + 7) / 256.0f;
    const float iu1 = (xet + 8.99f) / 256.0f;
    const float iv0 = (yet) / 256.0f;
    const float iv1 = (yet + 8) / 256.0f;
    const float iv2 = (yet + 15.99f) / 256.0f;

    float xf, yf, zf;
    getRenderCoords(x, y, z, xf, yf, zf);
    const float x0 = xf;
    const float x1 = x0 + .5f;
    const float x2 = x0 + 1;
    const float y0 = yf + 0.001f;
    const float y1 = y0 + 1 - 0.002f;
    const float z0 = zf;
    const float z1 = z0 + .5f;
    const float z2 = z0 + 1;
    const float ix0 = x0 + .5f - 1.0f / 16.0f;
    const float ix1 = x0 + .5f + 1.0f / 16.0f;
    const float iz0 = z0 + .5f - 1.0f / 16.0f;
    const float iz1 = z0 + .5f + 1.0f / 16.0f;

    const bool n = tt->attachsTo(level->getTile(x, y, z - 1));
    const bool s = tt->attachsTo(level->getTile(x, y, z + 1));
    const bool w = tt->attachsTo(level->getTile(x - 1, y, z));
    const bool e = tt->attachsTo(level->getTile(x + 1, y, z));
    const bool up = tt->shouldRenderFace(level, x, y + 1, z, Facing::UP);
    const bool down = tt->shouldRenderFace(level, x, y - 1, z, Facing::DOWN);
    const float noZFightingOffset = 0.01f;

    if ((w && e) || (!w && !e && !n && !s)) {
        t.vertexUV(x0, y1, z1, u0, v0);
        t.vertexUV(x0, y0, z1, u0, v2);
        t.vertexUV(x2, y0, z1, u2, v2);
        t.vertexUV(x2, y1, z1, u2, v0);
        t.vertexUV(x2, y1, z1, u0, v0);
        t.vertexUV(x2, y0, z1, u0, v2);
        t.vertexUV(x0, y0, z1, u2, v2);
        t.vertexUV(x0, y1, z1, u2, v0);
        if (up) {
            t.vertexUV(x0, y1 + noZFightingOffset, iz1, iu1, iv2);
            t.vertexUV(x2, y1 + noZFightingOffset, iz1, iu1, iv0);
            t.vertexUV(x2, y1 + noZFightingOffset, iz0, iu0, iv0);
            t.vertexUV(x0, y1 + noZFightingOffset, iz0, iu0, iv2);
            t.vertexUV(x2, y1 + noZFightingOffset, iz1, iu1, iv2);
            t.vertexUV(x0, y1 + noZFightingOffset, iz1, iu1, iv0);
            t.vertexUV(x0, y1 + noZFightingOffset, iz0, iu0, iv0);
            t.vertexUV(x2, y1 + noZFightingOffset, iz0, iu0, iv2);
        } else {
            if (y < (depth - 1) && level->isEmptyTile(x - 1, y + 1, z)) {
                t.vertexUV(x0, y1 + noZFightingOffset, iz1, iu1, iv1);
                t.vertexUV(x1, y1 + noZFightingOffset, iz1, iu1, iv2);
                t.vertexUV(x1, y1 + noZFightingOffset, iz0, iu0, iv2);
                t.vertexUV(x0, y1 + noZFightingOffset, iz0, iu0, iv1);
                t.vertexUV(x1, y1 + noZFightingOffset, iz1, iu1, iv1);
                t.vertexUV(x0, y1 + noZFightingOffset, iz1, iu1, iv2);
                t.vertexUV(x0, y1 + noZFightingOffset, iz0, iu0, iv2);
                t.vertexUV(x1, y1 + noZFightingOffset, iz0, iu0, iv1);
            }
            if (y < (depth - 1) && level->isEmptyTile(x + 1, y + 1, z)) {
                t.vertexUV(x1, y1 + noZFightingOffset, iz1, iu1, iv0);
                t.vertexUV(x2, y1 + noZFightingOffset, iz1, iu1, iv1);
                t.vertexUV(x2, y1 + noZFightingOffset, iz0, iu0, iv1);
                t.vertexUV(x1, y1 + noZFightingOffset, iz0, iu0, iv0);
                t.vertexUV(x2, y1 + noZFightingOffset, iz1, iu1, iv0);
                t.vertexUV(x1, y1 + noZFightingOffset, iz1, iu1, iv1);
                t.vertexUV(x1, y1 + noZFightingOffset, iz0, iu0, iv1);
                t.vertexUV(x2, y1 + noZFightingOffset, iz0, iu0, iv0);
            }
        }
        if (down) {
            t.vertexUV(x0, y0 - noZFightingOffset, iz1, iu1, iv2);
            t.vertexUV(x2, y0 - noZFightingOffset, iz1, iu1, iv0);
            t.vertexUV(x2, y0 - noZFightingOffset, iz0, iu0, iv0);
            t.vertexUV(x0, y0 - noZFightingOffset, iz0, iu0, iv2);
            t.vertexUV(x2, y0 - noZFightingOffset, iz1, iu1, iv2);
            t.vertexUV(x0, y0 - noZFightingOffset, iz1, iu1, iv0);
            t.vertexUV(x0, y0 - noZFightingOffset, iz0, iu0, iv0);
            t.vertexUV(x2, y0 - noZFightingOffset, iz0, iu0, iv2);
        } else {
            if (y > 1 && level->isEmptyTile(x - 1, y - 1, z)) {
                t.vertexUV(x0, y0 - noZFightingOffset, iz1, iu1, iv1);
                t.vertexUV(x1, y0 - noZFightingOffset, iz1, iu1, iv2);
                t.vertexUV(x1, y0 - noZFightingOffset, iz0, iu0, iv2);
                t.vertexUV(x0, y0 - noZFightingOffset, iz0, iu0, iv1);
                t.vertexUV(x1, y0 - noZFightingOffset, iz1, iu1, iv1);
                t.vertexUV(x0, y0 - noZFightingOffset, iz1, iu1, iv2);
                t.vertexUV(x0, y0 - noZFightingOffset, iz0, iu0, iv2);
                t.vertexUV(x1, y0 - noZFightingOffset, iz0, iu0, iv1);
            }
            if (y > 1 && level->isEmptyTile(x + 1, y - 1, z)) {
                t.vertexUV(x1, y0 - noZFightingOffset, iz1, iu1, iv0);
                t.vertexUV(x2, y0 - noZFightingOffset, iz1, iu1, iv1);
                t.vertexUV(x2, y0 - noZFightingOffset, iz0, iu0, iv1);
                t.vertexUV(x1, y0 - noZFightingOffset, iz0, iu0, iv0);
                t.vertexUV(x2, y0 - noZFightingOffset, iz1, iu1, iv0);
                t.vertexUV(x1, y0 - noZFightingOffset, iz1, iu1, iv1);
                t.vertexUV(x1, y0 - noZFightingOffset, iz0, iu0, iv1);
                t.vertexUV(x2, y0 - noZFightingOffset, iz0, iu0, iv0);
            }
        }
    } else if (w && !e) {
        t.vertexUV(x0, y1, z1, u0, v0);
        t.vertexUV(x0, y0, z1, u0, v2);
        t.vertexUV(x1, y0, z1, u1, v2);
        t.vertexUV(x1, y1, z1, u1, v0);
        t.vertexUV(x1, y1, z1, u0, v0);
        t.vertexUV(x1, y0, z1, u0, v2);
        t.vertexUV(x0, y0, z1, u1, v2);
        t.vertexUV(x0, y1, z1, u1, v0);
        if (!s && !n) {
            t.vertexUV(x1, y1, iz1, iu0, iv0);
            t.vertexUV(x1, y0, iz1, iu0, iv2);
            t.vertexUV(x1, y0, iz0, iu1, iv2);
            t.vertexUV(x1, y1, iz0, iu1, iv0);
            t.vertexUV(x1, y1, iz0, iu0, iv0);
            t.vertexUV(x1, y0, iz0, iu0, iv2);
            t.vertexUV(x1, y0, iz1, iu1, iv2);
            t.vertexUV(x1, y1, iz1, iu1, iv0);
        }
        if (up || (y < (depth - 1) && level->isEmptyTile(x - 1, y + 1, z))) {
            t.vertexUV(x0, y1 + noZFightingOffset, iz1, iu1, iv1);
            t.vertexUV(x1, y1 + noZFightingOffset, iz1, iu1, iv2);
            t.vertexUV(x1, y1 + noZFightingOffset, iz0, iu0, iv2);
            t.vertexUV(x0, y1 + noZFightingOffset, iz0, iu0, iv1);
            t.vertexUV(x1, y1 + noZFightingOffset, iz1, iu1, iv1);
            t.vertexUV(x0, y1 + noZFightingOffset, iz1, iu1, iv2);
            t.vertexUV(x0, y1 + noZFightingOffset, iz0, iu0, iv2);
            t.vertexUV(x1, y1 + noZFightingOffset, iz0, iu0, iv1);
        }
        if (down || (y > 1 && level->isEmptyTile(x - 1, y - 1, z))) {
            t.vertexUV(x0, y0 - noZFightingOffset, iz1, iu1, iv1);
            t.vertexUV(x1, y0 - noZFightingOffset, iz1, iu1, iv2);
            t.vertexUV(x1, y0 - noZFightingOffset, iz0, iu0, iv2);
            t.vertexUV(x0, y0 - noZFightingOffset, iz0, iu0, iv1);
            t.vertexUV(x1, y0 - noZFightingOffset, iz1, iu1, iv1);
            t.vertexUV(x0, y0 - noZFightingOffset, iz1, iu1, iv2);
            t.vertexUV(x0, y0 - noZFightingOffset, iz0, iu0, iv2);
            t.vertexUV(x1, y0 - noZFightingOffset, iz0, iu0, iv1);
        }
    } else if (!w && e) {
        t.vertexUV(x1, y1, z1, u1, v0);
        t.vertexUV(x1, y0, z1, u1, v2);
        t.vertexUV(x2, y0, z1, u2, v2);
        t.vertexUV(x2, y1, z1, u2, v0);
        t.vertexUV(x2, y1, z1, u1, v0);
        t.vertexUV(x2, y0, z1, u1, v2);
        t.vertexUV(x1, y0, z1, u2, v2);
        t.vertexUV(x1, y1, z1, u2, v0);
        if (!s && !n) {
            t.vertexUV(x1, y1, iz0, iu0, iv0);
            t.vertexUV(x1, y0, iz0, iu0, iv2);
            t.vertexUV(x1, y0, iz1, iu1, iv2);
            t.vertexUV(x1, y1, iz1, iu1, iv0);
            t.vertexUV(x1, y1, iz1, iu0, iv0);
            t.vertexUV(x1, y0, iz1, iu0, iv2);
            t.vertexUV(x1, y0, iz0, iu1, iv2);
            t.vertexUV(x1, y1, iz0, iu1, iv0);
        }
        if (up || (y < (depth - 1) && level->isEmptyTile(x + 1, y + 1, z))) {
            t.vertexUV(x1, y1 + noZFightingOffset, iz1, iu1, iv0);
            t.vertexUV(x2, y1 + noZFightingOffset, iz1, iu1, iv1);
            t.vertexUV(x2, y1 + noZFightingOffset, iz0, iu0, iv1);
            t.vertexUV(x1, y1 + noZFightingOffset, iz0, iu0, iv0);
            t.vertexUV(x2, y1 + noZFightingOffset, iz1, iu1, iv0);
            t.vertexUV(x1, y1 + noZFightingOffset, iz1, iu1, iv1);
            t.vertexUV(x1, y1 + noZFightingOffset, iz0, iu0, iv1);
            t.vertexUV(x2, y1 + noZFightingOffset, iz0, iu0, iv0);
        }
        if (down || (y > 1 && level->isEmptyTile(x + 1, y - 1, z))) {
            t.vertexUV(x1, y0 - noZFightingOffset, iz1, iu1, iv0);
            t.vertexUV(x2, y0 - noZFightingOffset, iz1, iu1, iv1);
            t.vertexUV(x2, y0 - noZFightingOffset, iz0, iu0, iv1);
            t.vertexUV(x1, y0 - noZFightingOffset, iz0, iu0, iv0);
            t.vertexUV(x2, y0 - noZFightingOffset, iz1, iu1, iv0);
            t.vertexUV(x1, y0 - noZFightingOffset, iz1, iu1, iv1);
            t.vertexUV(x1, y0 - noZFightingOffset, iz0, iu0, iv1);
            t.vertexUV(x2, y0 - noZFightingOffset, iz0, iu0, iv0);
        }
    }
    if ((n && s) || (!w && !e && !n && !s)) {
        t.vertexUV(x1, y1, z2, u0, v0);
        t.vertexUV(x1, y0, z2, u0, v2);
        t.vertexUV(x1, y0, z0, u2, v2);
        t.vertexUV(x1, y1, z0, u2, v0);
        t.vertexUV(x1, y1, z0, u0, v0);
        t.vertexUV(x1, y0, z0, u0, v2);
        t.vertexUV(x1, y0, z2, u2, v2);
        t.vertexUV(x1, y1, z2, u2, v0);
        if (up) {
            t.vertexUV(ix1, y1, z2, iu1, iv2);
            t.vertexUV(ix1, y1, z0, iu1, iv0);
            t.vertexUV(ix0, y1, z0, iu0, iv0);
            t.vertexUV(ix0, y1, z2, iu0, iv2);
            t.vertexUV(ix1, y1, z0, iu1, iv2);
            t.vertexUV(ix1, y1, z2, iu1, iv0);
            t.vertexUV(ix0, y1, z2, iu0, iv0);
            t.vertexUV(ix0, y1, z0, iu0, iv2);
        } else {
            if (y < (depth - 1) && level->isEmptyTile(x, y + 1, z - 1)) {
                t.vertexUV(ix0, y1, z0, iu1, iv0);
                t.vertexUV(ix0, y1, z1, iu1, iv1);
                t.vertexUV(ix1, y1, z1, iu0, iv1);
                t.vertexUV(ix1, y1, z0, iu0, iv0);
                t.vertexUV(ix0, y1, z1, iu1, iv0);
                t.vertexUV(ix0, y1, z0, iu1, iv1);
                t.vertexUV(ix1, y1, z0, iu0, iv1);
                t.vertexUV(ix1, y1, z1, iu0, iv0);
            }
            if (y < (depth - 1) && level->isEmptyTile(x, y + 1, z + 1)) {
                t.vertexUV(ix0, y1, z1, iu0, iv1);
                t.vertexUV(ix0, y1, z2, iu0, iv2);
                t.vertexUV(ix1, y1, z2, iu1, iv2);
                t.vertexUV(ix1, y1, z1, iu1, iv1);
                t.vertexUV(ix0, y1, z2, iu0, iv1);
                t.vertexUV(ix0, y1, z1, iu0, iv2);
                t.vertexUV(ix1, y1, z1, iu1, iv2);
                t.vertexUV(ix1, y1, z2, iu1, iv1);
            }
        }
        if (down) {
            t.vertexUV(ix1, y0, z2, iu1, iv2);
            t.vertexUV(ix1, y0, z0, iu1, iv0);
            t.vertexUV(ix0, y0, z0, iu0, iv0);
            t.vertexUV(ix0, y0, z2, iu0, iv2);
            t.vertexUV(ix1, y0, z0, iu1, iv2);
            t.vertexUV(ix1, y0, z2, iu1, iv0);
            t.vertexUV(ix0, y0, z2, iu0, iv0);
            t.vertexUV(ix0, y0, z0, iu0, iv2);
        } else {
            if (y > 1 && level->isEmptyTile(x, y - 1, z - 1)) {
                t.vertexUV(ix0, y0, z0, iu1, iv0);
                t.vertexUV(ix0, y0, z1, iu1, iv1);
                t.vertexUV(ix1, y0, z1, iu0, iv1);
                t.vertexUV(ix1, y0, z0, iu0, iv0);
                t.vertexUV(ix0, y0, z1, iu1, iv0);
                t.vertexUV(ix0, y0, z0, iu1, iv1);
                t.vertexUV(ix1, y0, z0, iu0, iv1);
                t.vertexUV(ix1, y0, z1, iu0, iv0);
            }
            if (y > 1 && level->isEmptyTile(x, y - 1, z + 1)) {
                t.vertexUV(ix0, y0, z1, iu0, iv1);
                t.vertexUV(ix0, y0, z2, iu0, iv2);
                t.vertexUV(ix1, y0, z2, iu1, iv2);
                t.vertexUV(ix1, y0, z1, iu1, iv1);
                t.vertexUV(ix0, y0, z2, iu0, iv1);
                t.vertexUV(ix0, y0, z1, iu0, iv2);
                t.vertexUV(ix1, y0, z1, iu1, iv2);
                t.vertexUV(ix1, y0, z2, iu1, iv1);
            }
        }
    } else if (n && !s) {
        t.vertexUV(x1, y1, z0, u0, v0);
        t.vertexUV(x1, y0, z0, u0, v2);
        t.vertexUV(x1, y0, z1, u1, v2);
        t.vertexUV(x1, y1, z1, u1, v0);
        t.vertexUV(x1, y1, z1, u0, v0);
        t.vertexUV(x1, y0, z1, u0, v2);
        t.vertexUV(x1, y0, z0, u1, v2);
        t.vertexUV(x1, y1, z0, u1, v0);
        if (!e && !w) {
            t.vertexUV(ix0, y1, z1, iu0, iv0);
            t.vertexUV(ix0, y0, z1, iu0, iv2);
            t.vertexUV(ix1, y0, z1, iu1, iv2);
            t.vertexUV(ix1, y1, z1, iu1, iv0);
            t.vertexUV(ix1, y1, z1, iu0, iv0);
            t.vertexUV(ix1, y0, z1, iu0, iv2);
            t.vertexUV(ix0, y0, z1, iu1, iv2);
            t.vertexUV(ix0, y1, z1, iu1, iv0);
        }
        if (up || (y < (depth - 1) && level->isEmptyTile(x, y + 1, z - 1))) {
            t.vertexUV(ix0, y1, z0, iu1, iv0);
            t.vertexUV(ix0, y1, z1, iu1, iv1);
            t.vertexUV(ix1, y1, z1, iu0, iv1);
            t.vertexUV(ix1, y1, z0, iu0, iv0);
            t.vertexUV(ix0, y1, z1, iu1, iv0);
            t.vertexUV(ix0, y1, z0, iu1, iv1);
            t.vertexUV(ix1, y1, z0, iu0, iv1);
            t.vertexUV(ix1, y1, z1, iu0, iv0);
        }
        if (down || (y > 1 && level->isEmptyTile(x, y - 1, z - 1))) {
            t.vertexUV(ix0, y0, z0, iu1, iv0);
            t.vertexUV(ix0, y0, z1, iu1, iv1);
            t.vertexUV(ix1, y0, z1, iu0, iv1);
            t.vertexUV(ix1, y0, z0, iu0, iv0);
            t.vertexUV(ix0, y0, z1, iu1, iv0);
            t.vertexUV(ix0, y0, z0, iu1, iv1);
            t.vertexUV(ix1, y0, z0, iu0, iv1);
            t.vertexUV(ix1, y0, z1, iu0, iv0);
        }
    } else if (!n && s) {
        t.vertexUV(x1, y1, z1, u1, v0);
        t.vertexUV(x1, y0, z1, u1, v2);
        t.vertexUV(x1, y0, z2, u2, v2);
        t.vertexUV(x1, y1, z2, u2, v0);
        t.vertexUV(x1, y1, z2, u1, v0);
        t.vertexUV(x1, y0, z2, u1, v2);
        t.vertexUV(x1, y0, z1, u2, v2);
        t.vertexUV(x1, y1, z1, u2, v0);
        if (!e && !w) {
            t.vertexUV(ix1, y1, z1, iu0, iv0);
            t.vertexUV(ix1, y0, z1, iu0, iv2);
            t.vertexUV(ix0, y0, z1, iu1, iv2);
            t.vertexUV(ix0, y1, z1, iu1, iv0);
            t.vertexUV(ix0, y1, z1, iu0, iv0);
            t.vertexUV(ix0, y0, z1, iu0, iv2);
            t.vertexUV(ix1, y0, z1, iu1, iv2);
            t.vertexUV(ix1, y1, z1, iu1, iv0);
        }
        if (up || (y < (depth - 1) && level->isEmptyTile(x, y + 1, z + 1))) {
            t.vertexUV(ix0, y1, z1, iu0, iv1);
            t.vertexUV(ix0, y1, z2, iu0, iv2);
            t.vertexUV(ix1, y1, z2, iu1, iv2);
            t.vertexUV(ix1, y1, z1, iu1, iv1);
            t.vertexUV(ix0, y1, z2, iu0, iv1);
            t.vertexUV(ix0, y1, z1, iu0, iv2);
            t.vertexUV(ix1, y1, z1, iu1, iv2);
            t.vertexUV(ix1, y1, z2, iu1, iv1);
        }
        if (down || (y > 1 && level->isEmptyTile(x, y - 1, z + 1))) {
            t.vertexUV(ix0, y0, z1, iu0, iv1);
            t.vertexUV(ix0, y0, z2, iu0, iv2);
            t.vertexUV(ix1, y0, z2, iu1, iv2);
            t.vertexUV(ix1, y0, z1, iu1, iv1);
            t.vertexUV(ix0, y0, z2, iu0, iv1);
            t.vertexUV(ix0, y0, z1, iu0, iv2);
            t.vertexUV(ix1, y0, z1, iu1, iv2);
            t.vertexUV(ix1, y0, z2, iu1, iv1);
        }
    }
    return true;
}

void TileRenderer::tesselateRowTexture( Tile* tt, int64_t data, float x, float y, float z ) {
    Tesselator& t = Tesselator::instance;
    int64_t tex = tt->getTexture(0, data);
    if (fixedTexture >= 0) tex = fixedTexture;
    int64_t xt = (tex & 0xf) << 4;
    int64_t yt = tex & 0xf0;
    float u0 = (xt) / 256.0f;
    float u1 = (xt + 15.99f) / 256.f;
    float v0 = (yt) / 256.0f;
    float v1 = (yt + 15.99f) / 256.0f;

    float x0 = x + 0.5f - 0.25f;
    float x1 = x + 0.5f + 0.25f;
    float z0 = z + 0.5f - 0.5f;
    float z1 = z + 0.5f + 0.5f;
    t.vertexUV(x0, y + 1, z0, u0, v0);
    t.vertexUV(x0, y + 0, z0, u0, v1);
    t.vertexUV(x0, y + 0, z1, u1, v1);
    t.vertexUV(x0, y + 1, z1, u1, v0);
    t.vertexUV(x0, y + 1, z1, u0, v0);
    t.vertexUV(x0, y + 0, z1, u0, v1);
    t.vertexUV(x0, y + 0, z0, u1, v1);
    t.vertexUV(x0, y + 1, z0, u1, v0);
    t.vertexUV(x1, y + 1, z1, u0, v0);
    t.vertexUV(x1, y + 0, z1, u0, v1);
    t.vertexUV(x1, y + 0, z0, u1, v1);
    t.vertexUV(x1, y + 1, z0, u1, v0);
    t.vertexUV(x1, y + 1, z0, u0, v0);
    t.vertexUV(x1, y + 0, z0, u0, v1);
    t.vertexUV(x1, y + 0, z1, u1, v1);
    t.vertexUV(x1, y + 1, z1, u1, v0);

    x0 = x + 0.5f - 0.5f;
    x1 = x + 0.5f + 0.5f;
    z0 = z + 0.5f - 0.25f;
    z1 = z + 0.5f + 0.25f;
    t.vertexUV(x0, y + 1, z0, u0, v0);
    t.vertexUV(x0, y + 0, z0, u0, v1);
    t.vertexUV(x1, y + 0, z0, u1, v1);
    t.vertexUV(x1, y + 1, z0, u1, v0);
    t.vertexUV(x1, y + 1, z0, u0, v0);
    t.vertexUV(x1, y + 0, z0, u0, v1);
    t.vertexUV(x0, y + 0, z0, u1, v1);
    t.vertexUV(x0, y + 1, z0, u1, v0);
    t.vertexUV(x1, y + 1, z1, u0, v0);
    t.vertexUV(x1, y + 0, z1, u0, v1);
    t.vertexUV(x0, y + 0, z1, u1, v1);
    t.vertexUV(x0, y + 1, z1, u1, v0);
    t.vertexUV(x0, y + 1, z1, u0, v0);
    t.vertexUV(x0, y + 0, z1, u0, v1);
    t.vertexUV(x1, y + 0, z1, u1, v1);
    t.vertexUV(x1, y + 1, z1, u1, v0);
}

