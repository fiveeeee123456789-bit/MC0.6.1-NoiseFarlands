#ifndef NET_MINECRAFT_CLIENT_RENDERER__TileRenderer_H__
#define NET_MINECRAFT_CLIENT_RENDERER__TileRenderer_H__

//package net.minecraft.client.renderer;
#include <cstdint>
#include <vector>

class Tile;
class FenceTile;
class FenceGateTile;
class ThinFenceTile;
class StairTile;
class LevelSource;
class Material;

class TileRenderer
{
public:
    TileRenderer(LevelSource* level = 0);

    static bool stripeRepairEnabled;

    // 以 (x0,y0,z0) 为最小角的 16³ 区段开启缓存
    void beginSection(int64_t x0, int64_t y0, int64_t z0);

    void tesselateInWorld(Tile* tile, int64_t x, int64_t y, int64_t z, int64_t fixedTexture);
    bool tesselateInWorld(Tile* tt, int64_t x, int64_t y, int64_t z);
	void tesselateInWorldNoCulling(Tile* tile, int64_t x, int64_t y, int64_t z);

	bool tesselateTorchInWorld(Tile* tt, int64_t x, int64_t y, int64_t z);
    bool tesselateLadderInWorld(Tile* tt, int64_t x, int64_t y, int64_t z);
    bool tesselateCactusInWorld(Tile* tt, int64_t x, int64_t y, int64_t z);
    bool tesselateCactusInWorld(Tile* tt, int64_t x, int64_t y, int64_t z, float r, float g, float b);
	bool tesselateCrossInWorld(Tile* tt, int64_t x, int64_t y, int64_t z);
	bool tesselateStemInWorld(Tile* _tt, int64_t x, int64_t y, int64_t z);
	// 文件：src/client/renderer/TileRenderer.h
    // ...
    bool tesselateWaterInWorld( Tile* tt, int64_t x, int64_t y, int64_t z );   // ★ 改为 int64_t
    // ...
	bool tesselateStairsInWorld(StairTile* tt, int64_t x, int64_t y, int64_t z);
	bool tesselateDoorInWorld(Tile* tt, int64_t x, int64_t y, int64_t z);
	bool tesselateFenceInWorld(FenceTile* tt, int64_t x, int64_t y, int64_t z);
	bool tesselateThinFenceInWorld(ThinFenceTile* tt, int64_t x, int64_t y, int64_t z);
	bool tesselateFenceGateInWorld(FenceGateTile* tt, int64_t x, int64_t y, int64_t z);
	bool tesselateBedInWorld(Tile *tt, int64_t x, int64_t y, int64_t z);
	bool tesselateRowInWorld(Tile* tt, int64_t x, int64_t y, int64_t z);

    void tesselateTorch(Tile* tt, float x, float y, float z, float xxa, float zza);
	void tesselateCrossTexture(Tile* tt, int64_t data, float x, float y, float z);
	void tesselateStemTexture(Tile* tt, int64_t data, float h, float x, float y, float z);
	void tesselateStemDirTexture(Tile* tt, int64_t data, int64_t dir, float h, float x, float y, float z);
	void tesselateRowTexture(Tile* tt, int64_t data, float x, float y, float z);

    void renderBlock(Tile* tt, LevelSource* level, int64_t x, int64_t y, int64_t z);

    /*public*/
	bool tesselateBlockInWorld(Tile* tt, int64_t x, int64_t y, int64_t z);
    bool tesselateBlockInWorld(Tile* tt, int64_t x, int64_t y, int64_t z, float r, float g, float b);
	bool tesselateBlockInWorldWithAmbienceOcclusion(Tile* tt, int64_t pX, int64_t pY, int64_t pZ, float pBaseRed, float pBaseGreen, float pBaseBlue);

    void renderFaceDown(Tile* tt, float x, float y, float z, int64_t tex);
    void renderFaceUp(Tile* tt, float x, float y, float z, int64_t tex);
    void renderNorth(Tile* tt, float x, float y, float z, int64_t tex);
    void renderSouth(Tile* tt, float x, float y, float z, int64_t tex);
    void renderWest(Tile* tt, float x, float y, float z, int64_t tex);
    void renderEast(Tile* tt, float x, float y, float z, int64_t tex);

    void renderTile(Tile* tile, int64_t data);
	void renderGuiTile(Tile* tile, int64_t data);

    static bool canRender(int64_t renderShape);
private:
    float getWaterHeight( int64_t x, int64_t y, int64_t z, const Material* m );

    LevelSource* level;
	int64_t fixedTexture;
	bool xFlipTexture;
	bool noCulling;

	bool applyAmbienceOcclusion;
	float _vc[4][3];      // 平滑光照：四个顶点的颜色
	bool _flipQuad;       // 平滑光照：是否翻转对角线

	struct QuadVertex { float x, y, z, u, v; };
	void emitQuad(const QuadVertex (&q)[4]);

	// 区块构建期间的亮度/遮挡缓存，每格只向 LevelSource 查一次
	static const int CACHE = 20;
	std::vector<float> _cacheLight;
	std::vector<uint8_t> _cacheFlags;
	int64_t _cacheX, _cacheY, _cacheZ;
	int cacheIndex(int64_t x, int64_t y, int64_t z) const;
	float cachedLight(int64_t x, int64_t y, int64_t z);
	bool cachedSolid(int64_t x, int64_t y, int64_t z);
	friend struct TileLightSampler;
};


#endif /*NET_MINECRAFT_CLIENT_RENDERER__TileRenderer_H__*/
