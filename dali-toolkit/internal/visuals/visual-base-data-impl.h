#ifndef DALI_TOOLKIT_INTERNAL_VISUAL_BASE_DATA_IMPL_H
#define DALI_TOOLKIT_INTERNAL_VISUAL_BASE_DATA_IMPL_H

/*
 * Copyright (c) 2026 Samsung Electronics Co., Ltd.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *
 */

// EXTERNAL INCLUDES
#include <dali/integration-api/rendering/visual-renderer.h>
#include <dali/public-api/animation/constraint.h>
#include <dali/public-api/math/vector2.h>

#include <memory> ///< for std::unique_ptr
#include <unordered_set>

// INTERNAL INCLUDES
#include <dali-toolkit/devel-api/visuals/visual-properties-devel.h>
#include <dali-toolkit/internal/controls/control/control-decoration-data.h>
#include <dali-toolkit/internal/visuals/visual-base-impl.h>
#include <dali-toolkit/internal/visuals/visual-constraint-observer.h>
#include <dali-toolkit/internal/visuals/visual-event-observer.h>
#include <dali-toolkit/public-api/align-enumerations.h>
#include <dali-toolkit/public-api/visuals/visual-properties.h>

namespace DALI_NAMESPACE
{
namespace Toolkit
{
namespace Internal
{
namespace Visual
{
struct Base::Impl
{
  /**
   * Constructor
   * @param [in] fittingMode that the derived class prefers
   * @param [in] type The type of the this visual
   * @param [in] decorationCapabilities The bitwise OR of the DecorationCapability values the visual supports
   */
  Impl(FittingMode fittingMode, Toolkit::Visual::Type type, DecorationCapabilities decorationCapabilities);

  /**
   * Destructor
   */
  ~Impl();

  /**
   * Whether the visual declared the corner radius / squareness decoration.
   */
  bool IsCornerRadiusSupported() const
  {
    return mDecorationCapabilities & DECORATION_CORNER_RADIUS;
  }

  /**
   * Whether the visual declared the borderline decoration.
   */
  bool IsBorderlineSupported() const
  {
    return mDecorationCapabilities & DECORATION_BORDERLINE;
  }

  enum Flags
  {
    IS_ON_SCENE                     = 1,
    IS_PREMULTIPLIED_ALPHA          = 1 << 2,
    IS_SYNCHRONOUS_RESOURCE_LOADING = 1 << 3,
    IS_SETTING_ON_SCENE             = 1 << 4,
    IS_OFF_SCENE_REQUESTED          = 1 << 5,
  };

  struct CustomShader
  {
    CustomShader(const Property::Map& map);
    void          SetPropertyMap(const Property::Map& map);
    Property::Map CreatePropertyMap() const;

    std::string               mVertexShader;
    std::string               mFragmentShader;
    Dali::ImageDimensions     mGridSize;
    Dali::Shader::Hint::Value mHints; //(bitfield) values from enum Shader::Hint
    int32_t                   mRenderPassTag;
    std::string               mName;
  };

  struct Transform
  {
    /**
     * Default constructor ensures the visual fills the control
     */
    Transform();

    /**
     * Use the property map to set zero or more of the transform
     * attributes, and sets the remaining attributes to their default
     * values.
     */
    void SetPropertyMap(const Property::Map& map);

    /**
     * Add the transform attributes to the map (using integer keys)
     */
    void GetPropertyMap(Property::Map& map) const;

    /**
     * Update zero or more attributes from the property map.
     */
    void UpdatePropertyMap(const Property::Map& map);

    /**
     * Set the uniform properties onto the renderer
     */
    void SetUniforms(VisualRenderer renderer, Toolkit::Direction::Type direction);

    /**
     * Convert the control size and the transform attributes into the actual
     * size of the visual.
     */
    Vector2 GetVisualSize(const Vector2& controlSize);

    /**
     * Get property maps for the default transform.
     */
    static const Property::Map& GetDefaultTransformMap();

    Vector2              mOffset;
    Vector2              mSize;
    Vector2              mExtraSize;
    Vector4              mOffsetSizeMode;
    Toolkit::Align::Type mOrigin;
    Toolkit::Align::Type mPivot;
  };

  struct ConstraintFeature
  {
  public:
    // Constructor & Destructor
    ConstraintFeature(const ConstraintObserver* observer, Dali::Constraint constraint, std::unordered_set<Property::Index> properties)
    : mConstraint(constraint),
      mRelativeProperties(std::move(properties))
    {
      if(mConstraint && observer)
      {
        UpdateApplyRate(observer);
      }
    }

    ~ConstraintFeature()
    {
      if(mConstraint)
      {
        mConstraint.Remove();
      }
    }

    ConstraintFeature(ConstraintFeature&& rhs) noexcept
    : mConstraint(std::move(rhs.mConstraint)),
      mRelativeProperties(std::move(rhs.mRelativeProperties))
    {
    }

    ConstraintFeature& operator=(ConstraintFeature&& rhs) noexcept
    {
      if(this != &rhs)
      {
        if(mConstraint)
        {
          mConstraint.Remove();
        }
        mConstraint         = std::move(rhs.mConstraint);
        mRelativeProperties = std::move(rhs.mRelativeProperties);
      }
      return *this;
    }

  private:
    // Do not allow to copy the struct
    ConstraintFeature(const ConstraintFeature&)            = delete;
    ConstraintFeature& operator=(const ConstraintFeature&) = delete;

  public:
    void UpdateApplyRateByIndex(const ConstraintObserver* observer, Property::Index updatedProperty)
    {
      if(mRelativeProperties.find(updatedProperty) != mRelativeProperties.end())
      {
        UpdateApplyRate(observer);
      }
    }

    void UpdateApplyRate(const ConstraintObserver* observer)
    {
      if(observer->IsAnyPropertyAnimate(mRelativeProperties))
      {
        mConstraint.SetApplyRate(Constraint::APPLY_ALWAYS);
      }
      else
      {
        mConstraint.SetApplyRate(Constraint::APPLY_ONCE);
      }
    }

  public:
    Dali::Constraint                    mConstraint;
    std::unordered_set<Property::Index> mRelativeProperties; ///< The list of observer's property which we should check apply always, or notify just once.
  };

  struct ConstraintFeatureList
  {
    void SetObserver(const ConstraintObserver& observer)
    {
      mConstraintObserver = &observer;
      UpdateAllApplyRate();
    }

    void ResetObserver(const ConstraintObserver& observer)
    {
      mFeatures.clear();
      mConstraintObserver = nullptr;
    }

    void AddFeature(Dali::Constraint constraint, std::unordered_set<Property::Index> properties)
    {
      if(constraint)
      {
        mFeatures.emplace_back(mConstraintObserver, constraint, std::move(properties));
      }
    }

    void RemoveFeature(Dali::Constraint constraint)
    {
      for(auto iter = mFeatures.begin(); iter != mFeatures.end();)
      {
        if((*iter).mConstraint == constraint)
        {
          iter = mFeatures.erase(iter);
        }
        else
        {
          ++iter;
        }
      }
    }

    void RemoveFeature(Property::Index index)
    {
      for(auto iter = mFeatures.begin(); iter != mFeatures.end();)
      {
        if((*iter).mRelativeProperties.find(index) != (*iter).mRelativeProperties.end())
        {
          iter = mFeatures.erase(iter);
        }
        else
        {
          ++iter;
        }
      }
    }

    void SceneDisconnected()
    {
      if(mConstraintObserver)
      {
        for(auto& feature : mFeatures)
        {
          // Make APPLY_ONCE forcibly.
          feature.mConstraint.SetApplyRate(Constraint::APPLY_ONCE);
        }
      }
    }

    void UpdateAllApplyRate()
    {
      if(mConstraintObserver)
      {
        for(auto& feature : mFeatures)
        {
          feature.UpdateApplyRate(mConstraintObserver);
        }
      }
    }

    void StartFeature(Property::Index index)
    {
      if(mConstraintObserver)
      {
        for(auto& feature : mFeatures)
        {
          if(feature.mRelativeProperties.find(index) != feature.mRelativeProperties.end())
          {
            feature.mConstraint.Apply();
          }
        }
      }
    }

    void StopFeature(Property::Index index)
    {
      if(mConstraintObserver)
      {
        for(auto& feature : mFeatures)
        {
          if(feature.mRelativeProperties.find(index) != feature.mRelativeProperties.end())
          {
            feature.mConstraint.Remove();
          }
        }
      }
    }

    void UpdateApplyRateByIndex(Property::Index updatedProperty)
    {
      if(mConstraintObserver)
      {
        for(auto& feature : mFeatures)
        {
          feature.UpdateApplyRateByIndex(mConstraintObserver, updatedProperty);
        }
      }
    }

    const ConstraintObserver*      mConstraintObserver{nullptr};
    bool                           mApplied{false};
    std::vector<ConstraintFeature> mFeatures;
  };

  /**
   * @brief Adds new Custom Shader for the visual.
   */
  void
  AddCustomShader(const Property::Map& shaderMap)
  {
    mCustomShaders.emplace_back(std::make_unique<CustomShader>(shaderMap));
  }

  /**
   * @brief Clears existed Custom Shaders
   */
  void ClearCustomShader()
  {
    mCustomShaders.clear();
  }

  /**
   * @brief Gets Custom Shader Count
   */
  uint32_t GetCustomShaderCount() const
  {
    return mCustomShaders.size();
  }

  /**
   * @brief Retrieves Custom Shadet at the index.
   */
  const Visual::Base::Impl::CustomShader* GetCustomShaderAt(uint32_t index) const
  {
    if(index < mCustomShaders.size())
    {
      return mCustomShaders[index].get();
    }
    return nullptr;
  }

  /**
   * @brief Creates and inserts PropertyMap of the Custom Shaders.
   * @param[in, out] map property map to insert custom shader properties.
   */
  void CreateCustomShaderPropertyMap(Property::Map& map)
  {
    if(mCustomShaders.empty())
    {
      return;
    }

    if(mCustomShaders.size() == 1)
    {
      map.Insert(Toolkit::Visual::Property::SHADER, mCustomShaders[0]->CreatePropertyMap());
    }
    else
    {
      Property::Array shaderArray;
      for(auto&& customShader : mCustomShaders)
      {
        shaderArray.PushBack(customShader->CreatePropertyMap());
      }
      map.Insert(Toolkit::Visual::Property::SHADER, shaderArray);
    }
  }

  /**
   * @brief Ensure to create and get the transform data for the visual.
   */
  Transform& GetOrCreateTransform()
  {
    if(DALI_UNLIKELY(!mTransform))
    {
      mTransform.reset(new Transform());
    }
    return *(mTransform.get());
  }

  /**
   * @brief Set the uniform properties onto the renderer.
   * And Register visual transform uniforms if neccessary.
   */
  void SetTransformUniforms(VisualRenderer renderer, Toolkit::Direction::Type direction)
  {
    if(!mTransformMapUsingDefault || direction != Toolkit::Direction::LEFT_TO_RIGHT)
    {
      GetOrCreateTransform().SetUniforms(renderer, direction);
    }
  }

  /**
   * Convert the control size and the transform attributes into the actual
   * size of the visual.
   */
  Vector2 GetTransformVisualSize(const Vector2& controlSize)
  {
    if(!mTransformMapUsingDefault && mTransform)
    {
      return mTransform->GetVisualSize(controlSize);
    }
    return controlSize;
  }

  /**
   * @brief Get decoration data value : borderline width
   *
   * Keep these API as inline function due to the performance.
   */
  float GetBorderlineWidth() const
  {
    return DecorationData::GetBorderlineWidth(mDecorationData);
  }

  /**
   * @brief Set decoration data value : borderline width
   *
   * Keep these API as inline function due to the performance.
   */
  void SetBorderlineWidth(float value)
  {
    DecorationData::SetBorderlineWidth(mDecorationData, value);
  }

  /**
   * @brief Get decoration data value : borderline color
   *
   * Keep these API as inline function due to the performance.
   */
  Vector4 GetBorderlineColor() const
  {
    return DecorationData::GetBorderlineColor(mDecorationData);
  }

  /**
   * @brief Set decoration data value : borderline color
   *
   * Keep these API as inline function due to the performance.
   */
  void SetBorderlineColor(Vector4 value)
  {
    DecorationData::SetBorderlineColor(mDecorationData, value);
  }

  /**
   * @brief Get decoration data value : borderline offset
   *
   * Keep these API as inline function due to the performance.
   */
  float GetBorderlineOffset() const
  {
    return DecorationData::GetBorderlineOffset(mDecorationData);
  }

  /**
   * @brief Set decoration data value : borderline offset
   *
   * Keep these API as inline function due to the performance.
   */
  void SetBorderlineOffset(float value)
  {
    DecorationData::SetBorderlineOffset(mDecorationData, value);
  }

  /**
   * @brief Get decoration data value : corner radius
   *
   * Keep these API as inline function due to the performance.
   */
  Vector4 GetCornerRadius() const
  {
    return DecorationData::GetCornerRadius(mDecorationData);
  }

  /**
   * @brief Set decoration data value : corner radius
   *
   * Keep these API as inline function due to the performance.
   */
  void SetCornerRadius(Vector4 value)
  {
    DecorationData::SetCornerRadius(mDecorationData, value);
  }

  /**
   * @brief Get decoration data value : corner radius policy
   *
   * Keep these API as inline function due to the performance.
   */
  int GetCornerRadiusPolicy() const
  {
    return DecorationData::GetCornerRadiusPolicy(mDecorationData);
  }

  /**
   * @brief Set decoration data value : corner radius policy
   *
   * Keep these API as inline function due to the performance.
   */
  void SetCornerRadiusPolicy(int value)
  {
    DecorationData::SetCornerRadiusPolicy(mDecorationData, value);
  }

  /**
   * @brief Get decoration data value : corner squareness
   *
   * Keep these API as inline function due to the performance.
   */
  Vector4 GetCornerSquareness() const
  {
    return DecorationData::GetCornerSquareness(mDecorationData);
  }

  /**
   * @brief Set decoration data value : corner squareness
   *
   * Keep these API as inline function due to the performance.
   */
  void SetCornerSquareness(Vector4 value)
  {
    DecorationData::SetCornerSquareness(mDecorationData, value);
  }

  VisualRenderer                             mRenderer;
  std::vector<std::unique_ptr<CustomShader>> mCustomShaders;
  EventObserver*                             mEventObserver; ///< Allows controls to observe when the visual has events to notify
  ConstraintFeatureList                      mConstraintFeatureList;
  std::string                                mName;
  std::unique_ptr<Transform>                 mTransform;
  Vector4                                    mMixColor;
  Size                                       mControlSize;
  DecorationData*                            mDecorationData;
  int                                        mDepthIndex;
  FittingMode                                mFittingMode; ///< How the contents should fit the view
  int                                        mFlags;
  Toolkit::Visual::ResourceStatus            mResourceStatus;
  const Toolkit::Visual::Type                mType;
  const DecorationCapabilities               mDecorationCapabilities;

  bool mAlwaysUsingBorderline : 1;         ///< Whether we need the borderline in shader always.
  bool mBorderlineUsesTexture : 1;         ///< Whether the borderline uses the visual texture.
  bool mAlwaysUsingCornerRadius : 1;       ///< Whether we need the corner radius in shader always.
  bool mAlwaysUsingCornerSquareness : 1;   ///< Whether we need the corner squareness in shader always.
  bool mIgnoreFittingMode : 1;             ///< Whether we need to ignore fitting mode.
  bool mPixelAreaSetByFittingMode : 1;     ///< Whether the pixel area is set for fitting mode.
  bool mTransformMapSetForFittingMode : 1; ///< Whether the transformMap is set for fitting mode.
  bool mTransformMapUsingDefault : 1;      ///< Whether we are using the default transformMap not. We'll be false after SetTransform called, or animated.
                                           ///< Note : If it change to false, never be true again.
  bool mTransformMapChanged : 1;           ///< Whether the transformMap is changed or not. We'll be false after SetTransform called.

  bool mOffscreenRenderingIgnoreCornerRadius : 1; ///< Whether we need to ignore the corner radius during offscreen rendering case.
};

} // namespace Visual

} // namespace Internal

} // namespace Toolkit

} //namespace DALI_NAMESPACE

#endif // DALI_TOOLKIT_INTERNAL_VISUAL_BASE_DATA_IMPL_H
