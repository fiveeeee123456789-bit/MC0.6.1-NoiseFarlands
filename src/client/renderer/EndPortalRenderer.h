#ifndef NET_MINECRAFT_CLIENT_RENDERER__EndPortalRenderer_H__
#define NET_MINECRAFT_CLIENT_RENDERER__EndPortalRenderer_H__

class Level;
class Mob;

// 末地传送门表面：黑底 + 多层视差星点（固定管线下模拟原版效果，不用贴图）
void renderEndPortals(Level* level, class Textures* textures, Mob* camera, float a);
// Him 出现时的闪电
void renderHimLightning(Level* level, Mob* camera, float a);
class Textures;
// 雷雨时的雨丝
void renderRain(Level* level, Textures* textures, Mob* camera, float a);
// 原版末地天空（以相机为中心的贴图盒子）
void renderEndSky(Textures* textures);

#endif
