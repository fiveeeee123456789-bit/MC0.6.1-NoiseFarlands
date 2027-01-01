#ifndef NET_MINECRAFT_WORLD_LEVEL__HimHaunting_H__
#define NET_MINECRAFT_WORLD_LEVEL__HimHaunting_H__

class Level;

// Him 的传说：一个世界只有一座祭坛；召唤后他走下祭坛，天黑、落雷，
// 之后远远地偷看，并留下无叶树林、2x2 矿道、沙金字塔、孤零零的红石火把。
namespace HimHaunting {
    enum State { NONE = 0, AWAKENING = 1, HAUNTING = 2 };
    bool summonFromAltar(Level* level, int x, int y, int z);   // 已经召唤过则返回 false
    void summonFromEgg(Level* level, double x, double y, double z);
    void tick(Level* level);
}

#endif
