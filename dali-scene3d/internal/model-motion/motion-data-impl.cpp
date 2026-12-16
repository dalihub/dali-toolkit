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
#include <dali-scene3d/internal/model-motion/motion-data-impl.h>

// EXTERNAL INCLUDES
#include <dali/devel-api/adaptor-framework/async-task-manager.h>
#include <dali/devel-api/animation/key-frames-devel.h>
#include <dali/devel-api/object/type-registry-helper.h>
#include <dali/devel-api/object/type-registry.h>
#include <dali/integration-api/adaptor-framework/adaptor.h>
#include <dali/integration-api/string-utils.h>

// INTERNAL INCLUDES
#include <dali-scene3d/public-api/model-motion/motion-index/blend-shape-index.h>
#include <dali-scene3d/public-api/model-motion/motion-index/motion-property-index.h>
#include <dali-scene3d/public-api/model-motion/motion-index/motion-transform-index.h>

using Dali::Integration::ToStdString;

namespace DALI_NAMESPACE
{
namespace Scene3D
{
namespace Internal
{
namespace
{
/**
 * Creates control through type registry
 */
BaseHandle Create()
{
  return Scene3D::MotionData::New();
}

// Setup properties, signals and actions using the type-registry.
DALI_TYPE_REGISTRATION_BEGIN(Scene3D::MotionData, Dali::BaseHandle, Create);
DALI_TYPE_REGISTRATION_END()

Scene3D::MotionIndex CloneMotionIndex(const Scene3D::MotionIndex& index)
{
  if(!index)
  {
    return Scene3D::MotionIndex();
  }

  if(auto propertyIndex = Scene3D::MotionPropertyIndex::DownCast(index))
  {
    return Scene3D::MotionPropertyIndex::New(propertyIndex.GetModelNodeId(), propertyIndex.GetPropertyId());
  }
  if(auto transformIndex = Scene3D::MotionTransformIndex::DownCast(index))
  {
    return Scene3D::MotionTransformIndex::New(transformIndex.GetModelNodeId(), transformIndex.GetTransformType());
  }
  if(auto blendShapeIndex = Scene3D::BlendShapeIndex::DownCast(index))
  {
    return Scene3D::BlendShapeIndex::New(blendShapeIndex.GetModelNodeId(), blendShapeIndex.GetBlendShapeId());
  }

  return Scene3D::MotionIndex();
}

Scene3D::MotionValue CloneMotionValue(const Scene3D::MotionValue& value)
{
  if(!value)
  {
    return Scene3D::MotionValue();
  }

  switch(value.GetValueType())
  {
    case Scene3D::MotionValue::ValueType::INVALID:
    {
      return Scene3D::MotionValue::New();
    }
    case Scene3D::MotionValue::ValueType::PROPERTY_VALUE:
    {
      return Scene3D::MotionValue::New(value.GetPropertyValue());
    }
    case Scene3D::MotionValue::ValueType::KEY_FRAMES:
    {
      return Scene3D::MotionValue::New(DevelKeyFrames::Clone(value.GetKeyFrames()));
    }
  }

  return Scene3D::MotionValue();
}

} // unnamed namespace

MotionDataPtr MotionData::New()
{
  MotionDataPtr motionData = new MotionData();

  motionData->Initialize();

  return motionData;
}

MotionData::MotionData()
{
}

MotionData::~MotionData()
{
  if(Dali::Adaptor::IsAvailable())
  {
    CancelMotionDataLoad();
  }
}

void MotionData::Initialize()
{
}

Scene3D::MotionData MotionData::Clone() const
{
  Scene3D::MotionData clone = Scene3D::MotionData::New(mDurationSeconds);
  for(const auto& motion : mMotions)
  {
    Scene3D::MotionIndex index = CloneMotionIndex(motion.index);
    Scene3D::MotionValue value = CloneMotionValue(motion.value);
    if((motion.index && !index) || (motion.value && !value))
    {
      return Scene3D::MotionData();
    }
    if(motion.timePeriod)
    {
      Scene3D::GetImplementation(clone).Add(index, value, *motion.timePeriod);
    }
    else
    {
      clone.Add(index, value);
    }
  }
  return clone;
}

uint32_t MotionData::GetMotionCount() const
{
  return static_cast<uint32_t>(mMotions.size());
}

Scene3D::MotionIndex MotionData::GetIndex(uint32_t index) const
{
  if(index < mMotions.size())
  {
    return mMotions[index].index;
  }
  return Scene3D::MotionIndex();
}

Scene3D::MotionValue MotionData::GetValue(uint32_t index) const
{
  if(index < mMotions.size())
  {
    return mMotions[index].value;
  }
  return Scene3D::MotionValue();
}

void MotionData::Add(Scene3D::MotionIndex index, Scene3D::MotionValue value)
{
  mMotions.push_back({index, value, std::nullopt});
}

void MotionData::Add(Scene3D::MotionIndex index, Scene3D::MotionValue value, TimePeriod timePeriod)
{
  mMotions.push_back({index, value, timePeriod});
}

TimePeriod MotionData::GetTimePeriod(uint32_t index) const
{
  DALI_ASSERT_ALWAYS(index < mMotions.size());
  return mMotions[index].timePeriod.value_or(TimePeriod(mDurationSeconds));
}

void MotionData::Clear()
{
  mMotions.clear();
}

void MotionData::SetDuration(float durationSeconds)
{
  mDurationSeconds = durationSeconds;
}

float MotionData::GetDuration() const
{
  return mDurationSeconds;
}

void MotionData::LoadBvh(const std::string& path, bool useRootTranslationOnly, const Vector3& scale, bool synchronousLoad)
{
  CancelMotionDataLoad();
  mMotionDataLoadTask = MotionDataLoadTask::New(path, useRootTranslationOnly, scale, MakeCallback(this, &MotionData::OnLoadCompleted));
  RequestMotionDataLoad(synchronousLoad);
}

void MotionData::LoadBvhFromBuffer(const uint8_t* rawBuffer, int rawBufferLength, bool useRootTranslationOnly, const Vector3& scale, bool synchronousLoad)
{
  CancelMotionDataLoad();
  mMotionDataLoadTask = MotionDataLoadTask::New(rawBuffer, rawBufferLength, useRootTranslationOnly, scale, MakeCallback(this, &MotionData::OnLoadCompleted));
  RequestMotionDataLoad(synchronousLoad);
}

void MotionData::LoadFacialAnimation(const std::string& url, bool synchronousLoad)
{
  CancelMotionDataLoad();
  mMotionDataLoadTask = MotionDataLoadTask::New(url, MakeCallback(this, &MotionData::OnLoadCompleted));
  RequestMotionDataLoad(synchronousLoad);
}

void MotionData::LoadFacialAnimationFromBuffer(const uint8_t* rawBuffer, int rawBufferLength, bool synchronousLoad)
{
  CancelMotionDataLoad();
  mMotionDataLoadTask = MotionDataLoadTask::New(rawBuffer, rawBufferLength, MakeCallback(this, &MotionData::OnLoadCompleted));
  RequestMotionDataLoad(synchronousLoad);
}

// Private method
void MotionData::RequestMotionDataLoad(bool synchronousLoad)
{
  if(mMotionDataLoadTask)
  {
    if(synchronousLoad)
    {
      mMotionDataLoadTask->Process();
      OnLoadCompleted(mMotionDataLoadTask);
    }
    else
    {
      Dali::AsyncTaskManager::Get().AddTask(mMotionDataLoadTask);
    }
  }
}

void MotionData::CancelMotionDataLoad()
{
  if(mMotionDataLoadTask)
  {
    Dali::AsyncTaskManager::Get().RemoveTask(mMotionDataLoadTask);
    mMotionDataLoadTask.Reset();
  }
}

// Called from MotionDataLoadTask
void MotionData::OnLoadCompleted(MotionDataLoadTaskPtr task)
{
  if(mMotionDataLoadTask == task)
  {
    const Scene3D::Loader::AnimationDefinition& animationDefinition = mMotionDataLoadTask->GetAnimationDefinition();

    mDurationSeconds = animationDefinition.GetDuration();

    auto animatedPropertyCount = animationDefinition.GetPropertyCount();

    mMotions.clear();
    mMotions.reserve(animatedPropertyCount);

    for(uint32_t i = 0u; i < animatedPropertyCount; ++i)
    {
      const auto& animatedProperty = animationDefinition.GetPropertyAt(i);

      // TODO : Currently, we only support KeyFrames without alpha function and time period now.
      if(animatedProperty.mKeyFrames)
      {
        bool specialized = false;
        if(mMotionDataLoadTask->GetLoadMethod() == MotionDataLoadTask::LoadMethod::BVH_FILE || mMotionDataLoadTask->GetLoadMethod() == MotionDataLoadTask::LoadMethod::BVH_BUFFER)
        {
          if(!animatedProperty.mPropertyName.Empty())
          {
            // Heuristic checkup : Get only first character.
            if(animatedProperty.mPropertyName[0] == 'p')
            {
              Add(Scene3D::MotionTransformIndex::New(animatedProperty.mNodeName, Scene3D::MotionTransformIndex::TransformType::POSITION), Scene3D::MotionValue::New(animatedProperty.mKeyFrames));
              specialized = true;
            }
            else if(animatedProperty.mPropertyName[0] == 'o')
            {
              Add(Scene3D::MotionTransformIndex::New(animatedProperty.mNodeName, Scene3D::MotionTransformIndex::TransformType::ORIENTATION), Scene3D::MotionValue::New(animatedProperty.mKeyFrames));
              specialized = true;
            }
          }
        }
        else if(mMotionDataLoadTask->GetLoadMethod() == MotionDataLoadTask::LoadMethod::FACIAL_FILE || mMotionDataLoadTask->GetLoadMethod() == MotionDataLoadTask::LoadMethod::FACIAL_BUFFER)
        {
          int indexKey = Property::INVALID_INDEX;
          // Get indexKey from animatedProperty.mPropertyName (format: "WEIGHTS_UNIFORM[index]")
          // Heuristic checkup : Get only braket value..
          std::string stdPropertyName = ToStdString(animatedProperty.mPropertyName);
          size_t      openBracket     = stdPropertyName.find('[');
          size_t      closeBracket    = stdPropertyName.find(']');
          if(openBracket != std::string::npos && closeBracket != std::string::npos && closeBracket > openBracket + 1)
          {
            try
            {
              indexKey = std::stoi(stdPropertyName.substr(openBracket + 1, closeBracket - openBracket - 1));
            }
            catch(...)
            {
              indexKey = Property::INVALID_INDEX;
            }
          }
          if(indexKey != Property::INVALID_INDEX)
          {
            Add(Scene3D::BlendShapeIndex::New(animatedProperty.mNodeName, indexKey), Scene3D::MotionValue::New(animatedProperty.mKeyFrames));
            specialized = true;
          }
        }

        DALI_ASSERT_ALWAYS(specialized && "MotionData not supported format!");
      }
    }

    // Reset task before emit load competed signal.
    mMotionDataLoadTask.Reset();
    {
      Scene3D::MotionData handle(this); ///< Keep handle for lifecycle.
      LoadCompletedSignal().Emit(handle);
    }
  }
}

} // namespace Internal

} // namespace Scene3D

} //namespace DALI_NAMESPACE
