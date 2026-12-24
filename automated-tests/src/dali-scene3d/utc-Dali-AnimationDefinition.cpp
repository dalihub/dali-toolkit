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

// Enable debug log for test coverage
#define DEBUG_ENABLED 1

#include <dali-scene3d/integration-api/loader/animation-definition.h>
#include <dali-scene3d/public-api/controls/model/model.h>
#include <dali-scene3d/public-api/model-components/model-node.h>
#include <dali-scene3d/public-api/model-motion/motion-index/motion-property-index.h>
#include <dali-test-suite-utils.h>
#include <dali-toolkit-test-suite-utils.h>

using namespace Dali;
using namespace Dali::Scene3D::Loader;

int UtcDaliAnimationDefinitionStopForModification(void)
{
  ToolkitTestApplication app;
  auto                   anim = Animation::New(15.f);
  anim.Play();

  auto oldEndAction = AnimationDefinition::StopForModification(anim);
  DALI_TEST_EQUAL(anim.GetState(), Animation::STOPPED);
  DALI_TEST_EQUAL(oldEndAction, Animation::BAKE);
  DALI_TEST_EQUAL(anim.GetEndAction(), Animation::DISCARD);

  END_TEST;
}

int UtcDaliAnimationDefinitionReAnimate(void)
{
  ToolkitTestApplication app;
  auto                   actor = Actor::New();
  actor.SetProperty(Actor::Property::NAME, "ChristopherPlummer");

  auto getActor = [&actor](const Dali::Scene3D::Loader::AnimatedProperty& property)
  {
    return actor.FindChildByName(property.mNodeName);
  };

  uint32_t animatedPropertyIndex = 0;
  for(bool b : {false, true})
  {
    AnimationDefinition animDef;
    animDef.SetName("WalkRight");
    animDef.SetDuration(10.f);
    animDef.SetLoopCount(2);
    animDef.SetEndAction(Animation::BAKE_FINAL);
    animDef.SetSpeedFactor(.7f);
    animDef.SetProperty(animatedPropertyIndex++, std::move(AnimatedProperty{
                                                   INVALID_INDEX,
                                                   "ChristopherPlummer",
                                                   "position",
                                                   KeyFrames(),
                                                   UniquePtr<AnimatedProperty::Value>{new AnimatedProperty::Value{
                                                     Property::Value{Vector3::XAXIS * 100.f},
                                                     b}},
                                                   AlphaFunction::EASE_OUT,
                                                   TimePeriod(animDef.GetDuration())}));

    auto anim = animDef.ReAnimate(getActor);
    DALI_TEST_EQUAL(anim.GetDuration(), animDef.GetDuration());
    DALI_TEST_EQUAL(anim.GetEndAction(), animDef.GetEndAction());
    DALI_TEST_EQUAL(anim.GetSpeedFactor(), animDef.GetSpeedFactor());
    DALI_TEST_EQUAL(anim.GetLoopCount(), animDef.GetLoopCount());
  }

  END_TEST;
}

int UtcDaliAnimationDefinitionReAnimateKeyFrames(void)
{
  ToolkitTestApplication app;
  auto                   actor = Actor::New();
  actor.SetProperty(Actor::Property::NAME, "ChristopherPlummer");

  auto getActor = [&actor](const Dali::Scene3D::Loader::AnimatedProperty& property)
  {
    return actor.FindChildByName(property.mNodeName);
  };

  KeyFrames kf = KeyFrames::New();
  kf.Add(0.f, Vector3::ZERO);
  kf.Add(1.f, Vector3::XAXIS * 100.f);

  uint32_t            animatedPropertyIndex = 0;
  AnimationDefinition animDef;
  animDef.SetName("WalkRight");
  animDef.SetDuration(10.f);
  animDef.SetLoopCount(2);
  animDef.SetEndAction(Animation::BAKE_FINAL);
  animDef.SetSpeedFactor(.7f);
  animDef.SetProperty(animatedPropertyIndex++, std::move(AnimatedProperty{
                                                 INVALID_INDEX,
                                                 "ChristopherPlummer",
                                                 "position",
                                                 kf,
                                                 {},
                                                 AlphaFunction::EASE_OUT,
                                                 TimePeriod(animDef.GetDuration())}));

  auto anim = animDef.ReAnimate(getActor);
  DALI_TEST_EQUAL(anim.GetDuration(), animDef.GetDuration());
  DALI_TEST_EQUAL(anim.GetEndAction(), animDef.GetEndAction());
  DALI_TEST_EQUAL(anim.GetSpeedFactor(), animDef.GetSpeedFactor());
  DALI_TEST_EQUAL(anim.GetLoopCount(), animDef.GetLoopCount());

  END_TEST;
}

int UtcDaliAnimationDefinitionReAnimateMotionDataTimePeriod(void)
{
  ToolkitTestApplication application;
  Scene3D::Model         model = Scene3D::Model::New();
  Scene3D::ModelNode     node  = Scene3D::ModelNode::New();
  model.AddModelNode(node);
  application.GetScene().Add(model);
  application.SendNotification();
  application.Render();

  KeyFrames keyFrames = KeyFrames::New();
  keyFrames.Add(0.0f, Vector3::ZERO);
  keyFrames.Add(1.0f, Vector3(10.0f, 0.0f, 0.0f));

  AnimationDefinition definition;
  definition.SetDuration(2.0f);
  definition.SetProperty(0u, AnimatedProperty{INVALID_INDEX, "", "position", keyFrames, {}, AlphaFunction::DEFAULT, TimePeriod(1.0f)});

  auto GetActor = [&node](const AnimatedProperty&) -> Actor
  {
    return node;
  };

  Scene3D::MotionData motionData = Scene3D::MotionData::New();
  Animation           original   = definition.ReAnimate(GetActor, motionData);
  DALI_TEST_CHECK(original);
  DALI_TEST_CHECK(motionData);
  DALI_TEST_EQUALS(motionData.GetDuration(), 2.0f, TEST_LOCATION);
  DALI_TEST_EQUALS(motionData.GetMotionCount(), 1u, TEST_LOCATION);

  auto motionIndex = Scene3D::MotionPropertyIndex::DownCast(motionData.GetIndex(0u));
  DALI_TEST_CHECK(motionIndex);
  DALI_TEST_CHECK(motionIndex.GetModelNodeId() == node.GetProperty<int32_t>(Actor::Property::ID));
  DALI_TEST_CHECK(motionIndex.GetPropertyId() == "position");
  DALI_TEST_CHECK(motionData.GetValue(0u).GetKeyFrames() != keyFrames);

  Scene3D::MotionData clonedMotionData = motionData.Clone();
  DALI_TEST_CHECK(clonedMotionData);
  DALI_TEST_CHECK(clonedMotionData.GetValue(0u).GetKeyFrames() != motionData.GetValue(0u).GetKeyFrames());

  Animation generated = model.GenerateMotionDataAnimation(clonedMotionData);
  DALI_TEST_CHECK(generated);
  DALI_TEST_EQUALS(generated.GetDuration(), original.GetDuration(), TEST_LOCATION);
  generated.Play();
  application.SendNotification();
  application.Render(500);
  DALI_TEST_EQUALS(node.GetCurrentProperty<Vector3>(Actor::Property::POSITION).x, 5.0f, 0.01f, TEST_LOCATION);

  END_TEST;
}

int UtcDaliAnimationDefinitionReAnimateMotionDataUnsupported(void)
{
  ToolkitTestApplication application;
  Scene3D::ModelNode     node     = Scene3D::ModelNode::New();
  auto                   GetActor = [&node](const AnimatedProperty&) -> Actor
  {
    return node;
  };

  KeyFrames keyFrames = KeyFrames::New();
  keyFrames.Add(0.0f, Vector3::ZERO);
  keyFrames.Add(1.0f, Vector3::XAXIS);

  AnimationDefinition definition;
  definition.SetDuration(1.0f);
  definition.SetSpeedFactor(2.0f);
  definition.SetProperty(0u, AnimatedProperty{INVALID_INDEX, "", "position", keyFrames, {}, AlphaFunction::DEFAULT, TimePeriod(1.0f)});

  Scene3D::MotionData motionData = Scene3D::MotionData::New();
  Animation           animation  = definition.ReAnimate(GetActor, motionData);
  DALI_TEST_CHECK(animation);
  DALI_TEST_CHECK(!motionData);

  definition.SetSpeedFactor(1.0f);
  definition.GetPropertyAt(0u).mAlphaFunction = AlphaFunction::EASE_OUT;
  motionData                                  = Scene3D::MotionData::New();
  animation                                   = definition.ReAnimate(GetActor, motionData);
  DALI_TEST_CHECK(animation);
  DALI_TEST_CHECK(!motionData);

  definition.GetPropertyAt(0u).mAlphaFunction = AlphaFunction::DEFAULT;
  definition.GetPropertyAt(0u).mKeyFrames.Reset();
  definition.GetPropertyAt(0u).mValue.Reset(new AnimatedProperty::Value{Vector3::XAXIS, false});
  motionData = Scene3D::MotionData::New();
  animation  = definition.ReAnimate(GetActor, motionData);
  DALI_TEST_CHECK(animation);
  DALI_TEST_CHECK(!motionData);

  definition.GetPropertyAt(0u).mValue.Reset();
  definition.GetPropertyAt(0u).mKeyFrames = keyFrames;
  Actor plainActor                        = Actor::New();
  auto  GetPlainActor                     = [&plainActor](const AnimatedProperty&) -> Actor
  {
    return plainActor;
  };
  motionData = Scene3D::MotionData::New();
  animation  = definition.ReAnimate(GetPlainActor, motionData);
  DALI_TEST_CHECK(animation);
  DALI_TEST_CHECK(!motionData);

  AnimationDefinition emptyDefinition;
  motionData = Scene3D::MotionData::New();
  animation  = emptyDefinition.ReAnimate(GetActor, motionData);
  DALI_TEST_CHECK(animation);
  DALI_TEST_CHECK(!motionData);

  END_TEST;
}
