#pragma once

// Standard library
#include <string>

// Third-party libraries
#include <flecs.h>




namespace ECS
{
    
    

    // Display label, independent of Flecs' built-in entity name.
    // Duplicate labels are allowed. Runtime references use entity IDs.
    struct Name
    {
        std::string value;
    };
    
    
/*  NOTE: Not relevant until model fix step, might also be removed 
    // Identifies which scene root this entity belongs to.
    // Used to select entities for gameplay and drawing.
    struct SpatialParent
    {
        flecs::entity entity;
    };
*/
    
    
    // Identifies which scene root this entity belongs to.
    // Used to select entities for gameplay and drawing.
    struct SceneMember
    {
        flecs::entity_t sceneRoot = 0;
    };
    
    
    struct Health
    {
        // Returns false (and changes nothing) if maxHealth < 0.
        // Lowering max also lowers current health if it was above the new max.
        // if max health is set to 0, the IsAlive() check will show this entity as dead. 
        [[nodiscard]] bool SetMaxHealth(int maxHealth);
        [[nodiscard]] bool SetMaxHealth(double maxHealth);       
        
        int GetMaxHealth() const;
        
        // Sets current health, clamped to [0, max]. 
        void SetCurrentHealth(int currentHealth);
        void SetCurrentHealth(double currentHealth);    
  
        int GetCurrentHealth() const;
        
        // Subtracts `amount` from current health, stopping at 0.
        // Returns the over-damage: the part of `amount` that was NOT applied
        // because health hit zero. Returns 0 if health survived or amount <= 0.
        // The return value can be ignored.
        //   e.g. health 10, TakeDamage(15) -> health 0, returns 5
        int TakeDamage(int amount);
        
        // Adds `amount` to current health, stopping at max health.
        // Returns the over-heal: the part of `amount` that did NOT fit under
        // the maximum. Returns 0 if it all fit or amount <= 0.
        // The return value can be ignored.
        //   e.g. health 90/100, Heal(25) -> health 100, returns 15
        int Heal(int amount);
        
        bool IsAlive() const;
        
        
    private:
        int maximum_ = 100;
        int current_ = 100;        
    };
    
    // Immediate operations on existing Health data. A system is useful for
    // batches or scheduled damage, but a single hit can be applied directly.
    // Return false for a missing entity/component. The output is the amount
    // that did not fit, as defined by Health's value methods.
    bool ApplyDamage(flecs::entity entity, int amount, int& overDamage);
    bool ApplyDamage(flecs::entity entity, int amount);
    bool ApplyHealing(flecs::entity entity, int amount, int& overHealing); 
    bool ApplyHealing(flecs::entity entity, int amount); 
        
    
}


