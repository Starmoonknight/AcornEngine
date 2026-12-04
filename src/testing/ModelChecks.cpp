#include "testing/Demo.h"

// project headers
#include "AcornData.h"
#include "scene/Scene.h"
#include "graphics/AssetAccess.h"

// Standard libraries 
#include <iostream>
#include <optional>
#include <string>
#include <vector>


namespace Demo
{
    
    
    bool RunModelChecks(Scene& applicationScene)
    {
        bool passed = true;

        // lambda: print one result and retain any failure.
        const auto check = [&](bool condition, const char* description)
        {
            std::cout
                << "[Model check] "
                << (condition ? "PASS: " : "FAIL: ")
                << description << '\n';

            if (!condition)
                passed = false;
        };
        
        
        // This scene owns only the entities created by this check.
        // It borrows the same application-level asset services.
        Scene testScene(
            applicationScene.modelCache,
            applicationScene.world,
            applicationScene.flatModels,
            applicationScene.fallbackMaterial);
        
        
        AcornData::SceneObjectDescription description;
        description.name = "Model check";
        description.source.filePath = "models/cube/cube.obj";
        description.source.importSettings.importer =
            Assets::EModelImporter::Assimp;

        auto first = testScene.AddObject(description);
        auto second = testScene.AddObject(description);
        
        if (!first || !second)
        {
            check(false, "Create two test placements");
            return false;
        }
        
        
        // Copy these component values, do not retain borrowed component
        // references across later entity deletion. 
        const ECS::Mesh firstMesh = first.get<ECS::Mesh>();
        const ECS::Mesh secondMesh = second.get<ECS::Mesh>();

        const auto assetId = firstMesh.model.asset;

        check(
            assetId.value == secondMesh.model.asset.value,
            "Two placements share one model asset");
        
        check(
           firstMesh.model.wholeMaterialOverride.value !=
               secondMesh.model.wholeMaterialOverride.value,
           "Placements have separate private materials");

        const auto* sharedAsset =
            Assets::Find<AcornData::ModelAsset>(
                testScene.world, assetId.value);
        
        if (sharedAsset == nullptr || sharedAsset->geometry == nullptr)
        {
            check(false, "Resolve the shared model asset");
            return false;
        }
        
        const auto* geometry = sharedAsset->geometry;

        check(
            geometry == testScene.modelCache.GetOrLoad(description.source),
            "Repeated model loading reuses cached geometry");
        
        // Copy the definition before changing the test hierarchy.
        // This copies CPU-side definition data, not GPU geometry.
        AcornData::ModelAsset hierarchy = *sharedAsset;
        
        hierarchy.assetTransform = {};
        hierarchy.assetTransform.position = glm::vec3(1, 0, 0);

        hierarchy.nodes.clear();

        AcornData::ModelNode root;
        root.name = "Root";
        root.localTransform.position = glm::vec3(0, 2, 0);
        root.localTransform.rotationDegrees = glm::vec3(0, 0, 90);
        hierarchy.nodes.push_back(root);

        AcornData::ModelNode child;
        child.name = "Child";
        child.parentIndex = 0;
        child.localTransform.position = glm::vec3(3, 0, 0);
        child.parts.push_back({0, 0});
        hierarchy.nodes.push_back(child);

        AcornData::ModelNode grandchild;
        grandchild.name = "Grandchild";
        grandchild.parentIndex = 1;
        grandchild.localTransform.position = glm::vec3(2, 0, 0);
        hierarchy.nodes.push_back(grandchild);

        
        std::string error;

        if (!hierarchy.Validate(error))
        {
            check(false, "Validate the test hierarchy");
            std::cerr << error << '\n';
            return false;
        }
        
        AcornData::EulerTransform placement;
        placement.position = glm::vec3(10, 0, 0);

        const glm::mat4 instanceWorld =
            AcornMath::BuildModelMatrix(placement);

        std::vector<glm::mat4> originalMatrices;

        hierarchy.BuildNodeMatrices(
            instanceWorld, {}, originalMatrices);
        
        
        // The fourth matrix column contains the transformed origin.
        check(
            glm::distance(
                glm::vec3(originalMatrices[1][3]),
                glm::vec3(11, 5, 0)) < 0.001f,
            "Child inherits parent translation and rotation");

        check(
            glm::distance(
                glm::vec3(originalMatrices[2][3]),
                glm::vec3(11, 7, 0)) < 0.001f,
            "Grandchild inherits the complete ancestor chain");

        std::vector<std::optional<AcornData::EulerTransform>> overrides(
            hierarchy.nodes.size());

        AcornData::EulerTransform replacement;
        replacement.position = glm::vec3(5, 0, 0);
        overrides[1] = replacement;

        std::vector<glm::mat4> overriddenMatrices;

        hierarchy.BuildNodeMatrices(
            instanceWorld, overrides, overriddenMatrices);

        check(
            glm::distance(
                glm::vec3(overriddenMatrices[2][3]),
                glm::vec3(11, 9, 0)) < 0.001f,
            "An overridden child transform also moves its descendants");

        std::vector<glm::mat4> unchangedMatrices;

        hierarchy.BuildNodeMatrices(
            instanceWorld, {}, unchangedMatrices);

        check(
            glm::distance(
                glm::vec3(unchangedMatrices[2][3]),
                glm::vec3(11, 7, 0)) < 0.001f,
            "Instance overrides leave the asset defaults unchanged");
        
        
        // Remember identities before clearing their owner.
        const auto rootId = testScene.ownedSceneRoot;
        const auto firstMaterial =
            firstMesh.model.wholeMaterialOverride.value;
        const auto secondMaterial =
            secondMesh.model.wholeMaterialOverride.value;

        testScene.Clear();
        
        check(
            !first.is_alive() &&
            !second.is_alive() &&
            !testScene.world.entity(rootId).is_alive(),
            "Scene cleanup deletes its root and placed entities");

        check(
            !testScene.world.entity(firstMaterial).is_alive() &&
            !testScene.world.entity(secondMaterial).is_alive(),
            "Scene cleanup deletes its private materials");
        
        check(
            Assets::Find<AcornData::ModelAsset>(
                testScene.world, assetId.value) != nullptr,
            "Shared model asset survives scene cleanup");

        check(
            testScene.modelCache.GetOrLoad(description.source) == geometry,
            "Cached geometry survives scene cleanup");

        return passed; 
    }

    
    
    
    
    void AnimateNodeSeparation(Scene& scene, float timeSeconds)
    {
        if (scene.ownedSceneRoot == 0)
            return;

        // Diagnostic state only: avoid printing the count every frame.
        static flecs::entity_t lastReportedEntity = 0;

        constexpr float cycleSeconds = 6.0f;
        constexpr float twoPi = 6.28318530718f;
        constexpr float maximumDistance = 4.0f;

        // Smoothly changes from assembled to separated and back.
        const float phase =
            std::fmod(timeSeconds, cycleSeconds) / cycleSeconds;

        const float amount =
            0.5f * (1.0f - std::cos(twoPi * phase));
        
        
        
        // C++ lambda passed to Flecs.
        // Flecs supplies the entity and matching component references.
        scene.world.each(
            [&](flecs::entity entity,
                const ECS::SceneMember& membership,
                const ECS::Name& name,
                ECS::Mesh& mesh)
            {
                if (membership.sceneRoot != scene.ownedSceneRoot ||
                    name.value != "Node separation test")
                {
                    return;
                }
                
                auto& model = mesh.model;

                const auto* asset = Assets::Find<AcornData::ModelAsset>(
                    scene.world, model.asset.value);

                if (asset == nullptr || asset->nodes.empty())
                {
                    return;
                }
                
                // MakeFlatModelAsset creates one root, then one node per mesh.
                const std::size_t pieceCount = asset->nodes.size() - 1;
                
                if (lastReportedEntity != entity.id())
                {
                    lastReportedEntity = entity.id();

                    std::cout
                        << "[Node test] Car contains "
                        << pieceCount
                        << " generated mesh nodes.\n";

                    if (pieceCount < 2)
                    {
                        std::cout
                            << "[Node test] Not enough separate meshes "
                            << "for this demonstration.\n";
                    }
                }
                
                if (pieceCount < 2)
                {
                    return;
                }
                
                // This temporary test is specifically for the flat hierarchy.
                for (std::size_t i = 1; i < asset->nodes.size(); ++i)
                {
                    const auto& parent = asset->nodes[i].parentIndex;

                    if (!parent.has_value() || *parent != 0)
                    {
                        return;
                    }
                }
                
                model.nodeOverrides.resize(asset->nodes.size());

                // Leave the root unchanged. Moving it would move every piece.
                model.nodeOverrides[0].reset();

                for (std::size_t i = 1; i < asset->nodes.size(); ++i)
                {
                    const float angle =
                        twoPi * static_cast<float>(i - 1)
                        / static_cast<float>(pieceCount);

                    // Spread pieces around a circle and lift them slightly.
                    const glm::vec3 direction{
                        std::cos(angle),
                        0.5f,
                        std::sin(angle)
                    };

                    // Always start from the asset default, not last frame's pose.
                    AcornData::EulerTransform local =
                        asset->nodes[i].localTransform;

                    local.position +=
                        direction * maximumDistance * amount;

                    model.nodeOverrides[i] = local;
                } 
            });   
        
    }
    
    
    
}
