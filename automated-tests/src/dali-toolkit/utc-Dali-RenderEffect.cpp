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

#include <dali-toolkit-test-suite-utils.h>

#include <dali-toolkit/dali-toolkit.h>

#include <dali-toolkit/devel-api/controls/control-devel.h>
#include <dali-toolkit/devel-api/visuals/visual-properties-devel.h>
#include <dali/devel-api/actors/actor-devel.h>
#include <dali/devel-api/actors/actor-enumerations-devel.h>
#include <dali/devel-api/adaptor-framework/image-loading-devel.h>
#include <dali/integration-api/events/touch-event-integ.h>
#include <dali/integration-api/string-utils.h>

#include <utility>

using namespace Dali;
using Dali::Integration::ToDaliString;
using namespace Dali::Toolkit;

namespace
{
constexpr uint32_t DEFAULT_BLUR_RENDER_TASK_COUNT            = 3u;
constexpr uint32_t INTERMEDIATE_DOWNSAMPLE_RENDER_TASK_COUNT = 4u;

void CheckTaskFrameBufferSize(RenderTask task, uint32_t expectedWidth, uint32_t expectedHeight)
{
  FrameBuffer frameBuffer = task.GetFrameBuffer();
  DALI_TEST_CHECK(frameBuffer);

  Texture texture = frameBuffer.GetColorTexture();
  DALI_TEST_CHECK(texture);
  DALI_TEST_EQUALS(texture.GetWidth(), expectedWidth, TEST_LOCATION);
  DALI_TEST_EQUALS(texture.GetHeight(), expectedHeight, TEST_LOCATION);
}

enum class ChildHitTestEffect
{
  GAUSSIAN_BLUR,
  MASK,
  OFFSCREEN_RENDERING
};

void CheckRenderEffectChildTouch(ChildHitTestEffect effect)
{
  ToolkitTestApplication application;
  Control                owner = Control::New();
  owner.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::TOP_LEFT);
  owner.SetProperty(Actor::Property::PIVOT, Pivot::TOP_LEFT);
  owner.SetProperty(Actor::Property::SIZE, Vector2(200.0f, 200.0f));

  Control child = Control::New();
  child.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::TOP_LEFT);
  child.SetProperty(Actor::Property::PIVOT, Pivot::TOP_LEFT);
  child.SetProperty(Actor::Property::SIZE, Vector2(100.0f, 100.0f));
  owner.Add(child);
  application.GetScene().Add(owner);

  switch(effect)
  {
    case ChildHitTestEffect::GAUSSIAN_BLUR:
      owner.SetRenderEffect(GaussianBlurEffect::New());
      break;
    case ChildHitTestEffect::MASK:
      owner.SetRenderEffect(MaskEffect::New(Control::New()));
      break;
    case ChildHitTestEffect::OFFSCREEN_RENDERING:
      owner.SetProperty(DevelControl::Property::OFFSCREEN_RENDERING, DevelControl::REFRESH_ALWAYS);
      break;
  }

  bool              touched = false;
  ConnectionTracker touchConnection;
  child.TouchEventSignal().Connect(&touchConnection, [&](Actor actor, TouchEvent)
  {
    touched = actor == child;
    return true;
  });
  application.SendNotification();
  application.Render();

  Dali::Integration::TouchEvent event;
  Dali::Integration::Point      point;
  point.SetState(PointState::DOWN);
  point.SetScreenPosition(Vector2(20.0f, 20.0f));
  event.AddPoint(point);
  application.ProcessEvent(event);
  DALI_TEST_CHECK(touched);
}
} // namespace

int UtcDaliRenderEffectGaussianBlurChildHitTest(void)
{
  CheckRenderEffectChildTouch(ChildHitTestEffect::GAUSSIAN_BLUR);
  END_TEST;
}

int UtcDaliRenderEffectMaskChildHitTest(void)
{
  CheckRenderEffectChildTouch(ChildHitTestEffect::MASK);
  END_TEST;
}

int UtcDaliRenderEffectOffscreenChildHitTest(void)
{
  CheckRenderEffectChildTouch(ChildHitTestEffect::OFFSCREEN_RENDERING);
  END_TEST;
}

int UtcDaliRenderEffectNewP(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliRenderEffectNewP");

  RenderEffect blurEffect = BackgroundBlurEffect::New();
  DALI_TEST_CHECK(blurEffect);

  RenderEffect blurEffect2 = BackgroundBlurEffect::New(10);
  DALI_TEST_CHECK(blurEffect2);

  Control control = Control::New();

  RenderEffect maskEffect1 = MaskEffect::New(control);
  DALI_TEST_CHECK(maskEffect1);

  RenderEffect maskEffect2 = MaskEffect::New(control, MaskEffect::MaskMode::LUMINANCE, Vector2(0.f, 0.f), Vector2(1.f, 1.f));
  DALI_TEST_CHECK(maskEffect2);

  MaskEffect maskEffect3 = MaskEffect::New(control);
  DALI_TEST_CHECK(maskEffect3);

  MaskEffect maskEffect4 = maskEffect3;
  DALI_TEST_CHECK(maskEffect4);

  END_TEST;
}

int UtcDaliRenderEffectHandleCopyMove(void)
{
  ToolkitTestApplication application;

  RenderEffect source = BackgroundBlurEffect::New();
  RenderEffect copy(source);
  DALI_TEST_CHECK(copy == source);

  RenderEffect copyAssigned;
  DALI_TEST_CHECK(&(copyAssigned = source) == &copyAssigned);
  DALI_TEST_CHECK(copyAssigned == source);

  RenderEffect moved(std::move(copy));
  DALI_TEST_CHECK(moved == source);
  DALI_TEST_CHECK(!copy);

  RenderEffect moveAssigned;
  DALI_TEST_CHECK(&(moveAssigned = std::move(copyAssigned)) == &moveAssigned);
  DALI_TEST_CHECK(moveAssigned == source);
  DALI_TEST_CHECK(!copyAssigned);

  auto CheckEffectCopyMove = [](auto effect)
  {
    using Effect = decltype(effect);
    Effect copy(effect);
    DALI_TEST_CHECK(copy == effect);
    Effect copyAssigned;
    DALI_TEST_CHECK(&(copyAssigned = effect) == &copyAssigned);
    DALI_TEST_CHECK(copyAssigned == effect);
    Effect moved(std::move(copy));
    DALI_TEST_CHECK(moved == effect);
    DALI_TEST_CHECK(!copy);
    Effect moveAssigned;
    DALI_TEST_CHECK(&(moveAssigned = std::move(copyAssigned)) == &moveAssigned);
    DALI_TEST_CHECK(moveAssigned == effect);
    DALI_TEST_CHECK(!copyAssigned);
  };
  CheckEffectCopyMove(BackgroundBlurEffect::New());
  CheckEffectCopyMove(GaussianBlurEffect::New());
  CheckEffectCopyMove(MaskEffect::New(Control::New()));
  END_TEST;
}

int UtcDaliRenderEffectNewN(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliRenderEffectNewN");

  tet_printf("Check some invalid parameters clamp internally\n");

  RenderEffect blurEffect1 = BackgroundBlurEffect::New(10);
  RenderEffect blurEffect2 = BackgroundBlurEffect::New(0);
  RenderEffect blurEffect3 = BackgroundBlurEffect::New(2147483647);

  DALI_TEST_CHECK(blurEffect1);
  DALI_TEST_CHECK(blurEffect2);
  DALI_TEST_CHECK(blurEffect3);

  END_TEST;
}

int UtcDaliRenderEffectDitherNoiseStrengthP(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliRenderEffectDitherNoiseStrengthP");

  BackgroundBlurEffect backgroundBlur = BackgroundBlurEffect::New();
  DALI_TEST_EQUALS(backgroundBlur.GetDitherNoiseStrength(), 0.1f, Math::MACHINE_EPSILON_1000, TEST_LOCATION);

  backgroundBlur.SetDitherNoiseStrength(0.5f);
  DALI_TEST_EQUALS(backgroundBlur.GetDitherNoiseStrength(), 0.5f, Math::MACHINE_EPSILON_1000, TEST_LOCATION);

  backgroundBlur.SetDitherNoiseStrength(-1.0f);
  DALI_TEST_EQUALS(backgroundBlur.GetDitherNoiseStrength(), 0.0f, Math::MACHINE_EPSILON_1000, TEST_LOCATION);

  backgroundBlur.SetDitherNoiseStrength(2.0f);
  DALI_TEST_EQUALS(backgroundBlur.GetDitherNoiseStrength(), 1.0f, Math::MACHINE_EPSILON_1000, TEST_LOCATION);

  GaussianBlurEffect gaussianBlur = GaussianBlurEffect::New();
  DALI_TEST_EQUALS(gaussianBlur.GetDitherNoiseStrength(), 0.1f, Math::MACHINE_EPSILON_1000, TEST_LOCATION);

  gaussianBlur.SetDitherNoiseStrength(0.25f);
  DALI_TEST_EQUALS(gaussianBlur.GetDitherNoiseStrength(), 0.25f, Math::MACHINE_EPSILON_1000, TEST_LOCATION);

  gaussianBlur.SetDitherNoiseStrength(-1.0f);
  DALI_TEST_EQUALS(gaussianBlur.GetDitherNoiseStrength(), 0.0f, Math::MACHINE_EPSILON_1000, TEST_LOCATION);

  gaussianBlur.SetDitherNoiseStrength(2.0f);
  DALI_TEST_EQUALS(gaussianBlur.GetDitherNoiseStrength(), 1.0f, Math::MACHINE_EPSILON_1000, TEST_LOCATION);

  END_TEST;
}

int UtcDaliRenderEffectActivateP01(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliRenderEffectActivateP01");

  Dali::Integration::Scene scene = application.GetScene();

  Control control = Control::New();
  control.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));

  Control childControl = Control::New();
  childControl.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));

  scene.Add(control);
  control.Add(childControl);

  RenderTaskList taskList = scene.GetRenderTaskList();
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);

  childControl.SetRenderEffect(BackgroundBlurEffect::New());

  taskList = scene.GetRenderTaskList();
  DALI_TEST_EQUALS(4u, taskList.GetTaskCount(), TEST_LOCATION);

  Control newControl = Control::New();
  childControl.SetRenderEffect(MaskEffect::New(newControl));

  taskList = scene.GetRenderTaskList();
  DALI_TEST_EQUALS(3u, taskList.GetTaskCount(), TEST_LOCATION);

  END_TEST;
}

int UtcDaliRenderEffectActivateP02(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliRenderEffectActivateP02");

  Dali::Integration::Scene scene = application.GetScene();

  Control control = Control::New();
  control.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));
  scene.Add(control);

  RenderEffect blurEffect = BackgroundBlurEffect::New();
  control.SetRenderEffect(blurEffect);

  RenderTaskList taskList = scene.GetRenderTaskList();
  DALI_TEST_EQUALS(4u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(true, blurEffect.IsActivated(), TEST_LOCATION);

  Control control2 = Control::New();
  control2.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control2.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));
  scene.Add(control2);

  control2.SetRenderEffect(blurEffect);
  taskList = scene.GetRenderTaskList();
  DALI_TEST_EQUALS(4u, taskList.GetTaskCount(), TEST_LOCATION);

  END_TEST;
}

int UtcDaliRenderEffectActivateP03(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliRenderEffectActivateP03");

  Dali::Integration::Scene scene = application.GetScene();

  Control control = Control::New();
  control.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));
  scene.Add(control);

  Control      newControl = Control::New();
  RenderEffect maskEffect = MaskEffect::New(newControl);
  control.SetRenderEffect(maskEffect);

  RenderTaskList taskList = scene.GetRenderTaskList();
  DALI_TEST_EQUALS(3u, taskList.GetTaskCount(), TEST_LOCATION);

  Control control2 = Control::New();
  control2.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control2.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));
  scene.Add(control2);

  control2.SetRenderEffect(maskEffect);
  taskList = scene.GetRenderTaskList();
  DALI_TEST_EQUALS(3u, taskList.GetTaskCount(), TEST_LOCATION);

  END_TEST;
}

int UtcDaliRenderEffectDeactivateP(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliRenderEffectDeactivateP");

  Dali::Integration::Scene scene = application.GetScene();

  Control control = Control::New();
  control.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));
  scene.Add(control);

  uint32_t             count      = control.GetRendererCount();
  BackgroundBlurEffect blurEffect = BackgroundBlurEffect::New();
  control.SetRenderEffect(blurEffect);

  RenderTaskList taskList = scene.GetRenderTaskList();
  DALI_TEST_EQUALS(4u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count + 1, control.GetRendererCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(true, blurEffect.IsActivated(), TEST_LOCATION);

  control.ClearRenderEffect();
  taskList = scene.GetRenderTaskList();
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(false, blurEffect.IsActivated(), TEST_LOCATION);

  Control newControl = Control::New();
  count              = control.GetRendererCount();
  control.SetRenderEffect(MaskEffect::New(newControl));

  taskList = scene.GetRenderTaskList();
  DALI_TEST_EQUALS(3u, taskList.GetTaskCount(), TEST_LOCATION);

  control.ClearRenderEffect();
  taskList = scene.GetRenderTaskList();
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);

  END_TEST;
}

int UtcDaliRenderEffectDeactivateN(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliRenderEffectDeactivateN");

  Dali::Integration::Scene scene = application.GetScene();

  Control control = Control::New();
  control.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));
  scene.Add(control);

  RenderTaskList taskList = scene.GetRenderTaskList();
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
  control.ClearRenderEffect(); // Nothing happens
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);

  END_TEST;
}

int UtcDaliRenderEffectActivateDeactivateInplace(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliRenderEffectActivateDeactivateInplace");

  Dali::Integration::Scene scene = application.GetScene();

  Control control = Control::New();
  control.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));
  scene.Add(control);

  RenderEffect blurEffect = BackgroundBlurEffect::New();
  control.SetRenderEffect(blurEffect);

  RenderTaskList taskList = scene.GetRenderTaskList();
  DALI_TEST_EQUALS(4u, taskList.GetTaskCount(), TEST_LOCATION);

  blurEffect.Deactivate();
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);

  blurEffect.Activate();
  DALI_TEST_EQUALS(4u, taskList.GetTaskCount(), TEST_LOCATION);

  END_TEST;
}

int UtcDaliRenderEffectReassign(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliRenderEffectReassign");

  Dali::Integration::Scene scene = application.GetScene();

  Control control = Control::New();
  control.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));
  scene.Add(control);

  RenderEffect blurEffect = BackgroundBlurEffect::New();
  control.SetRenderEffect(blurEffect); // Duplicate actions will be ignored
  control.SetRenderEffect(blurEffect); // Duplicate actions will be ignored
  control.SetRenderEffect(blurEffect); // Duplicate actions will be ignored
  RenderTaskList taskList = scene.GetRenderTaskList();
  DALI_TEST_EQUALS(4u, taskList.GetTaskCount(), TEST_LOCATION);

  END_TEST;
}

int UtcDaliRenderEffectResize01(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliRenderEffectResize01");

  Dali::Integration::Scene scene   = application.GetScene();
  Control                  control = Control::New();
  control.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  scene.Add(control);

  RenderTaskList taskList = scene.GetRenderTaskList();
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
  uint32_t count = control.GetRendererCount();
  DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

  ////////////////////////////////////////////
  {
    tet_infoline("resize test on BackgroundBlurEffect");

    BackgroundBlurEffect effect = BackgroundBlurEffect::New();
    effect.SetBlurOnce(true);
    control.SetRenderEffect(effect);

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);
    tet_infoline("size zero owner control's effect is not activated.");

    control.SetProperty(Actor::Property::SIZE, Vector2(30.0f, 30.0f));

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(5u, taskList.GetTaskCount(), TEST_LOCATION);
    DALI_TEST_EQUALS(count + 1, control.GetRendererCount(), TEST_LOCATION);

    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_WIDTH), 30.0f, TEST_LOCATION);
    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_HEIGHT), 30.0f, TEST_LOCATION);
    tet_infoline("Background blur effect activated.\n");

    application.SendNotification();
    application.Render();
    application.SendNotification();
    application.Render();

    // DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION); ///< TODO : How can we check the task stopped?
    DALI_TEST_EQUALS(count + 1, control.GetRendererCount(), TEST_LOCATION);
    tet_infoline("Background blur effect once done. RenderTask removed.\n");

    control.SetProperty(Actor::Property::SIZE, Vector2(10.0f, 10.0f));

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_WIDTH), 10.0f, TEST_LOCATION);
    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_HEIGHT), 10.0f, TEST_LOCATION);
    tet_infoline("Background blur effect refreshed.\n");

    DALI_TEST_EQUALS(5u, taskList.GetTaskCount(), TEST_LOCATION);
    DALI_TEST_EQUALS(count + 1, control.GetRendererCount(), TEST_LOCATION);

    application.SendNotification();
    application.Render();
    application.SendNotification();
    application.Render();

    // DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION); ///< TODO : How can we check the task stopped?
    DALI_TEST_EQUALS(count + 1, control.GetRendererCount(), TEST_LOCATION);
    tet_infoline("Background blur effect once done. RenderTask removed.\n");

    control.SetProperty(Actor::Property::SIZE, Vector2(0.0f, 0.0f));

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_WIDTH), 0.0f, TEST_LOCATION);
    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_HEIGHT), 0.0f, TEST_LOCATION);
    tet_infoline("Background blur effect deactivated.\n");
  }
  /////////////////////////////////////////////
  {
    tet_infoline("resize test on GaussianBlurEffect");
    GaussianBlurEffect effect = GaussianBlurEffect::New(20u);
    effect.SetBlurOnce(true);
    control.SetRenderEffect(effect);

    DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);
    tet_infoline("size zero owner control's effect is not activated.");

    control.SetProperty(Actor::Property::SIZE, Vector2(30.0f, 30.0f));

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(5u, taskList.GetTaskCount(), TEST_LOCATION);
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION); // Uses cache renderer

    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_WIDTH), 30.0f, TEST_LOCATION);
    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_HEIGHT), 30.0f, TEST_LOCATION);
    tet_infoline("Blur effect activated.\n");

    application.SendNotification();
    application.Render();
    application.SendNotification();
    application.Render();

    // DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION); ///< TODO : How can we check the task stopped?
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION); // Uses cache renderer
    tet_infoline("Blur effect once done. RenderTask removed.\n");

    DALI_TEST_EQUALS(effect.GetBlurRadius(), 20u, TEST_LOCATION);

    control.SetProperty(Actor::Property::SIZE, Vector2(10.0f, 10.0f));

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(5u, taskList.GetTaskCount(), TEST_LOCATION);
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION); // Uses cache renderer

    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_WIDTH), 10.0f, TEST_LOCATION);
    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_HEIGHT), 10.0f, TEST_LOCATION);
    tet_infoline("Blur effect refreshed.\n");

    application.SendNotification();
    application.Render();
    application.SendNotification();
    application.Render();

    // DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION); ///< TODO : How can we check the task stopped?
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION); // Uses cache renderer
    tet_infoline("Blur effect once done. RenderTask removed.\n");

    control.SetProperty(Actor::Property::SIZE, Vector2(0.0f, 0.0f));

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_WIDTH), 0.0f, TEST_LOCATION);
    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_HEIGHT), 0.0f, TEST_LOCATION);
    tet_infoline("Blur effect deactivated.\n");
  }
  /////////////////////////////////////////////
  {
    tet_infoline("resize test on MaskEffect");
    Control source = Control::New();
    source.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.0f));
    source.SetBackgroundColor(Vector4(1.0f, 1.0f, 1.0f, 0.5f));
    scene.Add(source);

    MaskEffect effect = MaskEffect::New(source);
    effect.SetTargetMaskOnce(true);
    effect.SetSourceMaskOnce(true);
    control.SetRenderEffect(effect);

    DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);
    tet_infoline("size zero owner control's effect is not activated.");

    control.SetProperty(Actor::Property::SIZE, Vector2(30.0f, 30.0f));

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(3u, taskList.GetTaskCount(), TEST_LOCATION);
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION); // Uses cache renderer

    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_WIDTH), 30.0f, TEST_LOCATION);
    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_HEIGHT), 30.0f, TEST_LOCATION);
    tet_infoline("Mask effect activated.\n");

    application.SendNotification();
    application.Render();
    application.SendNotification();
    application.Render();

    // DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION); ///< TODO : How can we check the task stopped?
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION); // Uses cache renderer
    tet_infoline("Mask effect once done. RenderTask removed.\n");

    control.SetProperty(Actor::Property::SIZE, Vector2(10.0f, 10.0f));

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(3u, taskList.GetTaskCount(), TEST_LOCATION);
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION); // Uses cache renderer

    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_WIDTH), 10.0f, TEST_LOCATION);
    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_HEIGHT), 10.0f, TEST_LOCATION);
    tet_infoline("Mask effect refreshed.\n");

    application.SendNotification();
    application.Render();
    application.SendNotification();
    application.Render();

    // DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION); ///< TODO : How can we check the task stopped?
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION); // Uses cache renderer
    tet_infoline("Mask effect once done. RenderTask removed.\n");

    control.SetProperty(Actor::Property::SIZE, Vector2(0.0f, 0.0f));

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_WIDTH), 0.0f, TEST_LOCATION);
    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_HEIGHT), 0.0f, TEST_LOCATION);
    tet_infoline("Mask effect deactivated.\n");

    source.Unparent();
  }

  END_TEST;
}

int UtcDaliRenderEffectResize02(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliRenderEffectResize02 - Parent size changed if child use FILL_TO_PARENT");

  Dali::Integration::Scene scene  = application.GetScene();
  Control                  parent = Control::New();
  parent.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  scene.Add(parent);

  Control control = Control::New();
  control.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  DevelActor::SetResizePolicy(control, ResizePolicy::FILL_TO_PARENT, Dimension::ALL_DIMENSIONS);
  parent.Add(control);

  RenderTaskList taskList = scene.GetRenderTaskList();
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
  uint32_t count = control.GetRendererCount();
  DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

  ////////////////////////////////////////////
  {
    tet_infoline("resize test on BackgroundBlurEffect");

    BackgroundBlurEffect effect = BackgroundBlurEffect::New();
    effect.SetBlurOnce(true);
    control.SetRenderEffect(effect);

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);
    tet_infoline("size zero owner control's effect is not activated.");

    parent.SetProperty(Actor::Property::SIZE, Vector2(30.0f, 30.0f));

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(5u, taskList.GetTaskCount(), TEST_LOCATION);
    DALI_TEST_EQUALS(count + 1, control.GetRendererCount(), TEST_LOCATION);

    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_WIDTH), 30.0f, TEST_LOCATION);
    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_HEIGHT), 30.0f, TEST_LOCATION);
    tet_infoline("Background blur effect activated.\n");

    application.SendNotification();
    application.Render();
    application.SendNotification();
    application.Render();

    // DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION); ///< TODO : How can we check the task stopped?
    DALI_TEST_EQUALS(count + 1, control.GetRendererCount(), TEST_LOCATION);
    tet_infoline("Background blur effect once done. RenderTask removed.\n");

    parent.SetProperty(Actor::Property::SIZE, Vector2(10.0f, 10.0f));

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_WIDTH), 10.0f, TEST_LOCATION);
    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_HEIGHT), 10.0f, TEST_LOCATION);
    tet_infoline("Background blur effect refreshed.\n");

    DALI_TEST_EQUALS(5u, taskList.GetTaskCount(), TEST_LOCATION);
    DALI_TEST_EQUALS(count + 1, control.GetRendererCount(), TEST_LOCATION);

    application.SendNotification();
    application.Render();
    application.SendNotification();
    application.Render();

    // DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION); ///< TODO : How can we check the task stopped?
    DALI_TEST_EQUALS(count + 1, control.GetRendererCount(), TEST_LOCATION);
    tet_infoline("Background blur effect once done. RenderTask removed.\n");

    parent.SetProperty(Actor::Property::SIZE, Vector2(0.0f, 0.0f));

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_WIDTH), 0.0f, TEST_LOCATION);
    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_HEIGHT), 0.0f, TEST_LOCATION);
    tet_infoline("Background blur effect deactivated.\n");
  }
  /////////////////////////////////////////////
  {
    tet_infoline("resize test on GaussianBlurEffect");
    GaussianBlurEffect effect = GaussianBlurEffect::New(20u);
    effect.SetBlurOnce(true);
    control.SetRenderEffect(effect);

    DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);
    tet_infoline("size zero owner control's effect is not activated.");

    parent.SetProperty(Actor::Property::SIZE, Vector2(30.0f, 30.0f));

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(5u, taskList.GetTaskCount(), TEST_LOCATION);
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION); // Uses cache renderer

    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_WIDTH), 30.0f, TEST_LOCATION);
    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_HEIGHT), 30.0f, TEST_LOCATION);
    tet_infoline("Blur effect activated.\n");

    application.SendNotification();
    application.Render();
    application.SendNotification();
    application.Render();

    // DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION); ///< TODO : How can we check the task stopped?
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION); // Uses cache renderer
    tet_infoline("Blur effect once done. RenderTask removed.\n");

    DALI_TEST_EQUALS(effect.GetBlurRadius(), 20u, TEST_LOCATION);

    parent.SetProperty(Actor::Property::SIZE, Vector2(10.0f, 10.0f));

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(5u, taskList.GetTaskCount(), TEST_LOCATION);
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION); // Uses cache renderer

    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_WIDTH), 10.0f, TEST_LOCATION);
    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_HEIGHT), 10.0f, TEST_LOCATION);
    tet_infoline("Blur effect refreshed.\n");

    application.SendNotification();
    application.Render();
    application.SendNotification();
    application.Render();

    // DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION); ///< TODO : How can we check the task stopped?
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION); // Uses cache renderer
    tet_infoline("Blur effect once done. RenderTask removed.\n");

    parent.SetProperty(Actor::Property::SIZE, Vector2(0.0f, 0.0f));

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_WIDTH), 0.0f, TEST_LOCATION);
    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_HEIGHT), 0.0f, TEST_LOCATION);
    tet_infoline("Blur effect deactivated.\n");
  }
  /////////////////////////////////////////////
  {
    tet_infoline("resize test on MaskEffect");
    Control source = Control::New();
    source.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.0f));
    source.SetBackgroundColor(Vector4(1.0f, 1.0f, 1.0f, 0.5f));
    scene.Add(source);

    MaskEffect effect = MaskEffect::New(source);
    effect.SetTargetMaskOnce(true);
    effect.SetSourceMaskOnce(true);
    control.SetRenderEffect(effect);

    DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);
    tet_infoline("size zero owner control's effect is not activated.");

    parent.SetProperty(Actor::Property::SIZE, Vector2(30.0f, 30.0f));

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(3u, taskList.GetTaskCount(), TEST_LOCATION);
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION); // Uses cache renderer

    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_WIDTH), 30.0f, TEST_LOCATION);
    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_HEIGHT), 30.0f, TEST_LOCATION);
    tet_infoline("Mask effect activated.\n");

    application.SendNotification();
    application.Render();
    application.SendNotification();
    application.Render();

    // DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION); ///< TODO : How can we check the task stopped?
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION); // Uses cache renderer
    tet_infoline("Mask effect once done. RenderTask removed.\n");

    parent.SetProperty(Actor::Property::SIZE, Vector2(10.0f, 10.0f));

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(3u, taskList.GetTaskCount(), TEST_LOCATION);
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION); // Uses cache renderer

    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_WIDTH), 10.0f, TEST_LOCATION);
    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_HEIGHT), 10.0f, TEST_LOCATION);
    tet_infoline("Mask effect refreshed.\n");

    application.SendNotification();
    application.Render();
    application.SendNotification();
    application.Render();

    // DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION); ///< TODO : How can we check the task stopped?
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION); // Uses cache renderer
    tet_infoline("Mask effect once done. RenderTask removed.\n");

    parent.SetProperty(Actor::Property::SIZE, Vector2(0.0f, 0.0f));

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
    DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_WIDTH), 0.0f, TEST_LOCATION);
    DALI_TEST_EQUALS(control.GetProperty<float>(Actor::Property::SIZE_HEIGHT), 0.0f, TEST_LOCATION);
    tet_infoline("Mask effect deactivated.\n");

    source.Unparent();
  }

  END_TEST;
}

int UtcDaliRenderEffectSynchronizeControlCornerRadius(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliRenderEffectSynchronizeBackgroundCornerRadius");

  Dali::Integration::Scene scene = application.GetScene();

  Property::Map blackDimmerMap;
  blackDimmerMap.Insert(Toolkit::Visual::Property::TYPE, Toolkit::Visual::COLOR);
  blackDimmerMap.Insert(Toolkit::Visual::Property::MIX_COLOR, Color::BLACK);
  blackDimmerMap.Insert(Toolkit::Visual::Property::OPACITY, 0.2f);
  blackDimmerMap.Insert(Toolkit::DevelVisual::Property::CORNER_RADIUS, 0.20f);
  blackDimmerMap.Insert(Toolkit::DevelVisual::Property::CORNER_RADIUS_POLICY, Visual::Transform::Policy::Type::RELATIVE);
  blackDimmerMap.Insert(Toolkit::DevelVisual::Property::CORNER_SQUARENESS, 0.3f);
  RenderEffect effect = BackgroundBlurEffect::New(40);

  Control control = Control::New();
  DALI_TEST_CHECK(control.GetRendererCount() == 0u);
  control.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));
  control.SetProperty(Toolkit::DevelControl::Property::CORNER_RADIUS, Vector4(30.0f, 30.0f, 30.0f, 30.0f));
  control.SetProperty(Toolkit::DevelControl::Property::CORNER_RADIUS_POLICY, Visual::Transform::Policy::Type::ABSOLUTE);
  control.SetProperty(Toolkit::DevelControl::Property::CORNER_SQUARENESS, Vector4(0.7f, 0.7f, 0.7f, 0.7f));
  scene.Add(control);

  control.SetProperty(Toolkit::Control::Property::BACKGROUND, blackDimmerMap);
  DALI_TEST_CHECK(control.GetRendererCount() == 1u);
  control.SetRenderEffect(effect);
  DALI_TEST_CHECK(control.GetRendererCount() == 2u);

  Renderer renderer = control.GetRendererAt(1u);
  Vector4  radius   = Vector4::ZERO;
  renderer.GetProperty(renderer.GetPropertyIndex(Dali::String("uCornerRadius"))).Get(radius);

  Vector4 squreness = Vector4::ZERO;
  renderer.GetProperty(renderer.GetPropertyIndex(Dali::String("uCornerSquareness"))).Get(squreness);

  Toolkit::Visual::Transform::Policy::Type policy;
  renderer.GetProperty(renderer.GetPropertyIndex(Dali::String("uCornerRadiusPolicy"))).Get(policy);
  DALI_TEST_CHECK(policy == Visual::Transform::Policy::Type::ABSOLUTE);

  DALI_TEST_CHECK(radius.x == 30.0f);
  DALI_TEST_CHECK(radius.y == 30.0f);
  DALI_TEST_CHECK(radius.z == 30.0f);
  DALI_TEST_CHECK(radius.w == 30.0f);

  DALI_TEST_CHECK(squreness.x == 0.7f);
  DALI_TEST_CHECK(squreness.y == 0.7f);
  DALI_TEST_CHECK(squreness.z == 0.7f);
  DALI_TEST_CHECK(squreness.w == 0.7f);

  END_TEST;
}

int UtcDaliRenderEffectInvalidTargetSize(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliRenderEffectInvalidTargetSize");

  Dali::Integration::Scene scene          = application.GetScene();
  const uint32_t           maxTextureSize = Dali::GetMaxTextureSize();

  Control control = Control::New();
  control.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control.SetProperty(Actor::Property::SIZE_WIDTH, maxTextureSize + 1000.0f);
  control.SetProperty(Actor::Property::SIZE_HEIGHT, maxTextureSize + 1000.0f);
  scene.Add(control);
  control.SetRenderEffect(BackgroundBlurEffect::New(40));

  application.SendNotification();
  application.Render();
  DALI_TEST_CHECK(true); // no error

  control.SetProperty(Actor::Property::SIZE_WIDTH, -10.0f);
  control.SetProperty(Actor::Property::SIZE_HEIGHT, -10.0f);

  application.SendNotification();
  application.Render();
  DALI_TEST_CHECK(true); // no error

  END_TEST;
}

int UtcDaliRenderEffectControlSceneOnAndSceneOff01(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliRenderEffectControlSceneOnAndSceneOff01");

  Dali::Integration::Scene scene = application.GetScene();

  Control control = Control::New();
  control.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));

  uint32_t count = control.GetRendererCount();

  // Add render effect during scene off.
  control.SetRenderEffect(BackgroundBlurEffect::New());

  RenderTaskList taskList = scene.GetRenderTaskList();

  // Still render effect is not activated.
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

  scene.Add(control);
  // Render effect activated.
  DALI_TEST_EQUALS(4u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count + 1, control.GetRendererCount(), TEST_LOCATION);

  // Render effect deactivated.
  control.Unparent();
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

  scene.Add(control);
  // Render effect activated.
  DALI_TEST_EQUALS(4u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count + 1, control.GetRendererCount(), TEST_LOCATION);

  // Render effect deactivated.
  control.Unparent();
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

  control.ClearRenderEffect();
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

  scene.Add(control);
  // Render effect not activated.
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

  END_TEST;
}

int UtcDaliRenderEffectControlSceneOnAndSceneOff02(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliRenderEffectControlSceneOnAndSceneOff02");

  Dali::Integration::Scene scene = application.GetScene();

  Control control = Control::New();
  control.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));

  uint32_t count = control.GetRendererCount();
  scene.Add(control);

  // Add render effect during scene on.
  control.SetRenderEffect(BackgroundBlurEffect::New());

  RenderTaskList taskList = scene.GetRenderTaskList();

  // Render effect activated.
  DALI_TEST_EQUALS(4u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count + 1, control.GetRendererCount(), TEST_LOCATION);

  // Render effect deactivated.
  control.Unparent();
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

  scene.Add(control);
  // Render effect activated.
  DALI_TEST_EQUALS(4u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count + 1, control.GetRendererCount(), TEST_LOCATION);

  // Render effect deactivated.
  control.Unparent();
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

  control.ClearRenderEffect();
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

  scene.Add(control);
  // Render effect not activated.
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

  END_TEST;
}

int UtcDaliRenderEffectControlVisiblityChanged01(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliRenderEffectControlVisiblityChanged01");

  Dali::Integration::Scene scene = application.GetScene();

  Control control = Control::New();
  control.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));

  uint32_t count = control.GetRendererCount();
  scene.Add(control);

  // Add render effect during invisible.
  control.SetProperty(Actor::Property::VISIBLE, false);
  control.SetRenderEffect(BackgroundBlurEffect::New());

  RenderTaskList taskList = scene.GetRenderTaskList();

  // Still render effect is not activated.
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

  // Render effect activated.
  control.SetProperty(Actor::Property::VISIBLE, true);
  DALI_TEST_EQUALS(4u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count + 1, control.GetRendererCount(), TEST_LOCATION);

  // Render effect deactivated.
  control.SetProperty(Actor::Property::VISIBLE, false);
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

  // Render effect deactivated.
  control.Unparent();
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

  // Render effect still deactivated.
  control.SetProperty(Actor::Property::VISIBLE, true);
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

  // Render effect activated.
  scene.Add(control);
  DALI_TEST_EQUALS(4u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count + 1, control.GetRendererCount(), TEST_LOCATION);

  // Render effect deactivated.
  control.SetProperty(Actor::Property::VISIBLE, false);
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

  control.ClearRenderEffect();
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

  control.SetProperty(Actor::Property::VISIBLE, true);
  // Render effect not activated.
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

  END_TEST;
}

int UtcDaliRenderEffectControlVisiblityChanged02(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliRenderEffectControlVisiblityChanged02");

  Dali::Integration::Scene scene = application.GetScene();

  Control control = Control::New();
  control.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));

  uint32_t count = control.GetRendererCount();
  scene.Add(control);

  // Add render effect during scene on.
  control.SetRenderEffect(BackgroundBlurEffect::New());

  RenderTaskList taskList = scene.GetRenderTaskList();

  // Render effect activated.
  DALI_TEST_EQUALS(4u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count + 1, control.GetRendererCount(), TEST_LOCATION);

  // Render effect deactivated.
  control.SetProperty(Actor::Property::VISIBLE, false);
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

  control.SetProperty(Actor::Property::VISIBLE, true);
  // Render effect activated.
  DALI_TEST_EQUALS(4u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count + 1, control.GetRendererCount(), TEST_LOCATION);

  // Render effect deactivated.
  control.SetProperty(Actor::Property::VISIBLE, false);
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

  control.ClearRenderEffect();
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

  control.SetProperty(Actor::Property::VISIBLE, true);
  // Render effect not activated.
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(count, control.GetRendererCount(), TEST_LOCATION);

  END_TEST;
}

int UtcDaliRenderEffectRenderTaskOrdering(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliRenderEffectRenderTaskOrdering");

  Dali::Integration::Scene scene    = application.GetScene();
  RenderTaskList           taskList = scene.GetRenderTaskList();

  Control control1 = Control::New();
  control1.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control1.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));

  tet_printf("render task cnt : %d\n", taskList.GetTaskCount());

  // Add render effect during scene on.
  control1.SetRenderEffect(BackgroundBlurEffect::New());

  tet_printf("render task cnt after set : %d\n", taskList.GetTaskCount());
  DALI_TEST_EQUALS(1, taskList.GetTaskCount(), TEST_LOCATION);

  scene.Add(control1);

  tet_printf("render task cnt after add : %d\n", taskList.GetTaskCount());
  DALI_TEST_EQUALS(4, taskList.GetTaskCount(), TEST_LOCATION);

  Dali::RenderTask sourceTaskControl1         = taskList.GetTask(taskList.GetTaskCount() - 3);
  Dali::RenderTask horizontalBlurTaskControl1 = taskList.GetTask(taskList.GetTaskCount() - 2);
  Dali::RenderTask verticalBlurTaskControl1   = taskList.GetTask(taskList.GetTaskCount() - 1);

  tet_printf("order : %d\n", sourceTaskControl1.GetOrderIndex());
  tet_printf("order : %d\n", horizontalBlurTaskControl1.GetOrderIndex());
  tet_printf("order : %d\n", verticalBlurTaskControl1.GetOrderIndex());

  DALI_TEST_EQUALS(0, sourceTaskControl1.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(0, horizontalBlurTaskControl1.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(0, verticalBlurTaskControl1.GetOrderIndex(), TEST_LOCATION);

  application.SendNotification();

  tet_printf("order af : %d\n", sourceTaskControl1.GetOrderIndex());
  tet_printf("order af : %d\n", horizontalBlurTaskControl1.GetOrderIndex());
  tet_printf("order af : %d\n", verticalBlurTaskControl1.GetOrderIndex());

  DALI_TEST_EQUALS(INT32_MIN, sourceTaskControl1.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(INT32_MIN + 1, horizontalBlurTaskControl1.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(INT32_MIN + 2, verticalBlurTaskControl1.GetOrderIndex(), TEST_LOCATION);

  Control control2 = Control::New();
  control2.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control2.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));

  tet_printf("render task cnt : %d\n", taskList.GetTaskCount());

  // Add render effect during scene on.
  control2.SetRenderEffect(BackgroundBlurEffect::New());

  tet_printf("render task cnt after set : %d\n", taskList.GetTaskCount());

  scene.Add(control2);

  DALI_TEST_EQUALS(7, taskList.GetTaskCount(), TEST_LOCATION);

  tet_printf("render task cnt after add : %d\n", taskList.GetTaskCount());

  Dali::RenderTask sourceTaskControl2         = taskList.GetTask(taskList.GetTaskCount() - 3);
  Dali::RenderTask horizontalBlurTaskControl2 = taskList.GetTask(taskList.GetTaskCount() - 2);
  Dali::RenderTask verticalBlurTaskControl2   = taskList.GetTask(taskList.GetTaskCount() - 1);

  tet_printf("order after1 : %d\n", sourceTaskControl1.GetOrderIndex());
  tet_printf("order after1 : %d\n", horizontalBlurTaskControl1.GetOrderIndex());
  tet_printf("order after1 : %d\n", verticalBlurTaskControl1.GetOrderIndex());

  tet_printf("order after1 : %d\n", sourceTaskControl2.GetOrderIndex());
  tet_printf("order after1 : %d\n", horizontalBlurTaskControl2.GetOrderIndex());
  tet_printf("order after1 : %d\n", verticalBlurTaskControl2.GetOrderIndex());

  DALI_TEST_EQUALS(0, sourceTaskControl2.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(0, horizontalBlurTaskControl2.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(0, verticalBlurTaskControl2.GetOrderIndex(), TEST_LOCATION);

  application.SendNotification();

  tet_printf("order after2 : %d\n", sourceTaskControl1.GetOrderIndex());
  tet_printf("order after2 : %d\n", horizontalBlurTaskControl1.GetOrderIndex());
  tet_printf("order after2 : %d\n", verticalBlurTaskControl1.GetOrderIndex());

  tet_printf("order after2 : %d\n", sourceTaskControl2.GetOrderIndex());
  tet_printf("order after2 : %d\n", horizontalBlurTaskControl2.GetOrderIndex());
  tet_printf("order after2 : %d\n", verticalBlurTaskControl2.GetOrderIndex());

  DALI_TEST_EQUALS(INT32_MIN, sourceTaskControl1.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(INT32_MIN + 1, horizontalBlurTaskControl1.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(INT32_MIN + 2, verticalBlurTaskControl1.GetOrderIndex(), TEST_LOCATION);

  DALI_TEST_EQUALS(INT32_MIN + 3, sourceTaskControl2.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(INT32_MIN + 4, horizontalBlurTaskControl2.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(INT32_MIN + 5, verticalBlurTaskControl2.GetOrderIndex(), TEST_LOCATION);

  control2.Add(control1);

  sourceTaskControl1         = taskList.GetTask(taskList.GetTaskCount() - 3);
  horizontalBlurTaskControl1 = taskList.GetTask(taskList.GetTaskCount() - 2);
  verticalBlurTaskControl1   = taskList.GetTask(taskList.GetTaskCount() - 1);

  tet_printf("order after3 : %d\n", sourceTaskControl1.GetOrderIndex());
  tet_printf("order after3 : %d\n", horizontalBlurTaskControl1.GetOrderIndex());
  tet_printf("order after3 : %d\n", verticalBlurTaskControl1.GetOrderIndex());

  tet_printf("order after3 : %d\n", sourceTaskControl2.GetOrderIndex());
  tet_printf("order after3 : %d\n", horizontalBlurTaskControl2.GetOrderIndex());
  tet_printf("order after3 : %d\n", verticalBlurTaskControl2.GetOrderIndex());

  DALI_TEST_EQUALS(0, sourceTaskControl1.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(0, horizontalBlurTaskControl1.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(0, verticalBlurTaskControl1.GetOrderIndex(), TEST_LOCATION);

  DALI_TEST_EQUALS(INT32_MIN + 3, sourceTaskControl2.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(INT32_MIN + 4, horizontalBlurTaskControl2.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(INT32_MIN + 5, verticalBlurTaskControl2.GetOrderIndex(), TEST_LOCATION);

  application.SendNotification();

  tet_printf("order after4 : %d\n", sourceTaskControl1.GetOrderIndex());
  tet_printf("order after4 : %d\n", horizontalBlurTaskControl1.GetOrderIndex());
  tet_printf("order after4 : %d\n", verticalBlurTaskControl1.GetOrderIndex());

  tet_printf("order after4 : %d\n", sourceTaskControl2.GetOrderIndex());
  tet_printf("order after4 : %d\n", horizontalBlurTaskControl2.GetOrderIndex());
  tet_printf("order after4 : %d\n", verticalBlurTaskControl2.GetOrderIndex());

  DALI_TEST_EQUALS(INT32_MIN + 3, sourceTaskControl1.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(INT32_MIN + 4, horizontalBlurTaskControl1.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(INT32_MIN + 5, verticalBlurTaskControl1.GetOrderIndex(), TEST_LOCATION);

  DALI_TEST_EQUALS(INT32_MIN, sourceTaskControl2.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(INT32_MIN + 1, horizontalBlurTaskControl2.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(INT32_MIN + 2, verticalBlurTaskControl2.GetOrderIndex(), TEST_LOCATION);

  control1.SetProperty(Actor::Property::VISIBLE, false);
  control2.Unparent();

  tet_printf("render task cnt after unparent : %d\n", taskList.GetTaskCount());

  // The order index is not defined now.
  tet_printf("order after5 : %d\n", sourceTaskControl1.GetOrderIndex());
  tet_printf("order after5 : %d\n", horizontalBlurTaskControl1.GetOrderIndex());
  tet_printf("order after5 : %d\n", verticalBlurTaskControl1.GetOrderIndex());

  tet_printf("order after5 : %d\n", sourceTaskControl2.GetOrderIndex());
  tet_printf("order after5 : %d\n", horizontalBlurTaskControl2.GetOrderIndex());
  tet_printf("order after5 : %d\n", verticalBlurTaskControl2.GetOrderIndex());

  application.SendNotification();

  tet_printf("order after6 : %d\n", sourceTaskControl1.GetOrderIndex());
  tet_printf("order after6 : %d\n", horizontalBlurTaskControl1.GetOrderIndex());
  tet_printf("order after6 : %d\n", verticalBlurTaskControl1.GetOrderIndex());

  tet_printf("order after6 : %d\n", sourceTaskControl2.GetOrderIndex());
  tet_printf("order after6 : %d\n", horizontalBlurTaskControl2.GetOrderIndex());
  tet_printf("order after6 : %d\n", verticalBlurTaskControl2.GetOrderIndex());

  scene.Add(control2);

  tet_printf("render task cnt after re-add : %d\n", taskList.GetTaskCount());

  sourceTaskControl2         = taskList.GetTask(taskList.GetTaskCount() - 3);
  horizontalBlurTaskControl2 = taskList.GetTask(taskList.GetTaskCount() - 2);
  verticalBlurTaskControl2   = taskList.GetTask(taskList.GetTaskCount() - 1);

  tet_printf("order after7 : %d\n", sourceTaskControl1.GetOrderIndex());
  tet_printf("order after7 : %d\n", horizontalBlurTaskControl1.GetOrderIndex());
  tet_printf("order after7 : %d\n", verticalBlurTaskControl1.GetOrderIndex());

  tet_printf("order after7 : %d\n", sourceTaskControl2.GetOrderIndex());
  tet_printf("order after7 : %d\n", horizontalBlurTaskControl2.GetOrderIndex());
  tet_printf("order after7 : %d\n", verticalBlurTaskControl2.GetOrderIndex());

  DALI_TEST_EQUALS(0, sourceTaskControl2.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(0, horizontalBlurTaskControl2.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(0, verticalBlurTaskControl2.GetOrderIndex(), TEST_LOCATION);

  application.SendNotification();

  tet_printf("order after8 : %d\n", sourceTaskControl1.GetOrderIndex());
  tet_printf("order after8 : %d\n", horizontalBlurTaskControl1.GetOrderIndex());
  tet_printf("order after8 : %d\n", verticalBlurTaskControl1.GetOrderIndex());

  tet_printf("order after8 : %d\n", sourceTaskControl2.GetOrderIndex());
  tet_printf("order after8 : %d\n", horizontalBlurTaskControl2.GetOrderIndex());
  tet_printf("order after8 : %d\n", verticalBlurTaskControl2.GetOrderIndex());

  DALI_TEST_EQUALS(INT32_MIN, sourceTaskControl2.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(INT32_MIN + 1, horizontalBlurTaskControl2.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(INT32_MIN + 2, verticalBlurTaskControl2.GetOrderIndex(), TEST_LOCATION);

  control1.SetProperty(Actor::Property::VISIBLE, true);

  tet_printf("render task cnt after change visible : %d\n", taskList.GetTaskCount());

  sourceTaskControl1         = taskList.GetTask(taskList.GetTaskCount() - 3);
  horizontalBlurTaskControl1 = taskList.GetTask(taskList.GetTaskCount() - 2);
  verticalBlurTaskControl1   = taskList.GetTask(taskList.GetTaskCount() - 1);

  tet_printf("order after9 : %d\n", sourceTaskControl1.GetOrderIndex());
  tet_printf("order after9 : %d\n", horizontalBlurTaskControl1.GetOrderIndex());
  tet_printf("order after9 : %d\n", verticalBlurTaskControl1.GetOrderIndex());

  tet_printf("order after9 : %d\n", sourceTaskControl2.GetOrderIndex());
  tet_printf("order after9 : %d\n", horizontalBlurTaskControl2.GetOrderIndex());
  tet_printf("order after9 : %d\n", verticalBlurTaskControl2.GetOrderIndex());

  DALI_TEST_EQUALS(0, sourceTaskControl1.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(0, horizontalBlurTaskControl1.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(0, verticalBlurTaskControl1.GetOrderIndex(), TEST_LOCATION);

  DALI_TEST_EQUALS(INT32_MIN, sourceTaskControl2.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(INT32_MIN + 1, horizontalBlurTaskControl2.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(INT32_MIN + 2, verticalBlurTaskControl2.GetOrderIndex(), TEST_LOCATION);

  application.SendNotification();

  tet_printf("order after10 : %d\n", sourceTaskControl1.GetOrderIndex());
  tet_printf("order after10 : %d\n", horizontalBlurTaskControl1.GetOrderIndex());
  tet_printf("order after10 : %d\n", verticalBlurTaskControl1.GetOrderIndex());

  tet_printf("order after10 : %d\n", sourceTaskControl2.GetOrderIndex());
  tet_printf("order after10 : %d\n", horizontalBlurTaskControl2.GetOrderIndex());
  tet_printf("order after10 : %d\n", verticalBlurTaskControl2.GetOrderIndex());

  DALI_TEST_EQUALS(INT32_MIN + 3, sourceTaskControl1.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(INT32_MIN + 4, horizontalBlurTaskControl1.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(INT32_MIN + 5, verticalBlurTaskControl1.GetOrderIndex(), TEST_LOCATION);

  DALI_TEST_EQUALS(INT32_MIN, sourceTaskControl2.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(INT32_MIN + 1, horizontalBlurTaskControl2.GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(INT32_MIN + 2, verticalBlurTaskControl2.GetOrderIndex(), TEST_LOCATION);

  END_TEST;
}

int UtcDaliRenderEffectReInitialize(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliRenderEffectReInitialize");

  Dali::Integration::Scene scene = application.GetScene();

  Control control = Control::New();
  control.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));

  scene.Add(control);

  // Add render effect during scene on.
  control.SetRenderEffect(BackgroundBlurEffect::New());

  application.SendNotification();

  RenderTaskList taskList = scene.GetRenderTaskList();

  // Render effect activated.
  DALI_TEST_EQUALS(4u, taskList.GetTaskCount(), TEST_LOCATION);
  tet_printf("order : %d\n", taskList.GetTask(taskList.GetTaskCount() - 1).GetOrderIndex());
  DALI_TEST_EQUALS(INT32_MIN + 2, taskList.GetTask(taskList.GetTaskCount() - 1).GetOrderIndex(), TEST_LOCATION);

  BackgroundBlurEffect effect = BackgroundBlurEffect::New(40u);
  control.SetRenderEffect(effect);
  DALI_TEST_EQUALS(effect.GetBlurRadius(), 40u, TEST_LOCATION);

  application.SendNotification();

  // Render effect activated.
  DALI_TEST_EQUALS(4u, taskList.GetTaskCount(), TEST_LOCATION);
  tet_printf("order : %d\n", taskList.GetTask(taskList.GetTaskCount() - 1).GetOrderIndex());
  DALI_TEST_EQUALS(INT32_MIN + 2, taskList.GetTask(taskList.GetTaskCount() - 1).GetOrderIndex(), TEST_LOCATION);

  effect.SetBlurRadius(20u);
  application.SendNotification();

  // Render effect activated.
  DALI_TEST_EQUALS(4u, taskList.GetTaskCount(), TEST_LOCATION);
  tet_printf("order : %d\n", taskList.GetTask(taskList.GetTaskCount() - 1).GetOrderIndex());
  DALI_TEST_EQUALS(INT32_MIN + 2, taskList.GetTask(taskList.GetTaskCount() - 1).GetOrderIndex(), TEST_LOCATION);
  DALI_TEST_EQUALS(effect.GetBlurRadius(), 20u, TEST_LOCATION);

  effect.SetBlurRadius(0u); // invalid blur radius value(too small)
  application.SendNotification();

  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(effect.GetBlurRadius(), 0u, TEST_LOCATION);

  control.SetRenderEffect(GaussianBlurEffect::New(0u)); // invalid blur radius value(too small)
  application.SendNotification();

  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);
  DALI_TEST_EQUALS(effect.GetBlurRadius(), 0u, TEST_LOCATION);

  END_TEST;
}

namespace
{
void BlurRenderingFinishedCallback(void)
{
  tet_infoline("blur rendering finished signal emitted");
}
} // namespace

int UtcDaliBlurEffectBlurOnce(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliBlurEffectBlurOnce");

  Dali::Integration::Scene scene = application.GetScene();

  Control control = Control::New();
  control.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));

  scene.Add(control);

  {
    // Add render effect during scene on.
    BackgroundBlurEffect effect = BackgroundBlurEffect::New(20u);
    DALI_TEST_EQUALS(effect.GetBlurOnce(), false, TEST_LOCATION);

    effect.SetBlurOnce(true);
    effect.SetBlurOnce(true);
    effect.SetBlurOnce(false);
    effect.SetBlurOnce(false);
    effect.SetBlurOnce(true);
    effect.FinishedSignal().Connect(&application, &BlurRenderingFinishedCallback);
    control.SetRenderEffect(effect);
    DALI_TEST_EQUALS(effect.GetBlurOnce(), true, TEST_LOCATION);

    application.SendNotification();
    application.Render();
    application.SendNotification();
    application.Render();
    application.SendNotification();
    application.Render();

    RenderTaskList taskList = scene.GetRenderTaskList();

    // Render effect activated.
    DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);

    effect.SetBlurOnce(false);
    effect.SetBlurOnce(false);
    effect.SetBlurOnce(true);
    effect.SetBlurOnce(true);
    effect.SetBlurOnce(false);
    DALI_TEST_EQUALS(effect.GetBlurOnce(), false, TEST_LOCATION);

    application.SendNotification(); // reordering render tasks

    DALI_TEST_EQUALS(4u, taskList.GetTaskCount(), TEST_LOCATION);
    tet_printf("order : %d\n", taskList.GetTask(taskList.GetTaskCount() - 1).GetOrderIndex());
    DALI_TEST_EQUALS(INT32_MIN + 2, taskList.GetTask(taskList.GetTaskCount() - 1).GetOrderIndex(), TEST_LOCATION);
  }
  {
    // Add render effect during scene on.
    control.SetProperty(Actor::Property::SIZE, Vector2(100.0f, 100.0f));
    GaussianBlurEffect effect = GaussianBlurEffect::New(20u);
    effect.SetBlurDownscaleFactor(0.25f);
    DALI_TEST_EQUALS(effect.GetBlurOnce(), false, TEST_LOCATION);

    effect.SetBlurOnce(true);
    effect.SetBlurOnce(true);
    effect.SetBlurOnce(false);
    effect.SetBlurOnce(false);
    effect.SetBlurOnce(true);
    effect.FinishedSignal().Connect(&application, &BlurRenderingFinishedCallback);
    control.SetRenderEffect(effect);
    DALI_TEST_EQUALS(effect.GetBlurOnce(), true, TEST_LOCATION);

    application.SendNotification();
    application.Render();
    application.SendNotification();
    application.Render();
    application.SendNotification();
    application.Render();

    RenderTaskList taskList = scene.GetRenderTaskList();

    // Only the empty source task remains as the exclusive-rendering marker.
    DALI_TEST_EQUALS(2u, taskList.GetTaskCount(), TEST_LOCATION);
    DALI_TEST_CHECK(!taskList.GetTask(1u).GetFrameBuffer());

    effect.Refresh();
    DALI_TEST_EQUALS(5u, taskList.GetTaskCount(), TEST_LOCATION);

    application.SendNotification();
    application.Render();
    application.SendNotification();
    application.Render();
    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(2u, taskList.GetTaskCount(), TEST_LOCATION);
    DALI_TEST_CHECK(!taskList.GetTask(1u).GetFrameBuffer());

    effect.SetBlurOnce(false);
    effect.SetBlurOnce(false);
    effect.SetBlurOnce(true);
    effect.SetBlurOnce(true);
    effect.SetBlurOnce(false);
    DALI_TEST_EQUALS(effect.GetBlurOnce(), false, TEST_LOCATION);

    DALI_TEST_EQUALS(5u, taskList.GetTaskCount(), TEST_LOCATION);
  }

  END_TEST;
}

int UtcDaliBlurEffectDownscaleFactor(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliBlurEffectDownscaleFactor");

  Dali::Integration::Scene scene = application.GetScene();

  Control control = Control::New();
  control.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));

  scene.Add(control);

  {
    tet_printf("test BackgroundBlurEffect\n");
    BackgroundBlurEffect effect = BackgroundBlurEffect::New(200);
    control.SetRenderEffect(effect);

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(effect.GetBlurDownscaleFactor(), 0.25f, TEST_LOCATION); // Default

    effect.Deactivate();
    effect.SetBlurDownscaleFactor(0.16f); // update while deactivated
    effect.Activate();
    DALI_TEST_EQUALS(effect.GetBlurDownscaleFactor(), 0.25f, TEST_LOCATION);
    DALI_TEST_EQUALS(effect.IsActivated(), true, TEST_LOCATION);

    effect.SetBlurDownscaleFactor(0.5f); // update while activated
    DALI_TEST_EQUALS(effect.GetBlurDownscaleFactor(), 0.5f, TEST_LOCATION);

    effect.Refresh();
    DALI_TEST_EQUALS(effect.IsActivated(), true, TEST_LOCATION);

    effect.Deactivate();
    effect.Refresh();
    DALI_TEST_EQUALS(effect.IsActivated(), true, TEST_LOCATION);

    effect.Deactivate();
  }
  {
    tet_printf("test GaussianBlurEffect\n");
    GaussianBlurEffect effect = GaussianBlurEffect::New(200);
    control.SetRenderEffect(effect);

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(effect.GetBlurDownscaleFactor(), 0.25f, TEST_LOCATION); // Default

    effect.Deactivate();
    effect.SetBlurDownscaleFactor(0.16f); // update while deactivated
    effect.Activate();
    DALI_TEST_EQUALS(effect.GetBlurDownscaleFactor(), 0.25f, TEST_LOCATION);

    effect.SetBlurDownscaleFactor(0.5f); // update while activated
    DALI_TEST_EQUALS(effect.GetBlurDownscaleFactor(), 0.5f, TEST_LOCATION);

    effect.SetBlurRadius(30);
    effect.Deactivate();
  }

  control.SetProperty(Actor::Property::SIZE, Vector2(100.0f, 100.0f));

  {
    tet_printf("test BackgroundBlurEffect intermediate downsample task\n");
    BackgroundBlurEffect effect = BackgroundBlurEffect::New(40u);
    effect.SetBlurDownscaleFactor(0.25f);
    control.SetRenderEffect(effect);

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(effect.GetBlurDownscaleFactor(), 0.25f, TEST_LOCATION);
    DALI_TEST_EQUALS(5u, scene.GetRenderTaskList().GetTaskCount(), TEST_LOCATION);
    CheckTaskFrameBufferSize(scene.GetRenderTaskList().GetTask(1u), 50u, 50u);
    CheckTaskFrameBufferSize(scene.GetRenderTaskList().GetTask(2u), 25u, 25u);
    CheckTaskFrameBufferSize(scene.GetRenderTaskList().GetTask(3u), 25u, 25u);
    CheckTaskFrameBufferSize(scene.GetRenderTaskList().GetTask(4u), 25u, 25u);

    effect.Deactivate();
    application.SendNotification();
    application.Render();
    DALI_TEST_EQUALS(1u, scene.GetRenderTaskList().GetTaskCount(), TEST_LOCATION);
  }

  {
    tet_printf("test BackgroundBlurEffect without intermediate downsample task\n");
    BackgroundBlurEffect effect = BackgroundBlurEffect::New(40u);
    effect.SetBlurDownscaleFactor(0.5f);
    control.SetRenderEffect(effect);

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(effect.GetBlurDownscaleFactor(), 0.5f, TEST_LOCATION);
    DALI_TEST_EQUALS(4u, scene.GetRenderTaskList().GetTaskCount(), TEST_LOCATION);
    CheckTaskFrameBufferSize(scene.GetRenderTaskList().GetTask(1u), 50u, 50u);
    CheckTaskFrameBufferSize(scene.GetRenderTaskList().GetTask(2u), 50u, 50u);
    CheckTaskFrameBufferSize(scene.GetRenderTaskList().GetTask(3u), 50u, 50u);

    effect.Deactivate();
    application.SendNotification();
    application.Render();
    DALI_TEST_EQUALS(1u, scene.GetRenderTaskList().GetTaskCount(), TEST_LOCATION);
  }

  {
    tet_printf("test GaussianBlurEffect intermediate downsample task\n");
    GaussianBlurEffect effect = GaussianBlurEffect::New(40u);
    effect.SetBlurDownscaleFactor(0.25f);
    control.SetRenderEffect(effect);

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(effect.GetBlurDownscaleFactor(), 0.25f, TEST_LOCATION);
    DALI_TEST_EQUALS(5u, scene.GetRenderTaskList().GetTaskCount(), TEST_LOCATION);
    CheckTaskFrameBufferSize(scene.GetRenderTaskList().GetTask(1u), 50u, 50u);
    CheckTaskFrameBufferSize(scene.GetRenderTaskList().GetTask(2u), 25u, 25u);
    CheckTaskFrameBufferSize(scene.GetRenderTaskList().GetTask(3u), 25u, 25u);
    CheckTaskFrameBufferSize(scene.GetRenderTaskList().GetTask(4u), 25u, 25u);

    effect.Deactivate();
    application.SendNotification();
    application.Render();
    DALI_TEST_EQUALS(1u, scene.GetRenderTaskList().GetTaskCount(), TEST_LOCATION);
  }

  {
    tet_printf("test GaussianBlurEffect without intermediate downsample task\n");
    GaussianBlurEffect effect = GaussianBlurEffect::New(40u);
    effect.SetBlurDownscaleFactor(0.5f);
    control.SetRenderEffect(effect);

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(effect.GetBlurDownscaleFactor(), 0.5f, TEST_LOCATION);
    DALI_TEST_EQUALS(4u, scene.GetRenderTaskList().GetTaskCount(), TEST_LOCATION);
    CheckTaskFrameBufferSize(scene.GetRenderTaskList().GetTask(1u), 50u, 50u);
    CheckTaskFrameBufferSize(scene.GetRenderTaskList().GetTask(2u), 50u, 50u);
    CheckTaskFrameBufferSize(scene.GetRenderTaskList().GetTask(3u), 50u, 50u);

    effect.Deactivate();
  }

  END_TEST;
}

int UtcDaliMaskEffect(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliMaskEffect");

  Dali::Integration::Scene scene = application.GetScene();

  Control control = Control::New();
  control.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));

  scene.Add(control);

  Control maskControl = Control::New();
  control.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));
  // Add render effect during scene on.
  control.SetRenderEffect(MaskEffect::New(maskControl));

  // send notification.
  application.SendNotification();
  application.Render();

  RenderTaskList taskList = scene.GetRenderTaskList();

  control.SetProperty(Actor::Property::SIZE, Vector2(3.0f, 3.0f));

  // send notification twice to refresh.
  application.SendNotification();
  application.Render();
  application.SendNotification();
  application.Render();

  // Render effect activated.
  DALI_TEST_EQUALS(3u, taskList.GetTaskCount(), TEST_LOCATION);

  END_TEST;
}

int UtcDaliRenderEffectBlurStrengthAnimation(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliRenderEffectBlurStrengthAnimation");

  Dali::Integration::Scene scene = application.GetScene();

  Control control = Control::New();
  control.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control.SetProperty(Actor::Property::SIZE, Vector2(100.0f, 100.0f));
  scene.Add(control);

  uint32_t baseTaskCount = scene.GetRenderTaskList().GetTaskCount();
  auto     taskList      = scene.GetRenderTaskList();

  {
    BackgroundBlurEffect effect = BackgroundBlurEffect::New();
    control.SetRenderEffect(effect);

    float     durationSeconds = 0.05f;
    Animation animation       = Animation::New(durationSeconds);

    effect.AddBlurStrengthAnimation(animation, AlphaFunction::BuiltinFunction::EASE_IN, TimePeriod(0, durationSeconds), 0.0f, 1.0f);

    DALI_TEST_EQUALS(taskList.GetTaskCount(), baseTaskCount + DEFAULT_BLUR_RENDER_TASK_COUNT, TEST_LOCATION);
    uint32_t first = taskList.GetTaskCount() - DEFAULT_BLUR_RENDER_TASK_COUNT;
    CheckTaskFrameBufferSize(taskList.GetTask(first + 0u), 100u, 100u);
    CheckTaskFrameBufferSize(taskList.GetTask(first + 1u), 100u, 100u);
    CheckTaskFrameBufferSize(taskList.GetTask(first + 2u), 100u, 100u);

    animation.Play();
    application.SendNotification();
    application.Render(static_cast<unsigned int>(durationSeconds * 1000.0f) + 1u /*just beyond the animation duration*/);
    application.SendNotification();
    animation.Clear();
    DALI_TEST_EQUALS(effect.GetBlurOnce(), false, TEST_LOCATION);

    // Strength 1 restores the configured 0.25 downscale after the animation.
    DALI_TEST_EQUALS(taskList.GetTaskCount(), baseTaskCount + INTERMEDIATE_DOWNSAMPLE_RENDER_TASK_COUNT, TEST_LOCATION);
    first = taskList.GetTaskCount() - INTERMEDIATE_DOWNSAMPLE_RENDER_TASK_COUNT;
    CheckTaskFrameBufferSize(taskList.GetTask(first + 0u), 50u, 50u);
    CheckTaskFrameBufferSize(taskList.GetTask(first + 1u), 25u, 25u);
    CheckTaskFrameBufferSize(taskList.GetTask(first + 2u), 25u, 25u);
    CheckTaskFrameBufferSize(taskList.GetTask(first + 3u), 25u, 25u);

    Animation clearAnimation = Animation::New(durationSeconds);
    effect.AddBlurStrengthAnimation(clearAnimation, AlphaFunction::BuiltinFunction::EASE_IN,
                                    TimePeriod(0, durationSeconds), 1.0f, 0.0f);
    DALI_TEST_EQUALS(taskList.GetTaskCount(), baseTaskCount + DEFAULT_BLUR_RENDER_TASK_COUNT, TEST_LOCATION);
    clearAnimation.Play();
    application.SendNotification();
    application.Render(static_cast<unsigned int>(durationSeconds * 1000.0f) + 1u);
    application.SendNotification();
    clearAnimation.Clear();

    // Strength 0 is the original image, so the whole background-blur path is bypassed.
    DALI_TEST_EQUALS(taskList.GetTaskCount(), baseTaskCount, TEST_LOCATION);
    effect.Refresh();
    DALI_TEST_EQUALS(taskList.GetTaskCount(), baseTaskCount, TEST_LOCATION);

    Animation restoreAnimation = Animation::New(durationSeconds);
    effect.AddBlurStrengthAnimation(restoreAnimation, AlphaFunction::BuiltinFunction::EASE_IN,
                                    TimePeriod(0, durationSeconds), 0.0f, 1.0f);
    DALI_TEST_EQUALS(taskList.GetTaskCount(), baseTaskCount + DEFAULT_BLUR_RENDER_TASK_COUNT, TEST_LOCATION);
    restoreAnimation.Play();
    application.SendNotification();
    application.Render(static_cast<unsigned int>(durationSeconds * 1000.0f) + 1u);
    application.SendNotification();
    restoreAnimation.Clear();
    DALI_TEST_EQUALS(taskList.GetTaskCount(), baseTaskCount + INTERMEDIATE_DOWNSAMPLE_RENDER_TASK_COUNT, TEST_LOCATION);

    effect.SetBlurOnce(true);
    effect.AddBlurStrengthAnimation(animation, AlphaFunction::BuiltinFunction::EASE_IN, TimePeriod(0, durationSeconds), 0.0f, 1.0f);
    // animation will not be added but cannot check
    animation.Clear();
    DALI_TEST_EQUALS(effect.GetBlurOnce(), true, TEST_LOCATION);

    effect.SetBlurRadius(0u);
    effect.AddBlurStrengthAnimation(animation, AlphaFunction::BuiltinFunction::EASE_IN, TimePeriod(0, durationSeconds), 0.0f, 1.0f);
    // animation will not be added but cannot check
    animation.Clear();
  }

  {
    GaussianBlurEffect effect = GaussianBlurEffect::New();
    control.SetRenderEffect(effect);

    float     durationSeconds = 0.05f;
    Animation animation       = Animation::New(durationSeconds);

    effect.AddBlurStrengthAnimation(animation, AlphaFunction::BuiltinFunction::EASE_IN, TimePeriod(0, durationSeconds), 0.0f, 1.0f);

    DALI_TEST_EQUALS(taskList.GetTaskCount(), baseTaskCount + DEFAULT_BLUR_RENDER_TASK_COUNT, TEST_LOCATION);
    uint32_t first = taskList.GetTaskCount() - DEFAULT_BLUR_RENDER_TASK_COUNT;
    CheckTaskFrameBufferSize(taskList.GetTask(first + 0u), 100u, 100u);
    CheckTaskFrameBufferSize(taskList.GetTask(first + 1u), 100u, 100u);
    CheckTaskFrameBufferSize(taskList.GetTask(first + 2u), 100u, 100u);

    animation.Play();
    application.SendNotification();
    application.Render(static_cast<unsigned int>(durationSeconds * 1000.0f) + 1u /*just beyond the animation duration*/);
    application.SendNotification();
    animation.Clear();
    DALI_TEST_EQUALS(effect.GetBlurOnce(), false, TEST_LOCATION);

    // Strength 1 restores the configured 0.25 downscale after the animation.
    DALI_TEST_EQUALS(taskList.GetTaskCount(), baseTaskCount + INTERMEDIATE_DOWNSAMPLE_RENDER_TASK_COUNT, TEST_LOCATION);
    first = taskList.GetTaskCount() - INTERMEDIATE_DOWNSAMPLE_RENDER_TASK_COUNT;
    CheckTaskFrameBufferSize(taskList.GetTask(first + 0u), 50u, 50u);
    CheckTaskFrameBufferSize(taskList.GetTask(first + 1u), 25u, 25u);
    CheckTaskFrameBufferSize(taskList.GetTask(first + 2u), 25u, 25u);
    CheckTaskFrameBufferSize(taskList.GetTask(first + 3u), 25u, 25u);

    Animation clearAnimation = Animation::New(durationSeconds);
    effect.AddBlurStrengthAnimation(clearAnimation, AlphaFunction::BuiltinFunction::EASE_IN,
                                    TimePeriod(0, durationSeconds), 1.0f, 0.0f);
    DALI_TEST_EQUALS(taskList.GetTaskCount(), baseTaskCount + DEFAULT_BLUR_RENDER_TASK_COUNT, TEST_LOCATION);
    clearAnimation.Play();
    application.SendNotification();
    application.Render(static_cast<unsigned int>(durationSeconds * 1000.0f) + 1u);
    application.SendNotification();
    clearAnimation.Clear();

    // Strength 0 is the original image, so the whole gaussian-blur path is bypassed.
    DALI_TEST_EQUALS(taskList.GetTaskCount(), baseTaskCount, TEST_LOCATION);
    effect.Refresh();
    DALI_TEST_EQUALS(taskList.GetTaskCount(), baseTaskCount, TEST_LOCATION);

    Animation restoreAnimation = Animation::New(durationSeconds);
    effect.AddBlurStrengthAnimation(restoreAnimation, AlphaFunction::BuiltinFunction::EASE_IN,
                                    TimePeriod(0, durationSeconds), 0.0f, 1.0f);
    DALI_TEST_EQUALS(taskList.GetTaskCount(), baseTaskCount + DEFAULT_BLUR_RENDER_TASK_COUNT, TEST_LOCATION);
    restoreAnimation.Play();
    application.SendNotification();
    application.Render(static_cast<unsigned int>(durationSeconds * 1000.0f) + 1u);
    application.SendNotification();
    restoreAnimation.Clear();
    DALI_TEST_EQUALS(taskList.GetTaskCount(), baseTaskCount + INTERMEDIATE_DOWNSAMPLE_RENDER_TASK_COUNT, TEST_LOCATION);

    effect.SetBlurOnce(true);
    effect.AddBlurStrengthAnimation(animation, AlphaFunction::BuiltinFunction::EASE_IN, TimePeriod(0, durationSeconds), 0.0f, 1.0f);
    // animation will not be added but cannot check
    animation.Clear();
    DALI_TEST_EQUALS(effect.GetBlurOnce(), true, TEST_LOCATION);

    effect.SetBlurRadius(0u);
    effect.AddBlurStrengthAnimation(animation, AlphaFunction::BuiltinFunction::EASE_IN, TimePeriod(0, durationSeconds), 0.0f, 1.0f);
    // animation will not be added but cannot check
    animation.Clear();
  }

  END_TEST;
}

int UtcDaliMaskEffectScaleN(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliMaskEffect");

  Dali::Integration::Scene scene = application.GetScene();

  Control control = Control::New();
  control.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));

  scene.Add(control);

  Control maskControl = Control::New();
  control.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));

  // adjust to epsilon.
  control.SetRenderEffect(MaskEffect::New(maskControl, MaskEffect::MaskMode::ALPHA, Vector2(0.f, 0.f), Vector2(0.f, 0.f)));

  // send notification.
  application.SendNotification();
  application.Render();

  RenderTaskList taskList = scene.GetRenderTaskList();

  // Render effect activated.
  DALI_TEST_EQUALS(3u, taskList.GetTaskCount(), TEST_LOCATION);

  END_TEST;
}

int UtcDaliRenderEffectBlurOpacityAnimation(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliRenderEffectBlurOpacityAnimation");

  Dali::Integration::Scene scene = application.GetScene();

  Control control = Control::New();
  control.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));

  {
    BackgroundBlurEffect effect = BackgroundBlurEffect::New();
    control.SetRenderEffect(effect);
    scene.Add(control);

    float     durationSeconds = 0.05f;
    Animation animation       = Animation::New(durationSeconds);

    effect.AddBlurOpacityAnimation(animation, AlphaFunction::BuiltinFunction::EASE_IN, TimePeriod(0, durationSeconds), 0.0f, 1.0f);
    animation.Play();
    application.SendNotification();
    application.Render(static_cast<unsigned int>(durationSeconds * 1000.0f) + 1u /*just beyond the animation duration*/);
    DALI_TEST_EQUALS(effect.GetBlurOnce(), false, TEST_LOCATION);

    effect.SetBlurOnce(true);
    effect.AddBlurOpacityAnimation(animation, AlphaFunction::BuiltinFunction::EASE_IN, TimePeriod(0, durationSeconds), 0.0f, 1.0f);
    // animation will not be added but cannot check
    animation.Clear();
    DALI_TEST_EQUALS(effect.GetBlurOnce(), true, TEST_LOCATION);

    effect.SetBlurRadius(0u);
    effect.AddBlurOpacityAnimation(animation, AlphaFunction::BuiltinFunction::EASE_IN, TimePeriod(0, durationSeconds), 0.0f, 1.0f);
    // animation will not be added but cannot check
    animation.Clear();
  }
  {
    Toolkit::GaussianBlurEffect effect = Toolkit::GaussianBlurEffect::New();
    control.SetRenderEffect(effect);
    scene.Add(control);

    float     durationSeconds = 0.05f;
    Animation animation       = Animation::New(durationSeconds);

    effect.AddBlurOpacityAnimation(animation, AlphaFunction::BuiltinFunction::EASE_IN, TimePeriod(0, durationSeconds), 0.0f, 1.0f);
    animation.Play();
    application.SendNotification();
    application.Render(static_cast<unsigned int>(durationSeconds * 1000.0f) + 1u /*just beyond the animation duration*/);
    DALI_TEST_EQUALS(effect.GetBlurOnce(), false, TEST_LOCATION);

    effect.SetBlurOnce(true);
    effect.AddBlurOpacityAnimation(animation, AlphaFunction::BuiltinFunction::EASE_IN, TimePeriod(0, durationSeconds), 0.0f, 1.0f);
    // animation will not be added but cannot check
    animation.Clear();
    DALI_TEST_EQUALS(effect.GetBlurOnce(), true, TEST_LOCATION);

    effect.SetBlurRadius(0u);
    effect.AddBlurOpacityAnimation(animation, AlphaFunction::BuiltinFunction::EASE_IN, TimePeriod(0, durationSeconds), 0.0f, 1.0f);
    // animation will not be added but cannot check
    animation.Clear();
  }

  END_TEST;
}

int UtcDaliMaskEffectMaskOnce(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliMaskEffectMaskOnce");

  Dali::Integration::Scene scene    = application.GetScene();
  RenderTaskList           taskList = scene.GetRenderTaskList();

  Control control = Control::New();
  control.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));

  scene.Add(control);

  application.SendNotification();
  application.Render();

  {
    // Add mask effect before activated.
    Control maskControl = Control::New();
    maskControl.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
    maskControl.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));

    scene.Add(maskControl);

    MaskEffect maskEffect = MaskEffect::New(maskControl);

    DALI_TEST_EQUALS(maskEffect.GetTargetMaskOnce(), false, TEST_LOCATION);
    DALI_TEST_EQUALS(maskEffect.GetSourceMaskOnce(), false, TEST_LOCATION);

    maskEffect.SetTargetMaskOnce(true);
    DALI_TEST_EQUALS(maskEffect.GetTargetMaskOnce(), true, TEST_LOCATION);

    maskEffect.SetSourceMaskOnce(true);
    DALI_TEST_EQUALS(maskEffect.GetSourceMaskOnce(), true, TEST_LOCATION);

    control.SetRenderEffect(maskEffect);

    // send notification.
    application.SendNotification();
    application.Render();

    // Render effect activated.
    DALI_TEST_EQUALS(3u, taskList.GetTaskCount(), TEST_LOCATION);

    application.SendNotification();
    application.Render();
    application.SendNotification();
    application.Render();

    // Remove tasks after render completed
    // DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION); ///< TODO : How can we check the task stopped?

    DALI_TEST_EQUALS(maskEffect.GetTargetMaskOnce(), true, TEST_LOCATION);
    DALI_TEST_EQUALS(maskEffect.GetSourceMaskOnce(), true, TEST_LOCATION);

    control.ClearRenderEffect();
    scene.Remove(maskControl);
  }
  {
    // Add mask effect during activate.
    Control maskControl = Control::New();
    maskControl.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
    maskControl.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));

    scene.Add(maskControl);

    application.SendNotification();
    application.Render();

    MaskEffect maskEffect = MaskEffect::New(maskControl);
    maskEffect.SetTargetMaskOnce(true);
    maskEffect.SetSourceMaskOnce(true);

    control.SetRenderEffect(maskEffect);

    application.SendNotification();
    application.Render();

    // Render effect activated.
    DALI_TEST_EQUALS(3u, taskList.GetTaskCount(), TEST_LOCATION);

    application.SendNotification();
    application.Render();
    application.SendNotification();
    application.Render();

    // Remove tasks after render completed
    // DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION); ///< TODO : How can we check the task stopped?

    maskEffect.SetTargetMaskOnce(false);
    maskEffect.SetTargetMaskOnce(false);
    maskEffect.SetTargetMaskOnce(true);
    maskEffect.SetTargetMaskOnce(true);
    maskEffect.SetTargetMaskOnce(false);

    application.SendNotification();
    application.Render();

    // Render effect re-activated.
    DALI_TEST_EQUALS(3u, taskList.GetTaskCount(), TEST_LOCATION);

    application.SendNotification();
    application.Render();
    application.SendNotification();
    application.Render();

    // Remove 1 task after render completed
    // DALI_TEST_EQUALS(2u, taskList.GetTaskCount(), TEST_LOCATION); ///< TODO : How can we check the task stopped?

    maskEffect.SetSourceMaskOnce(false);
    maskEffect.SetSourceMaskOnce(false);
    maskEffect.SetSourceMaskOnce(true);
    maskEffect.SetSourceMaskOnce(true);
    maskEffect.SetSourceMaskOnce(false);

    application.SendNotification();
    application.Render();

    // Render effect re-activated.
    DALI_TEST_EQUALS(3u, taskList.GetTaskCount(), TEST_LOCATION);

    application.SendNotification();
    application.Render();
    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(3u, taskList.GetTaskCount(), TEST_LOCATION);

    DALI_TEST_EQUALS(maskEffect.GetTargetMaskOnce(), false, TEST_LOCATION);
    DALI_TEST_EQUALS(maskEffect.GetSourceMaskOnce(), false, TEST_LOCATION);

    maskEffect.SetTargetMaskOnce(true);
    maskEffect.SetTargetMaskOnce(true);
    maskEffect.SetTargetMaskOnce(false);
    maskEffect.SetTargetMaskOnce(false);
    maskEffect.SetTargetMaskOnce(true);

    application.SendNotification();
    application.Render();

    // Render effect re-activated.
    DALI_TEST_EQUALS(3u, taskList.GetTaskCount(), TEST_LOCATION);

    application.SendNotification();
    application.Render();
    application.SendNotification();
    application.Render();

    // Remove 1 task after render completed
    // DALI_TEST_EQUALS(2u, taskList.GetTaskCount(), TEST_LOCATION); ///< TODO : How can we check the task stopped?

    maskEffect.SetSourceMaskOnce(true);
    maskEffect.SetSourceMaskOnce(true);
    maskEffect.SetSourceMaskOnce(false);
    maskEffect.SetSourceMaskOnce(false);
    maskEffect.SetSourceMaskOnce(true);

    application.SendNotification();
    application.Render();

    // Render effect re-activated.
    // Note : Target rendertask didn't revive for this case. Keep render task count as 2
    // DALI_TEST_EQUALS(2u, taskList.GetTaskCount(), TEST_LOCATION); ///< TODO : How can we check the task stopped?

    application.SendNotification();
    application.Render();
    application.SendNotification();
    application.Render();

    // Remove tasks after render completed
    // DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION); ///< TODO : How can we check the task stopped?

    DALI_TEST_EQUALS(maskEffect.GetTargetMaskOnce(), true, TEST_LOCATION);
    DALI_TEST_EQUALS(maskEffect.GetSourceMaskOnce(), true, TEST_LOCATION);

    control.ClearRenderEffect();
    scene.Remove(maskControl);
  }

  END_TEST;
}

int UtcDaliBackgroundBlurEffectSetSourceActor(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliBackgroundBlurEffectSetSourceActor");

  TestGlAbstraction& gl        = application.GetGlAbstraction();
  TraceCallStack&    drawTrace = gl.GetDrawTrace();
  drawTrace.Enable(true);

  Dali::Integration::Scene scene = application.GetScene();

  Control grandParentActor = Control::New();
  grandParentActor.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  grandParentActor.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));
  grandParentActor.SetBackgroundColor(Color::BLACK);

  Control parentActor = Control::New();
  parentActor.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  parentActor.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));
  parentActor.SetBackgroundColor(Color::RED);

  scene.Add(grandParentActor);
  grandParentActor.Add(parentActor);

  Control control1 = Control::New();
  control1.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control1.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));
  control1.SetBackgroundColor(Color::GREEN);

  Control control2 = Control::New();
  control2.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control2.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));
  control2.SetBackgroundColor(Color::BLUE);

  Control control3 = Control::New();
  control3.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  control3.SetProperty(Actor::Property::SIZE, Vector2(1.0f, 1.0f));
  control3.SetBackgroundColor(Color::WHITE);

  parentActor.Add(control1);
  parentActor.Add(control2);
  parentActor.Add(control3);

  // Add render effect during scene on.
  BackgroundBlurEffect effect = BackgroundBlurEffect::New(200u);
  DALI_TEST_EQUALS(effect.GetBlurOnce(), false, TEST_LOCATION);

  RenderTaskList taskList = scene.GetRenderTaskList();
  // Render effect not activated.
  DALI_TEST_EQUALS(1u, taskList.GetTaskCount(), TEST_LOCATION);

  application.SendNotification();
  application.Render();

  tet_printf("Rendering 5 times : grand parent, parent, and control1~3\n");
  DALI_TEST_EQUALS(drawTrace.CountMethod("DrawArrays"), 5, TEST_LOCATION);
  drawTrace.Reset();

  control2.SetRenderEffect(effect);

  // Render effect activated.
  DALI_TEST_EQUALS(4u, taskList.GetTaskCount(), TEST_LOCATION);

  application.SendNotification();
  application.Render();

  tet_printf("Rendering 9 times : orignal + grand parent, parent, and control1 + RenderEffect itself\n");
  DALI_TEST_EQUALS(drawTrace.CountMethod("DrawArrays"), 9, TEST_LOCATION);
  drawTrace.Reset();

  effect.SetSourceActor(parentActor);

  application.SendNotification();
  application.Render();

  tet_printf("Rendering 8 times : orignal + parent, and control1 + RenderEffect itself\n");
  DALI_TEST_EQUALS(drawTrace.CountMethod("DrawArrays"), 8, TEST_LOCATION);
  drawTrace.Reset();

  effect.SetStopperActor(control1);

  application.SendNotification();
  application.Render();

  tet_printf("Rendering 7 times : orignal + parent + RenderEffect itself\n");
  DALI_TEST_EQUALS(drawTrace.CountMethod("DrawArrays"), 7, TEST_LOCATION);
  drawTrace.Reset();

  effect.SetSourceActor(Dali::Actor()); // Set empty handle

  application.SendNotification();
  application.Render();

  tet_printf("Rendering 8 times : orignal + grand parent, parent + RenderEffect itself\n");
  DALI_TEST_EQUALS(drawTrace.CountMethod("DrawArrays"), 8, TEST_LOCATION);
  drawTrace.Reset();

  effect.SetStopperActor(Dali::Actor()); // Set empty handle

  application.SendNotification();
  application.Render();

  tet_printf("Rendering 9 times : orignal + grand parent, parent, and control1 + RenderEffect itself\n");
  DALI_TEST_EQUALS(drawTrace.CountMethod("DrawArrays"), 9, TEST_LOCATION);
  drawTrace.Reset();

  effect.SetSourceActor(control1); // Set non-parent of control2

  application.SendNotification();
  application.Render();

  tet_printf("Rendering 9 times : orignal + grand parent, parent, and control1 + RenderEffect itself\n");
  DALI_TEST_EQUALS(drawTrace.CountMethod("DrawArrays"), 9, TEST_LOCATION);
  drawTrace.Reset();

  END_TEST;
}
