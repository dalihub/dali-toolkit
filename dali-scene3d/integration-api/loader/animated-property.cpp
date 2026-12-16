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

// CLASS HEADER
#include <dali-scene3d/integration-api/loader/animated-property.h>

// EXTERNAL INCLUDES
#include <dali/devel-api/animation/key-frames-devel.h>

// INTERNAL INCLUDES
#include <dali-scene3d/internal/model-motion/motion-data-impl.h>
#include <dali-scene3d/public-api/model-components/model-node.h>
#include <dali-scene3d/public-api/model-motion/motion-index/motion-property-index.h>
#include <dali-scene3d/public-api/model-motion/motion-value.h>

namespace DALI_NAMESPACE::Scene3D::Loader
{
void AnimatedProperty::Animate(Animation& anim, GetActor getActor) const
{
  Scene3D::MotionData emptyMotionData;
  Animate(anim, emptyMotionData, getActor);
}

void AnimatedProperty::Animate(Animation& anim, Scene3D::MotionData& motionData, GetActor getActor) const
{
  if(Actor actor = getActor(*this))
  {
    Property prop = GetProperty(actor);
    if(prop.propertyIndex != Property::INVALID_INDEX)
    {
      if(mKeyFrames)
      {
        anim.AnimateBetween(prop, mKeyFrames, mAlphaFunction, mTimePeriod);
        if(motionData)
        {
          auto modelNode = Scene3D::ModelNode::DownCast(actor);
          if(modelNode)
          {
            const auto actorId     = actor.GetProperty<int32_t>(Actor::Property::ID);
            auto       motionIndex = Scene3D::MotionPropertyIndex::New(actorId, mPropertyName);
            Scene3D::GetImplementation(motionData).Add(motionIndex, Scene3D::MotionValue::New(DevelKeyFrames::Clone(mKeyFrames)), mTimePeriod);
          }
          else
          {
            motionData.Reset();
          }
        }
      }
      else if(mValue)
      {
        if(mValue->mIsRelative)
        {
          anim.AnimateBy(prop, mValue->mValue, mAlphaFunction, mTimePeriod);
        }
        else
        {
          anim.AnimateTo(prop, mValue->mValue, mAlphaFunction, mTimePeriod);
        }
      }
    }
  }
}

} //namespace DALI_NAMESPACE::Scene3D::Loader
