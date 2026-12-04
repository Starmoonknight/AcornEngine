#pragma once

// Standard libraries
#include <functional>
#include <utility>

// Third-party libraries
#include <flecs.h>




namespace ECS
{
    
    
    // Edit an existing component. Creation is a separate, deliberate operation.
    // The callback must not retain the reference, throw, or make structural ECS
    // changes. Validate user input before calling this function.
    // A successful callback is followed by Flecs' OnSet/change notification.
    template<typename T, typename Edit>
    [[nodiscard]] bool EditExisting(flecs::entity entity, Edit&& edit)
    {
        if (!entity.is_alive() || !entity.has<T>())
            return false;

        T& component = entity.get_mut<T>();
        std::invoke(std::forward<Edit>(edit), component);
        entity.modified<T>();
        return true;
    }
    
    
}
