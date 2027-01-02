#ifndef NET_MINECRAFT_WORLD_LEVEL__HimHaunting_H__
#define NET_MINECRAFT_WORLD_LEVEL__HimHaunting_H__

#include <string>
class Level;

// Him 的传说：一个世界只有一座祭坛。召唤瞬间落雷、下雨、天黑，Him 突脸后消失；
// 之后远远地偷看，并留下无叶树林、2x2 矿道、沙金字塔、孤零零的红石火把。
namespace HimHaunting {
    enum State { NONE = 0, HAUNTING = 2 };
    enum Debug { D_SUMMON, D_SCARE, D_SIGHT, D_STRIP, D_TUNNEL, D_PYRAMID, D_TORCH, D_STORM, D_ALTAR, D_RESET, D_DAY, D_BOLT, D_VANISH, D_COUNT };

    bool summonFromAltar(Level* level, int x, int y, int z);   // 已经召唤过则返回 false
    void summonFromEgg(Level* level, double x, double y, double z);
    void tick(Level* level);

    std::string debug(Level* level, int action);   // 调试面板：执行并返回结果说明
    std::string status(Level* level);
}

#endif
