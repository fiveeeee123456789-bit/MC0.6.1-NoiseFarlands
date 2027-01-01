#ifndef NET_MINECRAFT_WORLD_ENTITY_MONSTER__Him_H__
#define NET_MINECRAFT_WORLD_ENTITY_MONSTER__Him_H__

#include <string>
#include "Monster.h"
#include "../EntityTypes.h"
#include "../EntityRendererId.h"
#include "../ai/goal/GoalSelector.h"
#include "../ai/control/JumpControl.h"
#include "../ai/control/MoveControl.h"
#include "../ai/goal/RandomStrollGoal.h"
#include "../ai/goal/MeleeAttackGoal.h"
#include "../ai/goal/target/HurtByTargetGoal.h"
#include "../player/Player.h"
#include "../../item/Item.h"
#include "../../level/Level.h"
#include "../../../util/Mth.h"

// Him：白眼史蒂夫。平时游荡、盯着你看；被打了才还手。不会晒伤，不会因走远而消失。
class Him : public Monster
{
    typedef Monster super;
public:
    Him(Level* level) : super(level) {
        entityRendererId = ER_HIM_RENDERER;
        textureName = "mob/him.png";
        runSpeed = 0.5f;
        attackDamage = 6;

        targetSelector = new GoalSelector();
        targetSelector->addGoal(1, new HurtByTargetGoal(this, false));

        goalSelector = new GoalSelector();
        goalSelector->addGoal(2, new MeleeAttackGoal(this, runSpeed, false, 0));
        goalSelector->addGoal(7, new RandomStrollGoal(this, runSpeed));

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
    // 掉落末影珍珠
    int getDeathLoot() { return Item::enderPearl->id; }
    int getEntityTypeId() const { return MobTypes::Him; }
    bool removeWhenFarAway() { return false; }

    void aiStep() {
        super::aiStep();
        // 没有目标且站着时，一直盯着最近的玩家
        Player* p = level->getNearestPlayer(this, 32);
        if (p && !getTarget() && xd * xd + zd * zd < 0.001f) {
            yRot = (float)(Mth::atan2((float)(p->z - z), (float)(p->x - x)) * 180 / Mth::PI) - 90;
            yBodyRot = yRot;
        }
    }
protected:
    bool useNewAi() { return true; }
};

#endif
