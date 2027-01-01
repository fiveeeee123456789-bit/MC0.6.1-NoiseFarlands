#ifndef NET_MINECRAFT_WORLD_LEVEL_TILE__EndPortalRing_H__
#define NET_MINECRAFT_WORLD_LEVEL_TILE__EndPortalRing_H__

#include <cstdint>

// 查找包含 (x,z) 的完整框架环：3x3 内部，四边各 3 个已镶眼的框架（角不需要）。
// hasEye(x, z) 返回该格是否为“已镶眼的框架”。找到时写出中心坐标。
template <class HasEye>
bool findEndPortalRing(HasEye hasEye, int64_t x, int64_t z, int64_t& centerX, int64_t& centerZ) {
    for (int64_t cx = x - 2; cx <= x + 2; ++cx) {
        for (int64_t cz = z - 2; cz <= z + 2; ++cz) {
            bool ok = true;
            for (int i = -1; ok && i <= 1; ++i)
                ok = hasEye(cx - 2, cz + i) && hasEye(cx + 2, cz + i)
                  && hasEye(cx + i, cz - 2) && hasEye(cx + i, cz + 2);
            if (ok) { centerX = cx; centerZ = cz; return true; }
        }
    }
    return false;
}

#endif
