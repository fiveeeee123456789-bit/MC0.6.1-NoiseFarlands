#ifndef NET_MINECRAFT_WORLD_LEVEL__FoliageColor_H__
#define NET_MINECRAFT_WORLD_LEVEL__FoliageColor_H__

class FoliageColor
{
public:
    static int getEndGrassColor()    { return 0x8EB971; }
    static int getEndFoliageColor()  { return 0x71A74D; }
    static int getEndDeadColor()     { return 0xA17448; }
    // 高版本 Java 版的森林色调（偏深的绿色）
    static int getEvergreenColor()  { return 0x619961; }   // 云杉
    static int getBirchColor()      { return 0x80A755; }   // 白桦
    static int getDefaultColor()    { return 0x59AE30; }   // 橡树叶
    static int getGrassColor()      { return 0x79C05A; }   // 草方块与高草

private:
    // 防止实例化
    FoliageColor() {}
};

#endif
