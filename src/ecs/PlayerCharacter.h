#pragma once

// Project headers
#include "CameraComponents.h"
#include "input/InputContext.h"
#include "SpringArm.h"
#include "Transform.h"

// Standard libraries 
#include <cstddef>
#include <optional>

// Third-party libraries
#include <flecs.h>
#include <glm/glm.hpp>



namespace Input
{
    struct PlayerInput;
}



namespace ECS
{
    
    // Flecs entity containing PlayerCharacter.
    // Zero means no PlayerCharacter is assigned.
    struct PlayerCharacterId { flecs::entity_t value = 0; };

    
    // Authored movement and first-person camera configuration.
    struct Player
    {
        float moveSpeed = 8.0f;
        float lookSpeed = 90.0f; // Degrees per second.

        // Local offset from the player's origin to the eyes.
        // The visual model's scale does not affect this offset.
        glm::vec3 eyeOffset{0.0f, 0.75f, 0.0f};
        LookControlSettings lookControls{};
    };

    // Session state. Body orientation is stored only in the player's Transform.
    struct  PlayerRuntime
    {
        // Whether this player currently participates in gameplay.
        bool active = true;
        float viewPitchDegrees = 0.0f;
    };

    
    // One frame's controller output. The movement system consumes and clears it,
    // so a missed input submission cannot keep a player moving indefinitely.
    struct PlayerFrameInput
    {
        glm::vec3 movement{0.0f}; // right, up, forward
        glm::vec2 look{0.0f};     // right, up; held-key axes
    };
    
    
    // Runtime connection to the application's input array, not scene data.
    struct PlayerInputSlot { std::size_t value = 0; };

    struct PlayerArm {}; // (PlayerArm, arm) on the player; not spatial parenting. A Tag type. 
    

    // Non-owning convenience handle. The world owns the player and its parts.
    class PlayerCharacter
    {
    public:
        explicit PlayerCharacter(flecs::entity entity) : entity_(entity) {}
        
        static std::optional<PlayerCharacter> Create(
            flecs::world& world, const Transform& initialBodyPose, 
            const Player& settings = {});
        
        flecs::entity Entity() const { return entity_; }
        PlayerCharacterId EntityId() const { return {entity_.id()}; }
        flecs::entity ArmEntity() const;        // Access point to the players SpringArm
        flecs::entity CameraEntity() const;     // Access point to the players Camera 

        // Call outside world.progress(). No input device is read here.
        // Submit current input once per frame; omitted frames act as no input.
        [[nodiscard]] bool SubmitInput(const Input::PlayerInput& input);
        [[nodiscard]] bool SetInputSlot(std::size_t slot);
        [[nodiscard]] bool SetActive(bool active);
        [[nodiscard]] bool SetSettings(const Player& settings);
                
    private:
        flecs::entity entity_;
    };
    

    
    // Runs during OnUpdate, before the PostUpdate spring-arm system.
    // Call once per world, before progressing that world.
    void RegisterPlayerSystem(flecs::world& world);


}





/*   OLD EXAMPLE - remove in cleanup 
    

class PlayerOperations
    {
    public:
        explicit PlayerOperations(flecs::world& world)
            : world_(world), 
              players_(world.query_builder<PlayerCharacter,
                      const Input::PlayerInput>()
                      .cached()
                      .build())
              //players_(world.query<ECS::Transform, const ECS::Player>())
        {
        }
        
        void Run(float deltaSeconds)
        {
            world_.defer_begin();

            players_.each(
                [deltaSeconds](
                    PlayerCharacter& player,
                    const Input::PlayerInput& input)
                {
                    player.Update(input, deltaSeconds);
                });

            world_.defer_end();
        }
        
        
        void ResetPositions()
        {
            players_.each(
                [](ECS::Transform& position, const ECS::Player& player)
                {
                    position.position.x = 0.0f;
                    position.position.y = 0.0f;
                });
        }
        
        
private:
flecs::world& world_;
        
flecs::query<PlayerCharacter, const Input::PlayerInput> players_;
        
        
//flecs::query<PlayerCharacter, const Rendering::CameraData> cameras_;
        
//flecs::query<ECS::Transform, const ECS::Player> players_;
    };


*/