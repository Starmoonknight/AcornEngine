#include "EntityOps.h"




bool SameWorld(flecs::entity first, flecs::entity second)
{
    const ecs_world_t* firstWorld = first.world().c_ptr();
    const ecs_world_t* secondWorld = second.world().c_ptr();

    if (firstWorld == nullptr || secondWorld == nullptr)
        return false;

    return ecs_get_world(firstWorld) == ecs_get_world(secondWorld);
}
