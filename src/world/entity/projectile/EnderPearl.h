#ifndef NET_MINECRAFT_WORLD_ENTITY_PROJECTILE__EnderPearl_H__
#define NET_MINECRAFT_WORLD_ENTITY_PROJECTILE__EnderPearl_H__

#include "Throwable.h"
#include "../Mob.h"
#include "../EntityTypes.h"
#include "../../level/Level.h"
#include "../../phys/HitResult.h"

// 末影珍珠：落地时把投掷者传送过去，并造成 5 点伤害
class EnderPearl : public Throwable {
    typedef Throwable super;
public:
    EnderPearl(Level* level) : super(level) { entityRendererId = ER_ENDERPEARL_RENDERER; }
    EnderPearl(Level* level, Mob* mob) : super(level, mob) { entityRendererId = ER_ENDERPEARL_RENDERER; }
    int getEntityTypeId() const { return EntityTypes::IdEnderPearl; }

    void onHit(const HitResult&) {
        if (level->isClientSide) return;
        Entity* owner = level->getEntity(ownerId);
        if (owner && !owner->removed) {
            owner->setPos(x, y + owner->heightOffset + 0.05, z);
            for (int i = 0; i < 3 && !level->getCubes(owner, owner->bb).empty(); ++i)
                owner->setPos(x, y + owner->heightOffset + 1.05 + i, z);
            owner->fallDistance = 0;
            owner->hurt(NULL, 5);
        }
        remove();
    }
};

#endif
