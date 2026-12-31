#ifndef NET_MINECRAFT_CLIENT_RENDERER__SmoothLight_H__
#define NET_MINECRAFT_CLIENT_RENDERER__SmoothLight_H__

// 平滑光照：逐顶点采样面前方的 4 格，带环境光遮蔽与四边形对角线翻转。
// 面编号与顶点顺序和 TileRenderer 的 renderFaceXxx 一致。
//
// Sampler 需要提供： float light(x,y,z);  bool solid(x,y,z);

#include <cstdint>

namespace SmoothLight {

struct Face {
    float light[4];   // 四个顶点的亮度（已含遮蔽）
    bool flip;        // true 时应改用另一条对角线
};

template <class Sampler>
inline Face compute(Sampler& s, int face, const float lo[3], const float hi[3],
                    int64_t x, int64_t y, int64_t z)
{
    // 每个顶点在各轴上取 lo(0) 还是 hi(1)
    static const unsigned char V[6][4][3] = {
        { {0,0,1}, {0,0,0}, {1,0,0}, {1,0,1} },   // 下
        { {1,1,1}, {1,1,0}, {0,1,0}, {0,1,1} },   // 上
        { {0,1,0}, {1,1,0}, {1,0,0}, {0,0,0} },   // 北 -z
        { {0,1,1}, {0,0,1}, {1,0,1}, {1,1,1} },   // 南 +z
        { {0,1,1}, {0,1,0}, {0,0,0}, {0,0,1} },   // 西 -x
        { {1,0,1}, {1,0,0}, {1,1,0}, {1,1,1} },   // 东 +x
    };
    static const float AO[4] = { 1.0f, 0.8f, 0.65f, 0.5f };

    const int axis = face < 2 ? 1 : (face < 4 ? 2 : 0);
    const int a = axis == 0 ? 1 : 0;              // 面内的两个轴
    const int b = axis == 2 ? 1 : 2;
    const int dir = (face & 1) ? 1 : -1;

    int64_t base[3] = { x, y, z };
    int64_t c[3] = { x, y, z };
    c[axis] += dir;
    // 缩进的面（半砖顶面等）：只有当外侧被实心方块挡住时，才改用本格取光
    const bool inset = (face & 1) ? hi[axis] < 0.999f : lo[axis] > 0.001f;
    if (inset && s.solid(c[0], c[1], c[2])) c[axis] = base[axis];

    const float centerLight = s.light(c[0], c[1], c[2]);
    const bool centerSolid = s.solid(c[0], c[1], c[2]);

    float grid[2][2];
    for (int i = 0; i < 2; ++i) {
        for (int j = 0; j < 2; ++j) {
            int64_t p1[3] = { c[0], c[1], c[2] };
            int64_t p2[3] = { c[0], c[1], c[2] };
            p1[a] += i ? 1 : -1;
            p2[b] += j ? 1 : -1;
            const bool s1 = s.solid(p1[0], p1[1], p1[2]);
            const bool s2 = s.solid(p2[0], p2[1], p2[2]);
            int64_t pc[3] = { p1[0], p1[1], p1[2] };
            pc[b] = p2[b];
            // 两条边都被挡住时，角上的方块不可见，也不能让它的光漏过来
            const bool sc = (s1 && s2) ? true : s.solid(pc[0], pc[1], pc[2]);

            float sum = 0;
            int n = 0;
            if (!centerSolid) { sum += centerLight; ++n; }
            if (!s1) { sum += s.light(p1[0], p1[1], p1[2]); ++n; }
            if (!s2) { sum += s.light(p2[0], p2[1], p2[2]); ++n; }
            if (!sc) { sum += s.light(pc[0], pc[1], pc[2]); ++n; }
            const float avg = n ? sum / n : centerLight;
            const int occluders = (s1 && s2) ? 3 : (int)s1 + (int)s2 + (int)sc;
            grid[i][j] = avg * AO[occluders];
        }
    }

    Face out;
    for (int k = 0; k < 4; ++k) {
        float u = V[face][k][a] ? hi[a] : lo[a];
        float v = V[face][k][b] ? hi[b] : lo[b];
        u = u < 0 ? 0 : (u > 1 ? 1 : u);
        v = v < 0 ? 0 : (v > 1 ? 1 : v);
        const float low  = grid[0][0] + (grid[1][0] - grid[0][0]) * u;
        const float high = grid[0][1] + (grid[1][1] - grid[0][1]) * u;
        out.light[k] = low + (high - low) * v;
    }
    out.flip = out.light[0] + out.light[2] < out.light[1] + out.light[3];
    return out;
}

} // namespace SmoothLight

#endif
