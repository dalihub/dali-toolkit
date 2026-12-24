#ifndef DALI_SCENE3D_LOADER_ANIMATED_PROPERTY_H
#define DALI_SCENE3D_LOADER_ANIMATED_PROPERTY_H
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
#include <dali/public-api/actors/actor.h>
#include <dali/public-api/animation/animation.h>
#include <dali/public-api/common/unique-ptr.h>
#include <dali/public-api/object/property.h>
#include <functional>

// INTERNAL INCLUDES
#include <dali-scene3d/integration-api/loader/index.h>
#include <dali-scene3d/public-api/api.h>

namespace DALI_NAMESPACE::Scene3D
{
class MotionData;
}

namespace DALI_NAMESPACE::Scene3D::Loader
{
/**
 * @brief Intermediate representation for a property that's given to a Animation to animate.
 *
 * Since there is no getting an animated property back from the Animation (i.e. past AnimateBetween/By/To()),
 * changing properties (e.g. from the SDK) requires the whole Animation object to be recreated with all of
 * its properties (incl. modifications).
 * @SINCE_2_0.7
 */
struct DALI_SCENE3D_API AnimatedProperty
{
public: // METHODS
  /**
   * @brief Function to obtain an Actor based on its property. Its processing will ignore empty handles returned by it.
   * @SINCE_2_0.7
   */
  using GetActor = std::function<Actor(const AnimatedProperty&)>;

  /**
   * @brief Get the property object of the given actor.
   * @SINCE_2_0.7
   * @return The Property object (of the given @a actor) whose value is being animated.
   */
  Property GetProperty(Actor& actor) const
  {
    auto idx = actor.GetPropertyIndex(mPropertyName);
    return Property(actor, idx);
  }

  /**
   * @brief The type of the Property (of the given @a actor) that is being animated.
   * @SINCE_2_0.7
   */
  Property::Type GetPropertyType(Actor& actor) const
  {
    auto idx = actor.GetPropertyIndex(mPropertyName);
    return actor.GetPropertyType(idx);
  }

  /**
   * @brief Registers the animation of this property against the given @a anim.
   *
   * @a getActor will be used to obtain the Actor named by this property.
   * Failing to find the actor purely means that this property will not be
   * animated.
   * @SINCE_2_0.7
   */
  void Animate(Animation& anim, GetActor getActor) const;

  /**
   * @brief Registers the animation and extracts a motion for the same property.
   *
   * The motion is cleared if the target is not a ModelNode.
   */
  void Animate(Animation& anim, Scene3D::MotionData& motionData, GetActor getActor) const;

public: // DATA
  struct Value
  {
    Property::Value mValue;
    bool            mIsRelative;
  };

  Index        mNodeIndex = INVALID_INDEX;
  Dali::String mNodeName;
  Dali::String mPropertyName;

  KeyFrames        mKeyFrames;
  UniquePtr<Value> mValue;

  AlphaFunction mAlphaFunction = AlphaFunction::DEFAULT;
  TimePeriod    mTimePeriod    = TimePeriod(0.f);
};

} //namespace DALI_NAMESPACE::Scene3D::Loader

#endif //DALI_SCENE3D_LOADER_ANIMATED_PROPERTY_H
