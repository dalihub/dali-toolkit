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
 */

#include <dali-toolkit-test-suite-utils.h>
#include <dummy-control.h>
#include <toolkit-event-thread-callback.h>

#include <dali-toolkit/dali-toolkit.h>
#include <dali-toolkit/devel-api/controls/control-devel.h>
#include <dali-toolkit/devel-api/visual-factory/visual-factory.h>
#include <dali-toolkit/devel-api/visuals/image-visual-actions-devel.h>
#include <dali-toolkit/devel-api/visuals/image-visual-properties-devel.h>

using namespace Dali;
using namespace Dali::Toolkit;

void dali_visual_cache_hit_detach_startup(void)
{
  test_return_value = TET_UNDEF;
}

void dali_visual_cache_hit_detach_cleanup(void)
{
  test_return_value = TET_PASS;
}

namespace
{
enum class VisualKind
{
  IMAGE,
  SVG,
  N_PATCH,
  FIXED_IMAGE,
  ROLLING_IMAGE,
  ROLLING_ANIMATED_IMAGE,
};

enum class MaskKind
{
  NONE,
  CPU,
  GPU,
};

const char* IMAGE_URL   = TEST_RESOURCE_DIR "/gallery-small-1.jpg";
const char* WEBP_URL    = TEST_RESOURCE_DIR "/dali-logo.webp";
const char* MASK_URL    = TEST_RESOURCE_DIR "/mask.png";
const char* SVG_URL     = TEST_RESOURCE_DIR "/svg1.svg";
const char* N_PATCH_URL = TEST_RESOURCE_DIR "/heartsframe.9.png";
const char* GIF_URL     = TEST_RESOURCE_DIR "/anim.gif";

bool IsAnimated(VisualKind kind)
{
  return kind == VisualKind::FIXED_IMAGE || kind == VisualKind::ROLLING_IMAGE || kind == VisualKind::ROLLING_ANIMATED_IMAGE;
}

Property::Map CreateVisualMap(VisualKind kind, MaskKind mask, bool probe)
{
  Property::Map map;
  if(IsAnimated(kind))
  {
    map.Insert(Visual::Property::TYPE, Visual::ANIMATED_IMAGE);
    if(kind == VisualKind::ROLLING_ANIMATED_IMAGE)
    {
      map.Insert(ImageVisual::Property::URL, GIF_URL);
    }
    else
    {
      Property::Array urls;
      urls.PushBack(probe && kind == VisualKind::ROLLING_IMAGE ? IMAGE_URL : WEBP_URL);
      urls.PushBack(probe && kind == VisualKind::ROLLING_IMAGE ? WEBP_URL : IMAGE_URL);
      if(kind == VisualKind::ROLLING_IMAGE)
      {
        urls.PushBack(probe ? IMAGE_URL : WEBP_URL);
      }
      map.Insert(ImageVisual::Property::URL, urls);
    }
    map.Insert(ImageVisual::Property::BATCH_SIZE, 2);
    map.Insert(ImageVisual::Property::CACHE_SIZE, 2);
    map.Insert(ImageVisual::Property::FRAME_DELAY, 100);
  }
  else
  {
    map.Insert(Visual::Property::TYPE, kind == VisualKind::IMAGE ? Visual::IMAGE : kind == VisualKind::SVG ? Visual::SVG
                                                                                                           : Visual::N_PATCH);
    map.Insert(ImageVisual::Property::URL, kind == VisualKind::IMAGE ? IMAGE_URL : kind == VisualKind::SVG ? SVG_URL
                                                                                                           : N_PATCH_URL);
    map.Insert(ImageVisual::Property::SYNCHRONOUS_LOADING, false);
    if(kind == VisualKind::IMAGE)
    {
      map.Insert(DevelImageVisual::Property::FAST_TRACK_UPLOADING, false);
    }
    if(kind == VisualKind::SVG)
    {
      map.Insert(ImageVisual::Property::DESIRED_WIDTH, 100);
      map.Insert(ImageVisual::Property::DESIRED_HEIGHT, 100);
    }
  }

  if(mask != MaskKind::NONE)
  {
    map.Insert(ImageVisual::Property::ALPHA_MASK_URL, MASK_URL);
    map.Insert(DevelImageVisual::Property::MASKING_TYPE, mask == MaskKind::CPU ? DevelImageVisual::MaskingType::MASKING_ON_LOADING : DevelImageVisual::MaskingType::MASKING_ON_RENDERING);
  }
  return map;
}

int InitialTriggerCount(VisualKind kind, MaskKind mask)
{
  if(kind == VisualKind::SVG)
  {
    return 2;
  }
  if(kind == VisualKind::N_PATCH)
  {
    return 1;
  }
  int imageCount = IsAnimated(kind) ? 2 : 1;
  return mask == MaskKind::CPU ? imageCount * 2 + 1 : mask == MaskKind::GPU ? imageCount + 1
                                                                            : imageCount;
}

int TestVisualCacheHitDetach(VisualKind kind, MaskKind mask, bool detachInCallback)
{
  ToolkitTestApplication application;
  ConnectionTracker      tracker;
  VisualFactory          factory = VisualFactory::Get();

  auto MakeControl = [&factory](const Property::Map& map)
  {
    DummyControl control = DummyControl::New();
    control.SetProperty(Actor::Property::SIZE, Vector2(100.0f, 100.0f));
    Visual::Base visual = factory.CreateVisual(map);
    static_cast<DummyControlImpl&>(control.GetImplementation()).RegisterVisual(DummyControl::Property::TEST_VISUAL, visual);
    return control;
  };

  Property::Map map   = CreateVisualMap(kind, mask, false);
  DummyControl  first = MakeControl(map);
  application.GetScene().Add(first);
  application.SendNotification();
  application.Render();
  for(int i = 0; i < InitialTriggerCount(kind, mask); ++i)
  {
    DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1, 5));
    application.SendNotification();
    application.Render();
  }
  DALI_TEST_EQUALS(first.GetVisualResourceStatus(DummyControl::Property::TEST_VISUAL), Visual::ResourceStatus::READY, TEST_LOCATION);

  DummyControl second           = MakeControl(map);
  unsigned int secondReadyCount = 0u;
  bool         attachingSecond  = false;
  bool         callbackInline   = false;
  bool         secondWasReady   = false;
  second.ResourceReadySignal().Connect(&tracker, [&](Control)
  {
    ++secondReadyCount;
    tet_printf("ResourceReady for second [%u]\n", secondReadyCount);
    if(secondReadyCount == 1u)
    {
      callbackInline = attachingSecond;
      secondWasReady = second.GetVisualResourceStatus(DummyControl::Property::TEST_VISUAL) == Visual::ResourceStatus::READY;
      if(detachInCallback)
      {
        tet_printf("Unparent start in callback\n");
        second.Unparent();
        tet_printf("Unparent end in callback\n");

        // Add and unparent again, for line coverage
        application.GetScene().Add(second);
        second.Unparent();
      }
    }
  });
  attachingSecond = true;
  application.GetScene().Add(second);
  attachingSecond = false;

  const int maxTrialCount = 40; ///< The number of event thread trigger is undefined due to the order of completed callback. Wait as long as we can.
  for(int i = 0; i < maxTrialCount && secondReadyCount == 0u; ++i)
  {
    DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1, 5));
    application.SendNotification();
    application.Render();
  }
  DALI_TEST_EQUALS(secondReadyCount, 1u, TEST_LOCATION);
  DALI_TEST_CHECK(callbackInline);
  DALI_TEST_CHECK(secondWasReady);
  if(!detachInCallback)
  {
    tet_printf("Unparent start in natural\n");
    second.Unparent();
    tet_printf("Unparent end in natural\n");
  }
  DALI_TEST_CHECK(!second.GetProperty<bool>(Actor::Property::CONNECTED_TO_SCENE));
  tet_printf("Cache-hit ResourceReady inline: %s\n", callbackInline ? "yes" : "no");

  tet_printf("Unparent start for first\n");
  first.Unparent();
  tet_printf("Unparent end for first\n");
  application.RunIdles();
  application.SendNotification();
  application.Render();
  application.RunIdles();
  application.SendNotification();
  application.Render();

  DummyControl probe           = MakeControl(CreateVisualMap(kind, mask, true));
  unsigned int probeReadyCount = 0u;
  probe.ResourceReadySignal().Connect(&tracker, [&](Control)
  {
    ++probeReadyCount;
    tet_printf("ResourceReady for probe [%u]\n", probeReadyCount);
  });
  application.GetScene().Add(probe);

  // All earlier controls are detached. A retained cache entry can complete the probe inline.
  DALI_TEST_EQUALS(probeReadyCount, 0u, TEST_LOCATION);
  application.SendNotification();
  application.Render();
  for(int i = 0; i < maxTrialCount && probeReadyCount == 0u; ++i)
  {
    DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1, 5));
    application.SendNotification();
    application.Render();
  }
  DALI_TEST_EQUALS(probeReadyCount, 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(probe.GetVisualResourceStatus(DummyControl::Property::TEST_VISUAL), Visual::ResourceStatus::READY, TEST_LOCATION);
  END_TEST;
}

int TestVisualCacheHitDestroyControl(VisualKind kind, MaskKind mask, bool destroyInCallback)
{
  ToolkitTestApplication application;
  ConnectionTracker      tracker;
  VisualFactory          factory = VisualFactory::Get();

  auto MakeControl = [&factory](const Property::Map& map, WeakHandleBase* visualWeak = nullptr)
  {
    DummyControl control = DummyControl::New();
    control.SetProperty(Actor::Property::SIZE, Vector2(100.0f, 100.0f));
    Visual::Base visual = factory.CreateVisual(map);
    if(visualWeak)
    {
      *visualWeak = WeakHandleBase(visual);
    }
    static_cast<DummyControlImpl&>(control.GetImplementation()).RegisterVisual(DummyControl::Property::TEST_VISUAL, visual);
    return control;
  };

  Property::Map map   = CreateVisualMap(kind, mask, false);
  DummyControl  first = MakeControl(map);
  application.GetScene().Add(first);
  application.SendNotification();
  application.Render();
  for(int i = 0; i < InitialTriggerCount(kind, mask); ++i)
  {
    DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1, 5));
    application.SendNotification();
    application.Render();
  }
  DALI_TEST_EQUALS(first.GetVisualResourceStatus(DummyControl::Property::TEST_VISUAL), Visual::ResourceStatus::READY, TEST_LOCATION);

  WeakHandleBase           secondVisualWeak;
  DummyControl             second = MakeControl(map, &secondVisualWeak);
  WeakHandle<DummyControl> secondWeak(second);
  unsigned int             secondReadyCount = 0u;
  bool                     attachingSecond  = false;
  bool                     callbackInline   = false;
  bool                     secondWasReady   = false;
  second.ResourceReadySignal().Connect(&tracker, [&](Control control)
  {
    ++secondReadyCount;
    tet_printf("ResourceReady for second [%u]\n", secondReadyCount);
    if(secondReadyCount == 1u)
    {
      callbackInline = attachingSecond;
      secondWasReady = control.GetVisualResourceStatus(DummyControl::Property::TEST_VISUAL) == Visual::ResourceStatus::READY;
      if(destroyInCallback)
      {
        tet_printf("Destroy start in callback\n");
        application.GetScene().Remove(control);
        second.Reset();
        tet_printf("Destroy end in callback\n");
      }
    }
  });
  attachingSecond = true;
  application.GetScene().Add(second);
  attachingSecond = false;
  DALI_TEST_EQUALS(secondReadyCount, 1u, TEST_LOCATION);
  DALI_TEST_CHECK(callbackInline);
  DALI_TEST_CHECK(secondWasReady);
  if(!destroyInCallback)
  {
    tet_printf("Destroy start in natural\n");
    application.GetScene().Remove(second);
    second.Reset();
    tet_printf("Destroy end in natural\n");
  }
  DALI_TEST_CHECK(!second);
  DALI_TEST_CHECK(!secondWeak.GetHandle());
  DALI_TEST_CHECK(secondVisualWeak.GetBaseHandle());

  application.RunIdles();
  application.SendNotification();
  application.Render();
  application.RunIdles();
  DALI_TEST_CHECK(!secondVisualWeak.GetBaseHandle());

  tet_printf("Unparent start for first\n");
  first.Unparent();
  tet_printf("Unparent end for first\n");
  application.RunIdles();
  application.SendNotification();
  application.Render();
  application.RunIdles();
  application.SendNotification();
  application.Render();

  DummyControl probe           = MakeControl(CreateVisualMap(kind, mask, true));
  unsigned int probeReadyCount = 0u;
  probe.ResourceReadySignal().Connect(&tracker, [&](Control)
  {
    ++probeReadyCount;
    tet_printf("ResourceReady for probe [%u]\n", probeReadyCount);
  });
  tet_printf("Add start for probe\n");
  application.GetScene().Add(probe);
  tet_printf("Add end for probe\n");
  DALI_TEST_EQUALS(probeReadyCount, 0u, TEST_LOCATION);
  application.SendNotification();
  application.Render();
  const int maxTrialCount = 40; ///< The number of event thread trigger is undefined due to the order of completed callback. Wait as long as we can.
  for(int i = 0; i < maxTrialCount && probeReadyCount == 0u; ++i)
  {
    DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1, 5));
    application.SendNotification();
    application.Render();
  }
  DALI_TEST_EQUALS(probeReadyCount, 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(probe.GetVisualResourceStatus(DummyControl::Property::TEST_VISUAL), Visual::ResourceStatus::READY, TEST_LOCATION);
  END_TEST;
}

int TestAnimatedImageReloadInReadyCallback(VisualKind kind)
{
  ToolkitTestApplication application;
  ConnectionTracker      tracker;
  VisualFactory          factory = VisualFactory::Get();

  DummyControl control = DummyControl::New();
  control.SetProperty(Actor::Property::SIZE, Vector2(96.0f, 96.0f));
  Visual::Base visual = factory.CreateVisual(CreateVisualMap(kind, MaskKind::NONE, false));
  static_cast<DummyControlImpl&>(control.GetImplementation()).RegisterVisual(DummyControl::Property::TEST_VISUAL, visual);

  unsigned int readyCount = 0u;
  control.ResourceReadySignal().Connect(&tracker, [&](Control)
  {
    ++readyCount;
    if(readyCount == 1u)
    {
      DevelControl::DoAction(control, DummyControl::Property::TEST_VISUAL, DevelImageVisual::Action::RELOAD, Property::Map());
    }
  });

  application.GetScene().Add(control);
  application.SendNotification();
  application.Render();
  for(int i = 0; i < 12 && readyCount < 2u; ++i)
  {
    DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1, 5));
    application.SendNotification();
    application.Render();
  }
  DALI_TEST_EQUALS(readyCount, 2u, TEST_LOCATION);
  DALI_TEST_EQUALS(control.GetVisualResourceStatus(DummyControl::Property::TEST_VISUAL), Visual::ResourceStatus::READY, TEST_LOCATION);
  END_TEST;
}
} // namespace

int UtcDaliImageVisualCacheHitDestroyControlInReadyCallback(void)
{
  return TestVisualCacheHitDestroyControl(VisualKind::IMAGE, MaskKind::NONE, true);
}

int UtcDaliImageVisualCacheHitDestroyControlAfterReadyCallback(void)
{
  return TestVisualCacheHitDestroyControl(VisualKind::IMAGE, MaskKind::NONE, false);
}

int UtcDaliSvgVisualCacheHitDestroyControlInReadyCallback(void)
{
  return TestVisualCacheHitDestroyControl(VisualKind::SVG, MaskKind::NONE, true);
}

int UtcDaliNPatchVisualCacheHitDestroyControlInReadyCallback(void)
{
  return TestVisualCacheHitDestroyControl(VisualKind::N_PATCH, MaskKind::NONE, true);
}

int UtcDaliImageVisualCpuMaskCacheHitDestroyControlInReadyCallback(void)
{
  return TestVisualCacheHitDestroyControl(VisualKind::IMAGE, MaskKind::CPU, true);
}

int UtcDaliImageVisualGpuMaskCacheHitDestroyControlInReadyCallback(void)
{
  return TestVisualCacheHitDestroyControl(VisualKind::IMAGE, MaskKind::GPU, true);
}

int UtcDaliAnimatedImageVisualFixedCacheHitDestroyControlInReadyCallback(void)
{
  return TestVisualCacheHitDestroyControl(VisualKind::FIXED_IMAGE, MaskKind::NONE, true);
}

int UtcDaliAnimatedImageVisualRollingCacheHitDestroyControlInReadyCallback(void)
{
  return TestVisualCacheHitDestroyControl(VisualKind::ROLLING_IMAGE, MaskKind::NONE, true);
}

int UtcDaliAnimatedImageVisualGifCacheHitDestroyControlInReadyCallback(void)
{
  return TestVisualCacheHitDestroyControl(VisualKind::ROLLING_ANIMATED_IMAGE, MaskKind::NONE, true);
}

int UtcDaliAnimatedImageVisualFixedCpuMaskCacheHitDestroyControlInReadyCallback(void)
{
  return TestVisualCacheHitDestroyControl(VisualKind::FIXED_IMAGE, MaskKind::CPU, true);
}

int UtcDaliAnimatedImageVisualRollingCpuMaskCacheHitDestroyControlInReadyCallback(void)
{
  return TestVisualCacheHitDestroyControl(VisualKind::ROLLING_IMAGE, MaskKind::CPU, true);
}

int UtcDaliAnimatedImageVisualGifCpuMaskCacheHitDestroyControlInReadyCallback(void)
{
  return TestVisualCacheHitDestroyControl(VisualKind::ROLLING_ANIMATED_IMAGE, MaskKind::CPU, true);
}

int UtcDaliAnimatedImageVisualFixedGpuMaskCacheHitDestroyControlInReadyCallback(void)
{
  return TestVisualCacheHitDestroyControl(VisualKind::FIXED_IMAGE, MaskKind::GPU, true);
}

int UtcDaliAnimatedImageVisualRollingGpuMaskCacheHitDestroyControlInReadyCallback(void)
{
  return TestVisualCacheHitDestroyControl(VisualKind::ROLLING_IMAGE, MaskKind::GPU, true);
}

int UtcDaliAnimatedImageVisualGifGpuMaskCacheHitDestroyControlInReadyCallback(void)
{
  return TestVisualCacheHitDestroyControl(VisualKind::ROLLING_ANIMATED_IMAGE, MaskKind::GPU, true);
}

int UtcDaliImageVisualCacheHitDetach(void)
{
  return TestVisualCacheHitDetach(VisualKind::IMAGE, MaskKind::NONE, true);
}

int UtcDaliImageVisualCacheHitNormalDetach(void)
{
  return TestVisualCacheHitDetach(VisualKind::IMAGE, MaskKind::NONE, false);
}

int UtcDaliSvgVisualCacheHitDetach(void)
{
  return TestVisualCacheHitDetach(VisualKind::SVG, MaskKind::NONE, true);
}

int UtcDaliSvgVisualCacheHitNormalDetach(void)
{
  return TestVisualCacheHitDetach(VisualKind::SVG, MaskKind::NONE, false);
}

int UtcDaliNPatchVisualCacheHitDetach(void)
{
  return TestVisualCacheHitDetach(VisualKind::N_PATCH, MaskKind::NONE, true);
}

int UtcDaliNPatchVisualCacheHitNormalDetach(void)
{
  return TestVisualCacheHitDetach(VisualKind::N_PATCH, MaskKind::NONE, false);
}

int UtcDaliImageVisualCpuMaskCacheHitDetach(void)
{
  return TestVisualCacheHitDetach(VisualKind::IMAGE, MaskKind::CPU, true);
}

int UtcDaliImageVisualCpuMaskCacheHitNormalDetach(void)
{
  return TestVisualCacheHitDetach(VisualKind::IMAGE, MaskKind::CPU, false);
}

int UtcDaliImageVisualGpuMaskCacheHitDetach(void)
{
  return TestVisualCacheHitDetach(VisualKind::IMAGE, MaskKind::GPU, true);
}

int UtcDaliImageVisualGpuMaskCacheHitNormalDetach(void)
{
  return TestVisualCacheHitDetach(VisualKind::IMAGE, MaskKind::GPU, false);
}

int UtcDaliAnimatedImageVisualFixedCpuMaskCacheHitDetach(void)
{
  return TestVisualCacheHitDetach(VisualKind::FIXED_IMAGE, MaskKind::CPU, true);
}

int UtcDaliAnimatedImageVisualFixedCpuMaskCacheHitNormalDetach(void)
{
  return TestVisualCacheHitDetach(VisualKind::FIXED_IMAGE, MaskKind::CPU, false);
}

int UtcDaliAnimatedImageVisualRollingCpuMaskCacheHitDetach(void)
{
  return TestVisualCacheHitDetach(VisualKind::ROLLING_IMAGE, MaskKind::CPU, true);
}

int UtcDaliAnimatedImageVisualRollingCpuMaskCacheHitNormalDetach(void)
{
  return TestVisualCacheHitDetach(VisualKind::ROLLING_IMAGE, MaskKind::CPU, false);
}

int UtcDaliAnimatedImageVisualGifCpuMaskCacheHitDetach(void)
{
  return TestVisualCacheHitDetach(VisualKind::ROLLING_ANIMATED_IMAGE, MaskKind::CPU, true);
}

int UtcDaliAnimatedImageVisualGifCpuMaskCacheHitNormalDetach(void)
{
  return TestVisualCacheHitDetach(VisualKind::ROLLING_ANIMATED_IMAGE, MaskKind::CPU, false);
}

int UtcDaliAnimatedImageVisualFixedGpuMaskCacheHitDetach(void)
{
  return TestVisualCacheHitDetach(VisualKind::FIXED_IMAGE, MaskKind::GPU, true);
}

int UtcDaliAnimatedImageVisualFixedGpuMaskCacheHitNormalDetach(void)
{
  return TestVisualCacheHitDetach(VisualKind::FIXED_IMAGE, MaskKind::GPU, false);
}

int UtcDaliAnimatedImageVisualRollingGpuMaskCacheHitDetach(void)
{
  return TestVisualCacheHitDetach(VisualKind::ROLLING_IMAGE, MaskKind::GPU, true);
}

int UtcDaliAnimatedImageVisualRollingGpuMaskCacheHitNormalDetach(void)
{
  return TestVisualCacheHitDetach(VisualKind::ROLLING_IMAGE, MaskKind::GPU, false);
}

int UtcDaliAnimatedImageVisualGifGpuMaskCacheHitDetach(void)
{
  return TestVisualCacheHitDetach(VisualKind::ROLLING_ANIMATED_IMAGE, MaskKind::GPU, true);
}

int UtcDaliAnimatedImageVisualGifGpuMaskCacheHitNormalDetach(void)
{
  return TestVisualCacheHitDetach(VisualKind::ROLLING_ANIMATED_IMAGE, MaskKind::GPU, false);
}

namespace
{
int TestAnimatedImageCacheHitDetachDuringSizeChange(VisualKind kind, bool detachInCallback, MaskKind mask = MaskKind::NONE)
{
  ToolkitTestApplication application;
  ConnectionTracker      tracker;
  VisualFactory          factory = VisualFactory::Get();

  Property::Map visualMap = CreateVisualMap(kind, mask, false);
  visualMap.Insert(DevelImageVisual::Property::SYNCHRONOUS_SIZING, true);

  auto MakeControl = [&factory, &visualMap](float size)
  {
    DummyControl control = DummyControl::New();
    control.SetProperty(Actor::Property::SIZE, Vector2(size, size));
    Visual::Base visual = factory.CreateVisual(visualMap);
    static_cast<DummyControlImpl&>(control.GetImplementation()).RegisterVisual(DummyControl::Property::TEST_VISUAL, visual);
    return control;
  };

  auto WaitUntilReady = [&application](DummyControl& control)
  {
    const int maxTrialCountInternal = 40; ///< The number of event thread trigger is undefined due to the order of completed callback. Wait as long as we can.
    for(int i = 0; i < maxTrialCountInternal && control.GetVisualResourceStatus(DummyControl::Property::TEST_VISUAL) != Visual::ResourceStatus::READY; ++i)
    {
      DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1, 5));
      application.SendNotification();
      application.Render();
    }
  };

  DummyControl first = MakeControl(96.0f);
  application.GetScene().Add(first);
  application.SendNotification();
  application.Render();
  WaitUntilReady(first);
  DALI_TEST_EQUALS(first.GetVisualResourceStatus(DummyControl::Property::TEST_VISUAL), Visual::ResourceStatus::READY, TEST_LOCATION);

  DummyControl second = MakeControl(64.0f);
  application.GetScene().Add(second);
  application.SendNotification();
  application.Render();
  WaitUntilReady(second);
  DALI_TEST_EQUALS(second.GetVisualResourceStatus(DummyControl::Property::TEST_VISUAL), Visual::ResourceStatus::READY, TEST_LOCATION);

  unsigned int secondReadyCount  = 0u;
  bool         readyDuringResize = false;
  bool         resizing          = false;
  second.ResourceReadySignal().Connect(&tracker, [&](Control)
  {
    ++secondReadyCount;
    tet_printf("ResourceReady for second [%u]\n", secondReadyCount);
    if(secondReadyCount == 1u)
    {
      readyDuringResize = resizing;
      if(detachInCallback)
      {
        tet_printf("Unparent start in callback\n");
        second.Unparent();
        tet_printf("Unparent end in callback\n");
      }
    }
  });

  DevelControl::DoAction(second, DummyControl::Property::TEST_VISUAL, DevelImageVisual::Action::RELOAD, Property::Map());
  DALI_TEST_EQUALS(second.GetVisualResourceStatus(DummyControl::Property::TEST_VISUAL), Visual::ResourceStatus::PREPARING, TEST_LOCATION);

  resizing = true;
  second.SetProperty(Actor::Property::SIZE, Vector2(96.0f, 96.0f));
  application.SendNotification();
  application.Render();
  resizing = false;
  DALI_TEST_EQUALS(secondReadyCount, 1u, TEST_LOCATION);
  DALI_TEST_CHECK(readyDuringResize);
  if(!detachInCallback)
  {
    tet_printf("Unparent start in natural\n");
    second.Unparent();
    tet_printf("Unparent end in natural\n");
  }
  DALI_TEST_CHECK(!second.GetProperty<bool>(Actor::Property::CONNECTED_TO_SCENE));

  tet_printf("Unparent start for first\n");
  first.Unparent();
  tet_printf("Unparent end for first\n");
  application.RunIdles();
  application.SendNotification();
  application.Render();
  application.RunIdles();
  application.SendNotification();
  application.Render();

  DummyControl probe           = MakeControl(96.0f);
  unsigned int probeReadyCount = 0u;
  probe.ResourceReadySignal().Connect(&tracker, [&](Control)
  {
    ++probeReadyCount;
    tet_printf("ResourceReady for probe [%u]\n", probeReadyCount);
  });
  tet_printf("Add start for probe\n");
  application.GetScene().Add(probe);
  tet_printf("Add end for probe\n");
  DALI_TEST_EQUALS(probeReadyCount, 0u, TEST_LOCATION);
  application.SendNotification();
  application.Render();
  DALI_TEST_EQUALS(probeReadyCount, 0u, TEST_LOCATION);
  const int maxTrialCount = 40; ///< The number of event thread trigger is undefined due to the order of completed callback. Wait as long as we can.
  for(int i = 0; i < maxTrialCount && probeReadyCount == 0u; ++i)
  {
    DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1, 5));
    application.SendNotification();
    application.Render();
  }
  DALI_TEST_EQUALS(probeReadyCount, 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(probe.GetVisualResourceStatus(DummyControl::Property::TEST_VISUAL), Visual::ResourceStatus::READY, TEST_LOCATION);
  END_TEST;
}
} // namespace

int UtcDaliAnimatedImageVisualFixedCacheHitDetachDuringSizeChange(void)
{
  return TestAnimatedImageCacheHitDetachDuringSizeChange(VisualKind::FIXED_IMAGE, true);
}

int UtcDaliAnimatedImageVisualFixedCacheHitNormalDetachDuringSizeChange(void)
{
  return TestAnimatedImageCacheHitDetachDuringSizeChange(VisualKind::FIXED_IMAGE, false);
}

int UtcDaliAnimatedImageVisualRollingCacheHitDetachDuringSizeChange(void)
{
  return TestAnimatedImageCacheHitDetachDuringSizeChange(VisualKind::ROLLING_IMAGE, true);
}

int UtcDaliAnimatedImageVisualRollingCacheHitNormalDetachDuringSizeChange(void)
{
  return TestAnimatedImageCacheHitDetachDuringSizeChange(VisualKind::ROLLING_IMAGE, false);
}

int UtcDaliAnimatedImageVisualGifCacheHitDetachDuringSizeChange(void)
{
  return TestAnimatedImageCacheHitDetachDuringSizeChange(VisualKind::ROLLING_ANIMATED_IMAGE, true);
}

int UtcDaliAnimatedImageVisualGifCacheHitNormalDetachDuringSizeChange(void)
{
  return TestAnimatedImageCacheHitDetachDuringSizeChange(VisualKind::ROLLING_ANIMATED_IMAGE, false);
}

int UtcDaliAnimatedImageVisualFixedCpuMaskCacheHitDetachDuringSizeChange(void)
{
  return TestAnimatedImageCacheHitDetachDuringSizeChange(VisualKind::FIXED_IMAGE, true, MaskKind::CPU);
}

int UtcDaliAnimatedImageVisualRollingCpuMaskCacheHitDetachDuringSizeChange(void)
{
  return TestAnimatedImageCacheHitDetachDuringSizeChange(VisualKind::ROLLING_IMAGE, true, MaskKind::CPU);
}

int UtcDaliAnimatedImageVisualGifCpuMaskCacheHitDetachDuringSizeChange(void)
{
  return TestAnimatedImageCacheHitDetachDuringSizeChange(VisualKind::ROLLING_ANIMATED_IMAGE, true, MaskKind::CPU);
}

int UtcDaliAnimatedImageVisualFixedGpuMaskCacheHitDetachDuringSizeChange(void)
{
  return TestAnimatedImageCacheHitDetachDuringSizeChange(VisualKind::FIXED_IMAGE, true, MaskKind::GPU);
}

int UtcDaliAnimatedImageVisualRollingGpuMaskCacheHitDetachDuringSizeChange(void)
{
  return TestAnimatedImageCacheHitDetachDuringSizeChange(VisualKind::ROLLING_IMAGE, true, MaskKind::GPU);
}

int UtcDaliAnimatedImageVisualGifGpuMaskCacheHitDetachDuringSizeChange(void)
{
  return TestAnimatedImageCacheHitDetachDuringSizeChange(VisualKind::ROLLING_ANIMATED_IMAGE, true, MaskKind::GPU);
}

int UtcDaliAnimatedImageVisualFixedCacheReloadInReadyCallback(void)
{
  return TestAnimatedImageReloadInReadyCallback(VisualKind::FIXED_IMAGE);
}

int UtcDaliAnimatedImageVisualRollingCacheReloadInReadyCallback(void)
{
  return TestAnimatedImageReloadInReadyCallback(VisualKind::ROLLING_IMAGE);
}

int UtcDaliAnimatedImageVisualGifCacheReloadInReadyCallback(void)
{
  return TestAnimatedImageReloadInReadyCallback(VisualKind::ROLLING_ANIMATED_IMAGE);
}

int TestImageVisualCacheHitDetachDuringSizeChange(MaskKind mask)
{
  ToolkitTestApplication application;
  ConnectionTracker      tracker;

  Property::Map imageMap = CreateVisualMap(VisualKind::IMAGE, mask, false);
  imageMap.Insert(DevelImageVisual::Property::SYNCHRONOUS_SIZING, true);

  auto MakeView = [&imageMap](float size)
  {
    ImageView view = ImageView::New();
    view.SetProperty(Actor::Property::SIZE, Vector2(size, size));
    view.SetProperty(ImageView::Property::IMAGE, imageMap);
    return view;
  };

  auto WaitUntilReady = [&application](ImageView& view)
  {
    const int maxTrialCountInternal = 40; ///< The number of event thread trigger is undefined due to the order of completed callback. Wait as long as we can.
    for(int i = 0; i < maxTrialCountInternal && view.GetVisualResourceStatus(ImageView::Property::IMAGE) != Visual::ResourceStatus::READY; ++i)
    {
      DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1, 5));
      application.SendNotification();
      application.Render();
    }
  };

  ImageView first = MakeView(96.0f);
  application.GetScene().Add(first);
  application.SendNotification();
  application.Render();
  WaitUntilReady(first);
  DALI_TEST_EQUALS(first.GetVisualResourceStatus(ImageView::Property::IMAGE), Visual::ResourceStatus::READY, TEST_LOCATION);

  ImageView second = MakeView(64.0f);
  application.GetScene().Add(second);
  application.SendNotification();
  application.Render();
  WaitUntilReady(second);
  DALI_TEST_EQUALS(second.GetVisualResourceStatus(ImageView::Property::IMAGE), Visual::ResourceStatus::READY, TEST_LOCATION);

  unsigned int secondReadyCount  = 0u;
  bool         readyDuringResize = false;
  bool         resizing          = false;
  second.ResourceReadySignal().Connect(&tracker, [&](Control)
  {
    ++secondReadyCount;
    if(secondReadyCount == 1u)
    {
      readyDuringResize = resizing;
      second.Unparent();
    }
  });

  DevelControl::DoAction(second, ImageView::Property::IMAGE, DevelImageVisual::Action::RELOAD, Property::Map());
  DALI_TEST_EQUALS(second.GetVisualResourceStatus(ImageView::Property::IMAGE), Visual::ResourceStatus::PREPARING, TEST_LOCATION);

  resizing = true;
  second.SetProperty(Actor::Property::SIZE, Vector2(96.0f, 96.0f));
  application.SendNotification();
  application.Render();

  const int maxTrialCount = 40; ///< The number of event thread trigger is undefined due to the order of completed callback. Wait as long as we can.
  for(int i = 0; i < maxTrialCount && secondReadyCount == 0u; ++i)
  {
    DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1, 5));
    application.SendNotification();
    application.Render();
  }
  resizing = false;
  DALI_TEST_EQUALS(secondReadyCount, 1u, TEST_LOCATION);
  DALI_TEST_CHECK(readyDuringResize);
  DALI_TEST_CHECK(!second.GetProperty<bool>(Actor::Property::CONNECTED_TO_SCENE));

  first.Unparent();
  application.SendNotification();
  application.Render();
  application.SendNotification();
  application.Render();

  ImageView    probe           = MakeView(96.0f);
  unsigned int probeReadyCount = 0u;
  probe.ResourceReadySignal().Connect(&tracker, [&](Control)
  {
    ++probeReadyCount;
  });
  application.GetScene().Add(probe);
  DALI_TEST_EQUALS(probeReadyCount, 0u, TEST_LOCATION);
  for(int i = 0; i < maxTrialCount && probeReadyCount == 0u; ++i)
  {
    DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1, 5));
    application.SendNotification();
    application.Render();
  }
  DALI_TEST_EQUALS(probeReadyCount, 1u, TEST_LOCATION);
  END_TEST;
}

int UtcDaliImageVisualCpuMaskCacheHitDetachDuringSizeChange(void)
{
  return TestImageVisualCacheHitDetachDuringSizeChange(MaskKind::CPU);
}

int UtcDaliImageVisualGpuMaskCacheHitDetachDuringSizeChange(void)
{
  return TestImageVisualCacheHitDetachDuringSizeChange(MaskKind::GPU);
}

int UtcDaliImageVisualCacheHitDetachDuringSizeChange(void)
{
  return TestImageVisualCacheHitDetachDuringSizeChange(MaskKind::NONE);
}
