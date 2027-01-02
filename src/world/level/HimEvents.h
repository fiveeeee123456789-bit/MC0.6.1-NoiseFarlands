#ifndef NET_MINECRAFT_WORLD_LEVEL__HimEvents_H__
#define NET_MINECRAFT_WORLD_LEVEL__HimEvents_H__

class Level;

// 随机灵异事件。没召唤 Him 时只能从调试面板触发。
namespace HimEvents {
    enum Event { CHAT, JOIN, GARBLE, STEPS, DOORS, TORCHES, EYES, STARE, HOTBAR, NOISE, COUNT };
    bool trigger(Level* level, int event);   // 条件不满足（比如附近没有门）返回 false
    void tick(Level* level);                 // 推进持续中的事件
    void random(Level* level);               // 随机挑一个
}

#endif
