#include "Transform.h"

// Standard library 
#include <cassert>  
#include <cmath>


namespace ECS
{
    
    
    Transform::Transform(const AcornData::EulerTransform& values)
    {
        Set(values); 
    }

    Transform::Transform(const glm::vec3 position)
    {
        SetPosition(position);
    }
    
    Transform Transform::FromEuler(
        const glm::vec3& position, 
        const glm::vec3& rotationDegrees, 
        const glm::vec3& scale)
    {
        return Transform{AcornData::EulerTransform{position, rotationDegrees, scale}};
    }
    
    Transform Transform::FromOrientation(
        const glm::vec3& position, 
        const glm::quat& orientation,
        const glm::vec3& scale)
    {
        Transform result;
        result.position_ = position;
        result.SetOrientation(orientation);
        result.scale_ = scale;
        return result;
    }
    

    AcornData::EulerTransform Transform::ToEulerTransform() const
    {
        AcornData::EulerTransform values{};

        values.position = position_;
        values.rotationDegrees =
            AcornMath::GetRotationXYZDegrees(orientation_);
        values.scale = scale_;

        return values;
    }
    
    const glm::vec3& Transform::GetPosition() const
    {
        return position_;
    }
    
    const glm::vec3& Transform::GetScale() const
    {
        return scale_;
    }

    glm::vec3 Transform::GetRotationDegrees() const
    {
        return AcornMath::GetRotationXYZDegrees(orientation_);
    }

    const glm::quat& Transform::GetOrientation() const
    {
        return orientation_;
    }

    glm::vec3 Transform::GetForward() const
    {
        return AcornMath::GetForwardDirection(orientation_);
    }

    glm::vec3 Transform::GetRight() const
    {
        return AcornMath::GetRightDirection(orientation_);
    }

    glm::vec3 Transform::GetUp() const
    {
        return AcornMath::GetUpDirection(orientation_); 
    }

    glm::mat4 Transform::ToLocalMatrix() const
    {
        return AcornMath::BuildModelMatrix(position_, scale_, orientation_);
    }


    void Transform::Set(const AcornData::EulerTransform& values)
    {
        position_ = values.position;
        scale_ = values.scale;

        orientation_ =
            AcornMath::MakeOrientationXYZ(values.rotationDegrees);
    }
    

    void Transform::SetPosition(const glm::vec3& newPosition)
    {
        position_ = newPosition;
    }

    void Transform::TranslateLocal(const glm::vec3& displacement)
    {
        AcornMath::TranslateLocal(position_, orientation_, displacement);
    }

    void Transform::TranslateLocalX(float distance)
    {
        TranslateLocal(glm::vec3{distance, 0.0f, 0.0f});
    }

    void Transform::TranslateLocalY(float distance)
    {
        TranslateLocal(glm::vec3{0.0f, distance, 0.0f});
    }

    void Transform::TranslateLocalZ(float distance)
    {
        TranslateLocal(glm::vec3{0.0f, 0.0f, distance});
    }

    void Transform::TranslateParent(const glm::vec3& displacement)
    {
        position_ += displacement;
    }


    void Transform::SetRotationDegrees(const glm::vec3& degrees)
    {
        orientation_ = AcornMath::MakeOrientationXYZ(degrees);
    }

    void Transform::SetOrientation(const glm::quat& orientation)
    {
        orientation_ = AcornMath::Normalized(orientation);
    }
    
    void Transform::RotateLocalDegrees(const glm::vec3& changeDegrees)
    {
        AcornMath::RotateLocal(orientation_, changeDegrees);
    }

    void Transform::RotateLocalX(float angleDegrees)
    {
        RotateLocalDegrees(glm::vec3{angleDegrees, 0.0f, 0.0f});
    }

    void Transform::RotateLocalY(float angleDegrees)
    {
        RotateLocalDegrees(glm::vec3{0.0f, angleDegrees, 0.0f});
    }

    void Transform::RotateLocalZ(float angleDegrees)
    {
        RotateLocalDegrees(glm::vec3{0.0f, 0.0f, angleDegrees});
    }


    void Transform::SetScale(const glm::vec3& newScale)
    {
        scale_ = newScale;
    }

    void Transform::ScaleBy(const glm::vec3& factors)
    {
        AcornMath::ScaleBy(scale_, factors);
    }

    void Transform::ScaleLocalX(float factor)
    {
        ScaleBy(glm::vec3{factor, 1.0f, 1.0f});
    }

    void Transform::ScaleLocalY(float factor)
    {
        ScaleBy(glm::vec3{1.0f, factor, 1.0f});
    }

    void Transform::ScaleLocalZ(float factor)
    {
        ScaleBy(glm::vec3{1.0f, 1.0f, factor});
    }

    
    
}




namespace Spatial
{
    
    
    void TranslateWorld(ECS::Transform& child, const glm::mat4& parentWorld, const glm::vec3& worldDisplacement)
    {
        const float determinant = glm::determinant(parentWorld);
        assert(std::isfinite(determinant) && determinant != 0.0f);
        
        const glm::mat4 worldToParent =
            glm::inverse(parentWorld);

        const glm::vec3 parentDisplacement = glm::vec3(
            worldToParent * glm::vec4(worldDisplacement, 0.0f));

        child.TranslateParent(parentDisplacement);
    }

    void RotateWorldDegrees(ECS::Transform& child, const glm::quat& parentWorldOrientation,
                                     const glm::vec3& changeDegrees)
    {
        const glm::quat worldTurn =
            AcornMath::MakeOrientationXYZ(changeDegrees);

        const glm::quat parentTurn =
            glm::conjugate(parentWorldOrientation)        // cheeper than glm::inverse(parentWorldOrientation)  ? 
            * worldTurn
            * parentWorldOrientation;

        child.SetOrientation(
            parentTurn * child.GetOrientation());
    }
    
    
}
