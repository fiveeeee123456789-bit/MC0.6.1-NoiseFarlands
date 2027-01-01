#ifndef NET_MINECRAFT_CLIENT_RENDERER__EndPortalRenderer_H__
#define NET_MINECRAFT_CLIENT_RENDERER__EndPortalRenderer_H__

class Level;
class Mob;

// 末地传送门表面：黑底 + 多层视差星点（固定管线下模拟原版效果，不用贴图）
void renderEndPortals(Level* level, Mob* camera, float a);
// Him 出现时的闪电
void renderHimLightning(Level* level, Mob* camera, float a);

#endif
