#include "Components.h"

// Project headers
#include "ComponentOps.h"

// Standard Library
#include <algorithm>
#include <cmath>
#include <limits>


namespace ECS
{
    

    bool Health::SetMaxHealth(int maxHealth)
    {
        if (maxHealth < 0)
        {
            return false;
        }
            
        maximum_ = maxHealth; 
        current_ = std::min(current_, maximum_);
        return true;
    }

    bool Health::SetMaxHealth(double maxHealth)
    {
        constexpr double kIntMax = static_cast<double>(std::numeric_limits<int>::max());

        if (!std::isfinite(maxHealth) || maxHealth < 0.0 || maxHealth > kIntMax)
        {
            return false;
        }

        return SetMaxHealth(static_cast<int>(std::round(maxHealth)));
    }

    int Health::GetMaxHealth() const
    {
        return maximum_; 
    }

    void Health::SetCurrentHealth(int currentHealth)
    {
        current_ = std::clamp(currentHealth, 0, maximum_);
    }

    void Health::SetCurrentHealth(double currentHealth)
    {
        if (std::isnan(currentHealth))
        {
            return;   // reject: no sensible value to clamp to
        }

        // Clamp in the double domain first, so the cast to int is always safe.
        // This also handles +/-infinity: +inf becomes max, -inf becomes 0.
        const double clamped = std::clamp(currentHealth, 0.0, static_cast<double>(maximum_));
        SetCurrentHealth(static_cast<int>(std::round(clamped)));
    }

    int Health::GetCurrentHealth() const
    {
        return current_;
    }

    int Health::TakeDamage(int amount)
    {
        if (amount <= 0)
        {
            return 0;
        }

        // Damage that actually lands: can't remove more than we have.
        const int applied = std::min(amount, current_);
        current_ -= applied;

        // Whatever didn't land is the over-damage.
        return amount - applied;
    }

    int Health::Heal(int amount)
    {
        if (amount <= 0)
        {
            return 0;
        }
        
        // Healing that actually fits: limited by the room left under max.
        const int applied = std::min(amount, maximum_ - current_);
        current_ += applied;

        // Whatever didn't fit is the over-heal.
        return amount - applied;
    }

    bool Health::IsAlive() const
    {
        return current_ > 0;
    }

    
    
    bool ApplyDamage(flecs::entity entity, int amount, int& overDamage)
    {
        if (amount <= 0)
        {
            overDamage = 0;
            return entity.is_alive() && entity.has<Health>();
        }

        return EditExisting<Health>(entity, [&](Health& health)
        {
            overDamage = health.TakeDamage(amount);
        });
    }

    bool ApplyDamage(flecs::entity entity, int amount)
    {
        int ignoredOverDamage = 0;
        return ApplyDamage(entity, amount, ignoredOverDamage);
    }

    bool ApplyHealing(flecs::entity entity, int amount, int& overHealing)
    {
        if (amount <= 0)
        {
            overHealing = 0;
            return entity.is_alive() && entity.has<Health>();
        }

        return EditExisting<Health>(entity, [&](Health& health)
        {
            overHealing = health.Heal(amount);
        });
    }

    bool ApplyHealing(flecs::entity entity, int amount)
    {
        int ignoredOverHealing = 0;
        return ApplyHealing(entity, amount, ignoredOverHealing);
    }
    
    
}



