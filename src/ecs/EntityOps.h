#pragma once


// Third-party libraries
#include <flecs.h>



// Compares the underlying Flecs worlds.
// A Flecs stage is resolved to the world it belongs to.
bool SameWorld(flecs::entity first, flecs::entity second); 

