#ifndef NET_MINECRAFT_WORLD_ENTITY_MONSTER__Him_H__
#define NET_MINECRAFT_WORLD_ENTITY_MONSTER__Him_H__

#include <string>
#include "Monster.h"
#include "../EntityTypes.h"
#include "../EntityRendererId.h"
#include "../ai/goal/GoalSelector.h"
#include "../ai/control/JumpControl.h"
#include "../ai/control/MoveControl.h"
#include "../player/Player.h"
#include "../../level/Level.h"
#include "../../../util/Mth.h"

// Him：白眼史蒂夫。不会受伤、不会死亡、不攻击，只是看着你。
// 出现、消失和“搞建筑”由 HimHaunting 控制。
class Him : public Monster
{
    typedef Monster super;
public:
    bool disturbed;   // 被人打了一下：下一刻消失

    Him(Level* level) : super(level), disturbed(false) {
        entityRendererId = ER_HIM_RENDERER;
        textureName = "mob/him.png";
        runSpeed = 0;
        targetSelector = new GoalSelector();
        goalSelector = new GoalSelector();
        moveControl = new MoveControl(this);
        jumpControl = new JumpControl(this);
    }
    ~Him() {
        delete goalSelector;
        delete targetSelector;
        delete moveControl;
        delete jumpControl;
    }
    int getMaxHealth() { return 40; }
    int getEntityTypeId() const { return MobTypes::Him; }
    bool removeWhenFarAway() { return false; }

    bool hurt(Entity* source, int) { if (source) disturbed = true; return false; }
    void die(Entity*) {}
    void outOfWorld() { remove(); }

    // 跳过 Monster::tick，和平难度下也不会被清除
    void tick() { onFire = 0; Mob::tick(); health = getMaxHealth(); }

    void aiStep() {
        super::aiStep();
        Player* p = level->getNearestPlayer(this, 96);
        if (p) {   // 一直盯着最近的玩家
            yRot = (float)(Mth::atan2((float)(p->z - z), (float)(p->x - x)) * 180 / Mth::PI) - 90;
            yBodyRot = yRot;
        }
    }
protected:
    bool useNewAi() { return true; }
};

#endif
