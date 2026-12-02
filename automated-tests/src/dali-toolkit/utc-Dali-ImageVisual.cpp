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

#include <stdlib.h>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <vector>

#include <unistd.h>
#include <thread>

#include <dali-toolkit-test-suite-utils.h>

#include <toolkit-environment-variable.h>
#include <toolkit-event-thread-callback.h>
#include <toolkit-style-monitor.h>
#include <toolkit-texture-upload-manager.h>
#include <toolkit-timer.h>

#include <dali-toolkit/dali-toolkit.h>
#include <dali-toolkit/devel-api/controls/control-devel.h>
#include <dali-toolkit/devel-api/image-loader/texture-manager.h>
#include <dali-toolkit/devel-api/visual-factory/transition-data.h>
#include <dali-toolkit/devel-api/visual-factory/visual-factory.h>
#include <dali-toolkit/devel-api/visuals/image-visual-actions-devel.h>
#include <dali-toolkit/devel-api/visuals/image-visual-properties-devel.h>
#include <dali-toolkit/devel-api/visuals/visual-actions-devel.h>
#include <dali-toolkit/devel-api/visuals/visual-properties-devel.h>
#include <dali-toolkit/public-api/image-loader/image-url-utils.h>
#include <dali-toolkit/public-api/image-loader/image-url.h>
#include <dali/devel-api/actors/actor-devel.h>

#include <dali/devel-api/adaptor-framework/texture-upload-manager.h>
#include <dali/integration-api/string-utils.h>

#include "dummy-control.h"
#include "test-encoded-image-buffer.h"
#include "toolkit-native-image.h"

using Dali::Integration::ToStdString;
using namespace Dali::Toolkit;

void dali_image_visual_startup(void)
{
  test_return_value = TET_UNDEF;
}

void dali_image_visual_cleanup(void)
{
  test_return_value = TET_PASS;
}

namespace
{
const char* TEST_IMAGE_FILE_NAME           = TEST_RESOURCE_DIR "/gallery-small-1.jpg";
const char* TEST_BROKEN_IMAGE_FILE_NAME    = TEST_RESOURCE_DIR "/a-random-nonimage.jpg";
const char* TEST_LARGE_IMAGE_FILE_NAME     = TEST_RESOURCE_DIR "/tbcol.png";
const char* TEST_SMALL_IMAGE_FILE_NAME     = TEST_RESOURCE_DIR "/icon-edit.png";
const char* TEST_REMOTE_IMAGE_FILE_NAME    = "https://www.tizen.org/wp-content/themes/tizentheme/logo.png";
const char* TEST_INVALID_FILE_NAME         = TEST_RESOURCE_DIR "/invalid.jpg";
const char* TEST_REMOTE_INVALID_FILE_NAME  = "https://dali.test/invalid.png";
const char* TEST_MASK_IMAGE_FILE_NAME      = TEST_RESOURCE_DIR "/mask.png";
const char* TEST_ROTATED_IMAGE             = TEST_RESOURCE_DIR "/keyboard-Landscape.jpg";
const char* TEST_YUV420_IMAGE_FILE_NAME    = TEST_RESOURCE_DIR "/gallery-small-1-yuv420.jpg";
const char* TEST_YUVA_WEBP_IMAGE_FILE_NAME = TEST_RESOURCE_DIR "/application-icon-45.webp";
const char* TEST_N_PATCH_IMAGE_FILE_NAME   = TEST_RESOURCE_DIR "/heartsframe.9.png";

const char* TEST_COMPRESSED_ALPHA_IMAGE_FILE_NAME = TEST_RESOURCE_DIR "/RGBA_ASTC_4x4.ktx";

constexpr auto LOAD_IMAGE_YUV_PLANES_ENV         = "DALI_LOAD_IMAGE_YUV_PLANES";
constexpr auto ENABLE_DECODE_JPEG_TO_YUV_420_ENV = "DALI_ENABLE_DECODE_JPEG_TO_YUV_420";

constexpr auto DALI_DEBUG_IMAGE_VISUAL_SHADER_ENV = "DALI_DEBUG_IMAGE_VISUAL_SHADER";

constexpr auto DALI_DEBUG_IMAGE_VISUAL_SHADER_SCRIPT_FILE_NAME_ENV = "DALI_DEBUG_IMAGE_VISUAL_SHADER_SCRIPT_FILE_NAME";

const char* VALID_DEBUG_SHADER_SCRIPT =
  "{\n"
  "  \"version\": \"1.0.0\",\n"
  "  \"maximumColorRate\": 0.5,\n"
  "  \"extraVaryings\": [\"mediump vec3 vDebug;\"],\n"
  "  \"extraUniforms\": \"mediump float uDebug;\",\n"
  "  \"applyVaryingsCode\": \"vDebug = gl_Position.xyz / gl_Position.w;\",\n"
  "  \"redChannelCodes\":\n"
  "  {\n"
  "    \"triggerCode\":[\"return\",\" false;\"],\n"
  "    \"ratioCode\":\"return 0.0;\"\n"
  "  }\n"
  "}\n";

constexpr std::string_view THROW_EXCEPTION_STYLE_FILE_NAME = "throwException";

bool             gResourceReadySignalFired = false;
std::vector<int> gReadyIds                 = {};
void             ResourceReadySignal(Control control)
{
  gResourceReadySignalFired = true;
  gReadyIds.push_back(control.GetProperty<int>(Actor::Property::ID));
}
void ClearReadyIds()
{
  gReadyIds.clear();
}

Actor CreateActorWithImageVisual(const Property::Map& map)
{
  VisualFactory     factory   = VisualFactory::Get();
  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  Visual::Base      visual    = factory.CreateVisual(map);
  DALI_TEST_CHECK(visual);
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);
  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);
  return actor;
}

Visual::Base CreateVisualWithPolicy(const char* url, Property::Index key, const Property::Value& value)
{
  VisualFactory factory = VisualFactory::Get();

  Property::Map propertyMap;
  propertyMap.Insert(Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, url);
  propertyMap.Insert(ImageVisual::Property::DESIRED_WIDTH, 20);
  propertyMap.Insert(ImageVisual::Property::DESIRED_HEIGHT, 30);
  propertyMap.Insert(key, value);

  return factory.CreateVisual(propertyMap);
}

} // namespace

static void TestMixColor(Visual::Base visual, Property::Index mixColorIndex, const Vector4& testColor)
{
  Property::Map map;
  visual.CreatePropertyMap(map);
  Property::Value* value = map.Find(mixColorIndex);
  DALI_TEST_CHECK(value);
  Vector3 mixColor1;
  DALI_TEST_CHECK(value->Get(mixColor1));
  DALI_TEST_EQUALS(mixColor1, Vector3(testColor), 0.001, TEST_LOCATION);

  value = map.Find(Visual::Property::MIX_COLOR);
  DALI_TEST_CHECK(value);
  Vector4 mixColor2;
  DALI_TEST_CHECK(value->Get(mixColor2));
  DALI_TEST_EQUALS(mixColor2, testColor, 0.001, TEST_LOCATION);

  value = map.Find(Visual::Property::OPACITY);
  DALI_TEST_CHECK(value);
  float opacity;
  DALI_TEST_CHECK(value->Get(opacity));
  DALI_TEST_EQUALS(opacity, testColor.a, 0.001, TEST_LOCATION);
}

int UtcDaliImageVisualPropertyMap(void)
{
  ToolkitTestApplication application;
  tet_infoline("Request image visual with a Property::Map");

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);
  factory.SetPreMultiplyOnLoad(true);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_LARGE_IMAGE_FILE_NAME);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL, visual);

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);
  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  auto renderer = actor.GetRendererAt(0);

  // Note : renderer don't have "premultipliedAlpha" at pre multiplied alpha enabled. (Since shader hold it.)
  auto shader             = renderer.GetShader();
  auto preMultipliedIndex = shader.GetPropertyIndex("premultipliedAlpha");
  DALI_TEST_CHECK(preMultipliedIndex != Property::INVALID_INDEX);
  auto preMultipliedAlpha  = shader.GetProperty<float>(preMultipliedIndex);
  auto preMultipliedAlpha2 = renderer.GetProperty<bool>(Renderer::Property::BLEND_PRE_MULTIPLIED_ALPHA);
  DALI_TEST_EQUALS(preMultipliedAlpha, 1.0f, TEST_LOCATION);
  DALI_TEST_EQUALS(preMultipliedAlpha2, true, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);

  application.GetScene().Remove(actor);
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);

  END_TEST;
}

int UtcDaliImageVisualNoPremultipliedAlpha01(void)
{
  ToolkitTestApplication application;
  tet_infoline("Request image visual without pre-multiplied alpha");

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);
  factory.SetPreMultiplyOnLoad(false);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_LARGE_IMAGE_FILE_NAME);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);
  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  auto renderer = actor.GetRendererAt(0);

  // Note : renderer now have "premultipliedAlpha" since pre multiplied alpha disabled.
  auto preMultipliedIndex = renderer.GetPropertyIndex("premultipliedAlpha");
  DALI_TEST_CHECK(preMultipliedIndex != Property::INVALID_INDEX);
  auto preMultipliedAlpha  = renderer.GetProperty<float>(preMultipliedIndex);
  auto preMultipliedAlpha2 = renderer.GetProperty<bool>(Renderer::Property::BLEND_PRE_MULTIPLIED_ALPHA);

  DALI_TEST_EQUALS(preMultipliedAlpha, 0.0f, TEST_LOCATION);
  DALI_TEST_EQUALS(preMultipliedAlpha2, false, TEST_LOCATION);

  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);

  application.GetScene().Remove(actor);
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);

  END_TEST;
}

int UtcDaliImageVisualNoPremultipliedAlpha02(void)
{
  ToolkitTestApplication application;
  tet_infoline("Request image visual with alpha channel and compressed format");

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_COMPRESSED_ALPHA_IMAGE_FILE_NAME);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);
  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  auto renderer = actor.GetRendererAt(0);

  // Note : renderer now have "premultipliedAlpha" since pre multiplied alpha disabled.
  auto preMultipliedIndex = renderer.GetPropertyIndex("premultipliedAlpha");
  DALI_TEST_CHECK(preMultipliedIndex != Property::INVALID_INDEX);
  auto preMultipliedAlpha  = renderer.GetProperty<float>(preMultipliedIndex);
  auto preMultipliedAlpha2 = renderer.GetProperty<bool>(Renderer::Property::BLEND_PRE_MULTIPLIED_ALPHA);

  DALI_TEST_EQUALS(preMultipliedAlpha, 0.0f, TEST_LOCATION);
  DALI_TEST_EQUALS(preMultipliedAlpha2, false, TEST_LOCATION);

  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);

  int srcFactorRgb    = renderer.GetProperty<int>(Renderer::Property::BLEND_FACTOR_SRC_RGB);
  int destFactorRgb   = renderer.GetProperty<int>(Renderer::Property::BLEND_FACTOR_DEST_RGB);
  int srcFactorAlpha  = renderer.GetProperty<int>(Renderer::Property::BLEND_FACTOR_SRC_ALPHA);
  int destFactorAlpha = renderer.GetProperty<int>(Renderer::Property::BLEND_FACTOR_DEST_ALPHA);
  DALI_TEST_CHECK(srcFactorRgb == BlendFactor::SRC_ALPHA);
  DALI_TEST_CHECK(destFactorRgb == BlendFactor::ONE_MINUS_SRC_ALPHA);
  DALI_TEST_CHECK(srcFactorAlpha == BlendFactor::ONE);
  DALI_TEST_CHECK(destFactorAlpha == BlendFactor::ONE_MINUS_SRC_ALPHA);

  textureTrace.Reset();

  // Make a new visual with the same image
  Visual::Base newVisual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(newVisual);

  DummyControl      newActor     = DummyControl::New();
  DummyControlImpl& newDummyImpl = static_cast<DummyControlImpl&>(newActor.GetImplementation());
  newDummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, newVisual);

  newActor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  DALI_TEST_EQUALS(newActor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(newActor);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(newActor.GetRendererCount(), 1u, TEST_LOCATION);
  auto newRenderer   = newActor.GetRendererAt(0);
  preMultipliedIndex = newRenderer.GetPropertyIndex("premultipliedAlpha");
  DALI_TEST_CHECK(preMultipliedIndex != Property::INVALID_INDEX);
  preMultipliedAlpha  = newRenderer.GetProperty<float>(preMultipliedIndex);
  preMultipliedAlpha2 = newRenderer.GetProperty<bool>(Renderer::Property::BLEND_PRE_MULTIPLIED_ALPHA);

  DALI_TEST_EQUALS(preMultipliedAlpha, 0.0f, TEST_LOCATION);
  DALI_TEST_EQUALS(preMultipliedAlpha2, false, TEST_LOCATION);

  srcFactorRgb    = newRenderer.GetProperty<int>(Renderer::Property::BLEND_FACTOR_SRC_RGB);
  destFactorRgb   = newRenderer.GetProperty<int>(Renderer::Property::BLEND_FACTOR_DEST_RGB);
  srcFactorAlpha  = newRenderer.GetProperty<int>(Renderer::Property::BLEND_FACTOR_SRC_ALPHA);
  destFactorAlpha = newRenderer.GetProperty<int>(Renderer::Property::BLEND_FACTOR_DEST_ALPHA);
  DALI_TEST_CHECK(srcFactorRgb == BlendFactor::SRC_ALPHA);
  DALI_TEST_CHECK(destFactorRgb == BlendFactor::ONE_MINUS_SRC_ALPHA);
  DALI_TEST_CHECK(srcFactorAlpha == BlendFactor::ONE);
  DALI_TEST_CHECK(destFactorAlpha == BlendFactor::ONE_MINUS_SRC_ALPHA);

  application.GetScene().Remove(actor);
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);

  END_TEST;
}

int UtcDaliImageVisualRemoteImageLoad(void)
{
  ToolkitTestApplication application;
  tet_infoline("Request remote image visual with a Property::Map");

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_REMOTE_IMAGE_FILE_NAME);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);
  application.SendNotification();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);

  application.GetScene().Remove(actor);
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);

  END_TEST;
}

int UtcDaliImageVisualWithFrameBufferPreMultipliedAlpha01(void)
{
  ToolkitTestApplication application;
  tet_infoline("Use FrameBuffer as url");

  uint32_t    width(64);
  uint32_t    height(64);
  FrameBuffer frameBuffer = Dali::FrameBuffer::New(width, height, FrameBuffer::Attachment::NONE);

  DALI_TEST_CHECK(frameBuffer);
  ImageUrl imageUrl = Dali::Toolkit::ImageUrlUtils::GenerateUrl(frameBuffer, Pixel::Format::RGBA8888, width, height);
  String   url      = imageUrl.GetUrl();

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, url);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);

  application.SendNotification();
  application.Render(16);

  Renderer renderer = actor.GetRendererAt(0);

  // Check whether preMultipliedAlpha is true.
  auto preMultipliedAlpha = renderer.GetProperty<bool>(Renderer::Property::BLEND_PRE_MULTIPLIED_ALPHA);
  DALI_TEST_EQUALS(preMultipliedAlpha, true, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualWithFrameBufferPreMultipliedAlpha02(void)
{
  ToolkitTestApplication application;
  tet_infoline("Use FrameBuffer as url");

  uint32_t    width(64);
  uint32_t    height(64);
  FrameBuffer frameBuffer = Dali::FrameBuffer::New(width, height, FrameBuffer::Attachment::NONE);

  DALI_TEST_CHECK(frameBuffer);

  Texture texture = Texture::New(TextureType::TEXTURE_2D, Pixel::RGBA8888, width, height);
  frameBuffer.AttachColorTexture(texture);

  ImageUrl imageUrl = Dali::Toolkit::ImageUrlUtils::GenerateUrl(frameBuffer, 0u);
  String   url      = imageUrl.GetUrl();

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, url);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);

  application.SendNotification();
  application.Render(16);

  Renderer renderer = actor.GetRendererAt(0);

  // Check whether preMultipliedAlpha is true.
  auto preMultipliedAlpha = renderer.GetProperty<bool>(Renderer::Property::BLEND_PRE_MULTIPLIED_ALPHA);
  DALI_TEST_EQUALS(preMultipliedAlpha, true, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualWithPixelData(void)
{
  ToolkitTestApplication application;
  tet_infoline("Use PixelData as url");

  uint32_t width(64);
  uint32_t height(64);
  uint32_t bufferSize = width * height * Pixel::GetBytesPerPixel(Pixel::RGBA8888);

  uint8_t*  buffer    = reinterpret_cast<uint8_t*>(malloc(bufferSize));
  PixelData pixelData = PixelData::New(buffer, bufferSize, width, height, Pixel::RGBA8888, PixelData::FREE);

  DALI_TEST_CHECK(pixelData);

  ImageUrl imageUrl = Dali::Toolkit::ImageUrlUtils::GenerateUrl(pixelData);
  String   url      = imageUrl.GetUrl();

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, url);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);

  application.SendNotification();
  application.Render(16);

  Renderer renderer = actor.GetRendererAt(0);

  // Check whether preMultipliedAlpha is false.
  auto preMultipliedAlpha = renderer.GetProperty<bool>(Renderer::Property::BLEND_PRE_MULTIPLIED_ALPHA);
  DALI_TEST_EQUALS(preMultipliedAlpha, false, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualWithPixelDataPreMultipliedAlpha(void)
{
  ToolkitTestApplication application;
  tet_infoline("Use PixelData as url");

  uint32_t width(64);
  uint32_t height(64);
  uint32_t bufferSize = width * height * Pixel::GetBytesPerPixel(Pixel::RGBA8888);

  uint8_t*  buffer    = reinterpret_cast<uint8_t*>(malloc(bufferSize));
  PixelData pixelData = PixelData::New(buffer, bufferSize, width, height, Pixel::RGBA8888, PixelData::FREE);

  DALI_TEST_CHECK(pixelData);

  ImageUrl     imageUrl = Dali::Toolkit::ImageUrlUtils::GenerateUrl(pixelData, true);
  Dali::String url      = imageUrl.GetUrl();

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, url);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);

  application.SendNotification();
  application.Render(16);

  Renderer renderer = actor.GetRendererAt(0);

  // Check whether preMultipliedAlpha is true.
  auto preMultipliedAlpha = renderer.GetProperty<bool>(Renderer::Property::BLEND_PRE_MULTIPLIED_ALPHA);
  DALI_TEST_EQUALS(preMultipliedAlpha, true, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualExternalTextureFollowsTexturePreMultipliedAlpha(void)
{
  ToolkitTestApplication application;
  tet_infoline("An external texture is blended the way it holds its pixels, whatever the visual requested");

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  struct Case
  {
    bool pixelDataDeclares; ///< Whether the pixel data itself reports pre-multiplied alpha
    bool urlDeclares;       ///< Whether pre-multiplied alpha is declared when the url is generated
    bool requested;         ///< Whether the visual asks for pre-multiplied alpha
  };
  const Case cases[] = {
    {false, true, true},
    {false, true, false},
    {false, false, true},
    {false, false, false},
    {true, false, true},
    {true, false, false},
  };

  // Keep every url until the end, so that an external texture id is not handed out twice.
  std::vector<ImageUrl> imageUrls;

  for(const auto& testCase : cases)
  {
    tet_printf("pixelDataDeclares : %d, urlDeclares : %d, requested : %d\n", testCase.pixelDataDeclares, testCase.urlDeclares, testCase.requested);
    const bool expected = testCase.pixelDataDeclares || testCase.urlDeclares;

    uint32_t width(64);
    uint32_t height(64);
    uint32_t bufferSize = width * height * Pixel::GetBytesPerPixel(Pixel::RGBA8888);

    uint8_t*  buffer    = reinterpret_cast<uint8_t*>(malloc(bufferSize));
    PixelData pixelData = PixelData::New(buffer, bufferSize, width, height, 0u, Pixel::RGBA8888, PixelData::FREE, testCase.pixelDataDeclares);
    DALI_TEST_CHECK(pixelData);

    imageUrls.push_back(Dali::Toolkit::ImageUrlUtils::GenerateUrl(pixelData, testCase.urlDeclares));

    Property::Map propertyMap;
    propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
    propertyMap.Insert(ImageVisual::Property::URL, imageUrls.back().GetUrl());
    propertyMap.Insert(Toolkit::Visual::Property::PREMULTIPLIED_ALPHA, testCase.requested);

    Visual::Base visual = factory.CreateVisual(propertyMap);
    DALI_TEST_CHECK(visual);

    DummyControl      actor     = DummyControl::New();
    DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
    dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

    application.GetScene().Add(actor);
    DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);

    application.SendNotification();
    application.Render(16);

    Renderer renderer = actor.GetRendererAt(0);
    DALI_TEST_EQUALS(renderer.GetProperty<bool>(Renderer::Property::BLEND_PRE_MULTIPLIED_ALPHA), expected, TEST_LOCATION);

    Property::Map resultMap;
    visual.CreatePropertyMap(resultMap);
    Property::Value* value = resultMap.Find(Visual::Property::PREMULTIPLIED_ALPHA);
    DALI_TEST_CHECK(value);
    DALI_TEST_EQUALS(value->Get<bool>(), expected, TEST_LOCATION);

    actor.Unparent();
  }

  END_TEST;
}

int UtcDaliImageVisualWithPixelDataMasking01(void)
{
  ToolkitTestApplication application;
  tet_infoline("Load external texture with mask");

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  uint32_t width(64);
  uint32_t height(64);
  uint32_t bufferSize = width * height * Pixel::GetBytesPerPixel(Pixel::RGBA8888);

  uint8_t*  buffer    = reinterpret_cast<uint8_t*>(malloc(bufferSize));
  PixelData pixelData = PixelData::New(buffer, bufferSize, width, height, Pixel::RGBA8888, PixelData::FREE);

  DALI_TEST_CHECK(pixelData);

  ImageUrl imageUrl = Dali::Toolkit::ImageUrlUtils::GenerateUrl(pixelData);
  String   url      = imageUrl.GetUrl();

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, url);
  propertyMap.Insert(ImageVisual::Property::ALPHA_MASK_URL, TEST_MASK_IMAGE_FILE_NAME);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  Property::Map testMap;
  visual.CreatePropertyMap(testMap);
  DALI_TEST_EQUALS(*testMap.Find(ImageVisual::Property::ALPHA_MASK_URL), Property::Value(TEST_MASK_IMAGE_FILE_NAME), TEST_LOCATION);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);
  application.SendNotification();
  application.Render(16);
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);

  // Update result map after load completed.
  visual.CreatePropertyMap(testMap);

  Renderer renderer = actor.GetRendererAt(0);

  //Check visual property
  DALI_TEST_EQUALS(*testMap.Find(Visual::Property::PREMULTIPLIED_ALPHA), Property::Value(false), TEST_LOCATION);

  // Check whether preMultipliedAlpha is false.
  auto preMultipliedAlpha = renderer.GetProperty<bool>(Renderer::Property::BLEND_PRE_MULTIPLIED_ALPHA);
  DALI_TEST_EQUALS(preMultipliedAlpha, false, TEST_LOCATION);

  dummyImpl.UnregisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1);
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualWithPixelDataMasking02(void)
{
  ToolkitTestApplication application;
  tet_infoline("Load premultiplied external texture with mask");

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  uint32_t width(64);
  uint32_t height(64);
  uint32_t bufferSize = width * height * Pixel::GetBytesPerPixel(Pixel::RGBA8888);

  uint8_t*  buffer    = reinterpret_cast<uint8_t*>(malloc(bufferSize));
  PixelData pixelData = PixelData::New(buffer, bufferSize, width, height, Pixel::RGBA8888, PixelData::FREE);

  DALI_TEST_CHECK(pixelData);

  ImageUrl imageUrl = Dali::Toolkit::ImageUrlUtils::GenerateUrl(pixelData, true);
  String   url      = imageUrl.GetUrl();

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, url);
  propertyMap.Insert(ImageVisual::Property::ALPHA_MASK_URL, TEST_MASK_IMAGE_FILE_NAME);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  Property::Map testMap;
  visual.CreatePropertyMap(testMap);
  DALI_TEST_EQUALS(*testMap.Find(ImageVisual::Property::ALPHA_MASK_URL), Property::Value(TEST_MASK_IMAGE_FILE_NAME), TEST_LOCATION);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);
  application.SendNotification();
  application.Render(16);
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);

  // Update result map after load completed.
  visual.CreatePropertyMap(testMap);

  Renderer renderer = actor.GetRendererAt(0);

  //Check visual property
  DALI_TEST_EQUALS(*testMap.Find(Visual::Property::PREMULTIPLIED_ALPHA), Property::Value(true), TEST_LOCATION);

  // Check whether preMultipliedAlpha is true.
  auto preMultipliedAlpha = renderer.GetProperty<bool>(Renderer::Property::BLEND_PRE_MULTIPLIED_ALPHA);
  DALI_TEST_EQUALS(preMultipliedAlpha, true, TEST_LOCATION);

  dummyImpl.UnregisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1);
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualWithPixelDataMasking03(void)
{
  ToolkitTestApplication application;
  tet_infoline("Load external texture with invalid mask file");

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  uint32_t width(64);
  uint32_t height(64);
  uint32_t bufferSize = width * height * Pixel::GetBytesPerPixel(Pixel::RGBA8888);

  uint8_t*  buffer    = reinterpret_cast<uint8_t*>(malloc(bufferSize));
  PixelData pixelData = PixelData::New(buffer, bufferSize, width, height, Pixel::RGBA8888, PixelData::FREE);

  DALI_TEST_CHECK(pixelData);

  ImageUrl imageUrl = Dali::Toolkit::ImageUrlUtils::GenerateUrl(pixelData);
  String   url      = imageUrl.GetUrl();

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, url);
  propertyMap.Insert(ImageVisual::Property::ALPHA_MASK_URL, TEST_INVALID_FILE_NAME);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  Property::Map testMap;
  visual.CreatePropertyMap(testMap);
  DALI_TEST_EQUALS(*testMap.Find(ImageVisual::Property::ALPHA_MASK_URL), Property::Value(TEST_INVALID_FILE_NAME), TEST_LOCATION);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);
  application.SendNotification();
  application.Render(16);
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);

  // Update result map after load completed.
  visual.CreatePropertyMap(testMap);

  Renderer renderer = actor.GetRendererAt(0);

  //Check visual property
  DALI_TEST_EQUALS(*testMap.Find(Visual::Property::PREMULTIPLIED_ALPHA), Property::Value(false), TEST_LOCATION);

  // Check whether preMultipliedAlpha is false.
  auto preMultipliedAlpha = renderer.GetProperty<bool>(Renderer::Property::BLEND_PRE_MULTIPLIED_ALPHA);
  DALI_TEST_EQUALS(preMultipliedAlpha, false, TEST_LOCATION);

  dummyImpl.UnregisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1);
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualWithPixelDataMasking04(void)
{
  ToolkitTestApplication application;
  tet_infoline("Load external texture with external texture mask");

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  uint32_t width(64);
  uint32_t height(64);
  uint32_t bufferSize = width * height * Pixel::GetBytesPerPixel(Pixel::RGBA8888);

  uint8_t*  buffer    = reinterpret_cast<uint8_t*>(malloc(bufferSize));
  PixelData pixelData = PixelData::New(buffer, bufferSize, width, height, Pixel::RGBA8888, PixelData::FREE);

  DALI_TEST_CHECK(pixelData);

  ImageUrl imageUrl = Dali::Toolkit::ImageUrlUtils::GenerateUrl(pixelData);
  String   url      = imageUrl.GetUrl();

  uint8_t*  anotherBuffer = reinterpret_cast<uint8_t*>(malloc(bufferSize));
  PixelData maskPixelData = PixelData::New(anotherBuffer, bufferSize, width, height, Pixel::RGBA8888, PixelData::FREE);
  ImageUrl  maskImageUrl  = Dali::Toolkit::ImageUrlUtils::GenerateUrl(maskPixelData);
  String    maskUrl       = maskImageUrl.GetUrl();

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, url);
  propertyMap.Insert(ImageVisual::Property::ALPHA_MASK_URL, maskUrl);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  Property::Map testMap;
  visual.CreatePropertyMap(testMap);
  DALI_TEST_EQUALS(*testMap.Find(ImageVisual::Property::ALPHA_MASK_URL), Property::Value(maskUrl), TEST_LOCATION);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);
  application.SendNotification();
  application.Render(16);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);

  // Update result map after load completed.
  visual.CreatePropertyMap(testMap);

  Renderer renderer = actor.GetRendererAt(0);

  //Check visual property
  DALI_TEST_EQUALS(*testMap.Find(Visual::Property::PREMULTIPLIED_ALPHA), Property::Value(false), TEST_LOCATION);

  // Check whether preMultipliedAlpha is false.
  auto preMultipliedAlpha = renderer.GetProperty<bool>(Renderer::Property::BLEND_PRE_MULTIPLIED_ALPHA);
  DALI_TEST_EQUALS(preMultipliedAlpha, false, TEST_LOCATION);

  dummyImpl.UnregisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1);
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualWithPixelDataMasking05(void)
{
  ToolkitTestApplication application;
  tet_infoline("Load image with external texture mask");

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  uint32_t width(64);
  uint32_t height(64);
  uint32_t bufferSize = width * height * Pixel::GetBytesPerPixel(Pixel::RGBA8888);

  uint8_t*  buffer    = reinterpret_cast<uint8_t*>(malloc(bufferSize));
  PixelData pixelData = PixelData::New(buffer, bufferSize, width, height, Pixel::RGBA8888, PixelData::FREE);

  DALI_TEST_CHECK(pixelData);

  ImageUrl imageUrl = Dali::Toolkit::ImageUrlUtils::GenerateUrl(pixelData);
  String   url      = imageUrl.GetUrl();

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_IMAGE_FILE_NAME);
  propertyMap.Insert(ImageVisual::Property::ALPHA_MASK_URL, url);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  Property::Map testMap;
  visual.CreatePropertyMap(testMap);
  DALI_TEST_EQUALS(*testMap.Find(ImageVisual::Property::ALPHA_MASK_URL), Property::Value(url), TEST_LOCATION);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);
  application.SendNotification();
  application.Render(16);
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);

  dummyImpl.UnregisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1);
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualWithPixelDataMaskingSynchronously(void)
{
  ToolkitTestApplication application;
  tet_infoline("Load synchronously external texture with mask");

  uint32_t width(64);
  uint32_t height(64);
  uint32_t bufferSize = width * height * Pixel::GetBytesPerPixel(Pixel::RGBA8888);

  uint8_t*  buffer    = reinterpret_cast<uint8_t*>(malloc(bufferSize));
  PixelData pixelData = PixelData::New(buffer, bufferSize, width, height, Pixel::RGBA8888, PixelData::FREE);

  DALI_TEST_CHECK(pixelData);

  ImageUrl imageUrl = Dali::Toolkit::ImageUrlUtils::GenerateUrl(pixelData);
  String   url      = imageUrl.GetUrl();

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, url);
  propertyMap.Insert(ImageVisual::Property::ALPHA_MASK_URL, TEST_MASK_IMAGE_FILE_NAME);
  propertyMap.Insert(ImageVisual::Property::SYNCHRONOUS_LOADING, true);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  Property::Map testMap;
  visual.CreatePropertyMap(testMap);
  DALI_TEST_EQUALS(*testMap.Find(ImageVisual::Property::ALPHA_MASK_URL), Property::Value(TEST_MASK_IMAGE_FILE_NAME), TEST_LOCATION);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);

  application.SendNotification();
  application.Render(16);

  END_TEST;
}

int UtcDaliImageVisualWithNativeImage(void)
{
  ToolkitTestApplication application;
  tet_infoline("Use Native Image as url");

  NativeImagePtr nativeImage = NativeImage::New(500, 500, NativeImage::COLOR_DEPTH_DEFAULT);
  ImageUrl       imageUrl    = Dali::Toolkit::ImageUrlUtils::GenerateUrl(nativeImage);
  String         url         = imageUrl.GetUrl();

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, url);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);

  application.SendNotification();
  application.Render(16);

  Renderer renderer = actor.GetRendererAt(0);
  Shader   shader   = renderer.GetShader();

  Property::Value value = shader.GetProperty(Shader::Property::PROGRAM);
  DALI_TEST_CHECK(value.GetType() == Property::MAP);
  const Property::Map* outMap         = value.GetMap();
  String               fragmentShader = (*outMap)["fragment"].Get<Dali::String>();
  std::string          fragmentShaderString(fragmentShader.CStr(), fragmentShader.Size());
  const char*          fragmentPrefix = Dali::NativeImageTest::GetCustomFragmentPrefix();
  size_t               pos            = fragmentShaderString.find(fragmentPrefix);

  DALI_TEST_EQUALS(pos != std::string::npos, true, TEST_LOCATION);

  // Check whether preMultipliedAlpha is false.
  auto preMultipliedAlpha = renderer.GetProperty<bool>(Renderer::Property::BLEND_PRE_MULTIPLIED_ALPHA);
  DALI_TEST_EQUALS(preMultipliedAlpha, false, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualWithNativeImagePreMultipliedAlpha(void)
{
  ToolkitTestApplication application;
  tet_infoline("Use Native Image as url");

  NativeImagePtr nativeImage = NativeImage::New(500, 500, NativeImage::COLOR_DEPTH_DEFAULT);
  ImageUrl       imageUrl    = Dali::Toolkit::ImageUrlUtils::GenerateUrl(nativeImage, true);
  String         url         = imageUrl.GetUrl();

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, url);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);

  application.SendNotification();
  application.Render(16);

  Renderer renderer = actor.GetRendererAt(0);
  Shader   shader   = renderer.GetShader();

  Property::Value value = shader.GetProperty(Shader::Property::PROGRAM);
  DALI_TEST_CHECK(value.GetType() == Property::MAP);
  const Property::Map* outMap         = value.GetMap();
  Dali::String         fragmentShader = (*outMap)["fragment"].Get<Dali::String>();
  std::string          fragmentShaderStr(fragmentShader.CStr(), fragmentShader.Size());

  const char* fragmentPrefix = Dali::NativeImageTest::GetCustomFragmentPrefix();
  size_t      pos            = fragmentShaderStr.find(fragmentPrefix);

  DALI_TEST_EQUALS(pos != std::string::npos, true, TEST_LOCATION);

  // Check whether preMultipliedAlpha is true.
  auto preMultipliedAlpha = renderer.GetProperty<bool>(Renderer::Property::BLEND_PRE_MULTIPLIED_ALPHA);
  DALI_TEST_EQUALS(preMultipliedAlpha, true, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualWithNativeImageCustomShader(void)
{
  ToolkitTestApplication application;
  tet_infoline("Use Native Image as url and Use custom shader");

  NativeImagePtr nativeImage = NativeImage::New(500, 500, NativeImage::COLOR_DEPTH_DEFAULT);
  ImageUrl       imageUrl    = Dali::Toolkit::ImageUrlUtils::GenerateUrl(nativeImage, true);
  String         url         = imageUrl.GetUrl();

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  Property::Map shaderMap;
  const String  customVertexShaderSource                        = "Foobar";
  const String  customFragmentShaderSource                      = "Foobar";
  shaderMap[Toolkit::Visual::Shader::Property::FRAGMENT_SHADER] = customFragmentShaderSource;
  shaderMap[Toolkit::Visual::Shader::Property::VERTEX_SHADER]   = customVertexShaderSource;

  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(Toolkit::Visual::Property::SHADER, shaderMap);
  propertyMap.Insert(ImageVisual::Property::URL, url);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  actor.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);

  application.SendNotification();
  application.Render(16);

  Renderer renderer = actor.GetRendererAt(0);
  Shader   shader   = renderer.GetShader();

  Property::Value value = shader.GetProperty(Shader::Property::PROGRAM);
  DALI_TEST_CHECK(value.GetType() == Property::MAP);
  const Property::Map* outMap               = value.GetMap();
  String               fragmentShaderSource = (*outMap)["fragment"].Get<Dali::String>();
  String               vertexShaderSource   = (*outMap)["vertex"].Get<Dali::String>();

  // Compare vertex shader is equal
  DALI_TEST_EQUALS(customVertexShaderSource, vertexShaderSource, TEST_LOCATION);

  // Check fragment shader changed
  const char* fragmentPrefix = Dali::NativeImageTest::GetCustomFragmentPrefix();
  std::string fragmentShaderString(fragmentShaderSource.CStr(), fragmentShaderSource.Size());

  size_t pos = fragmentShaderString.find(fragmentPrefix);

  DALI_TEST_EQUALS(pos != std::string::npos, true, TEST_LOCATION);

  DALI_TEST_EQUALS(String(fragmentPrefix) + customFragmentShaderSource, fragmentShaderSource, TEST_LOCATION);

  // Check whether preMultipliedAlpha is true.
  // Note : The visual blends the way the texture holds its pixels, whatever shader draws it.
  auto preMultipliedAlpha = renderer.GetProperty<bool>(Renderer::Property::BLEND_PRE_MULTIPLIED_ALPHA);
  DALI_TEST_EQUALS(preMultipliedAlpha, true, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualWithNativeImageRemoved(void)
{
  ToolkitTestApplication application;
  tet_infoline("Use Native Image as url");

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  NativeImagePtr nativeImage = NativeImage::New(500, 500, NativeImage::COLOR_DEPTH_DEFAULT);
  ImageUrl       imageUrl    = Dali::Toolkit::ImageUrlUtils::GenerateUrl(nativeImage);
  String         url         = imageUrl.GetUrl();

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, url);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL, visual);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);
  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.CountMethod("DeleteTextures"), 0, TEST_LOCATION);

  tet_infoline("No delete texture because reference count is not zero");
  imageUrl.Reset();
  application.GetScene().Remove(actor);
  dummyImpl.UnregisterVisual(DummyControl::Property::TEST_VISUAL);
  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.CountMethod("DeleteTextures"), 0, TEST_LOCATION);

  tet_infoline("Delete texture because reference count is zero");
  visual.Reset();
  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(textureTrace.CountMethod("DeleteTextures"), 1, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualWithEncodedImageBuffer(void)
{
  ToolkitTestApplication application;
  tet_infoline("Use Encoded Image Buffer as url");

  EncodedImageBuffer rawBuffer = ConvertFileToEncodedImageBuffer(TEST_LARGE_IMAGE_FILE_NAME);
  ImageUrl           url       = Dali::Toolkit::ImageUrlUtils::GenerateUrl(rawBuffer);

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, url.GetUrl());

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);
  application.SendNotification();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);

  application.GetScene().Remove(actor);
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);

  END_TEST;
}

int UtcDaliImageVisualWithEncodedImageBufferRemoved(void)
{
  ToolkitTestApplication application;
  tet_infoline("Use Encoded Image Buffer as url");

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  EncodedImageBuffer rawBuffer = ConvertFileToEncodedImageBuffer(TEST_LARGE_IMAGE_FILE_NAME);
  ImageUrl           imageUrl  = Dali::Toolkit::ImageUrlUtils::GenerateUrl(rawBuffer);
  String             url       = imageUrl.GetUrl();

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, url);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL, visual);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);
  application.SendNotification();

  // Wait for decode buffer and make texture.
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.CountMethod("DeleteTextures"), 0, TEST_LOCATION);

  tet_infoline("Delete texture because there is no actor to use decoded texture");
  imageUrl.Reset();
  application.GetScene().Remove(actor);
  dummyImpl.UnregisterVisual(DummyControl::Property::TEST_VISUAL);
  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.CountMethod("DeleteTextures"), 1, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualTextureReuse1(void)
{
  ToolkitTestApplication application;
  tet_infoline("Request remote image visual with a Property::Map; request a second visual with the same property map - should reuse texture");

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_LARGE_IMAGE_FILE_NAME);
  propertyMap.Insert(ImageVisual::Property::RELEASE_POLICY, ImageVisual::ReleasePolicy::DETACHED);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);
  TraceCallStack& drawTrace = gl.GetDrawTrace();
  drawTrace.Enable(true);

  Actor actor = CreateActorWithImageVisual(propertyMap);
  application.GetScene().Add(actor);
  application.SendNotification();

  // Wait for image to load
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), true, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);
  DALI_TEST_EQUALS(drawTrace.FindMethod("DrawArrays"), true, TEST_LOCATION);
  textureTrace.Reset();
  drawTrace.Reset();

  Actor actor2 = CreateActorWithImageVisual(propertyMap);
  application.GetScene().Add(actor2);

  application.SendNotification(); // Send messages to update
  application.Render();           // process update and render
  application.SendNotification(); // process any signals to event

  DALI_TEST_EQUALS(actor2.GetRendererCount(), 1u, TEST_LOCATION);

  // Testing for texture re-use in gl side is not relevant - we are not using actual graphics
  // backend here, but test graphics backend.
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), false, TEST_LOCATION);
  DALI_TEST_EQUALS(drawTrace.CountMethod("DrawArrays"), 2, TEST_LOCATION);

  tet_infoline("Test that removing 1 actor doesn't delete the texture\n");

  application.GetScene().Remove(actor);
  application.SendNotification();
  application.Render();

  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);
  DALI_TEST_EQUALS(textureTrace.CountMethod("DeleteTextures"), 0, TEST_LOCATION);

  tet_infoline("Test that removing last actor does delete the texture\n");

  application.GetScene().Remove(actor2); // Detaches remaining ImageVisual
  application.SendNotification();
  application.Render();

  DALI_TEST_CHECK(actor2.GetRendererCount() == 0u);
  DALI_TEST_EQUALS(textureTrace.CountMethod("DeleteTextures"), 1, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualTextureReuse2(void)
{
  ToolkitTestApplication application;
  tet_infoline("Request remote image visual with a Property::Map; request a second visual with the same url but different property map - should create new texture");

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_REMOTE_IMAGE_FILE_NAME);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);
  TraceCallStack& drawTrace = gl.GetDrawTrace();
  drawTrace.Enable(true);

  Actor actor = CreateActorWithImageVisual(propertyMap);
  application.GetScene().Add(actor);
  application.SendNotification();

  // Wait for image to load
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), true, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);
  DALI_TEST_EQUALS(drawTrace.FindMethod("DrawArrays"), true, TEST_LOCATION);
  textureTrace.Reset();
  drawTrace.Reset();

  propertyMap.Insert(ImageVisual::Property::SAMPLING_MODE, Dali::SamplingMode::NEAREST);
  propertyMap.Insert(ImageVisual::Property::DESIRED_WIDTH, 100);
  propertyMap.Insert(ImageVisual::Property::DESIRED_HEIGHT, 100);
  Actor actor2 = CreateActorWithImageVisual(propertyMap);
  application.GetScene().Add(actor2);

  application.SendNotification();

  // Wait for image to load
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor2.GetRendererCount(), 1u, TEST_LOCATION);

  tet_infoline(
    "Test that 2 draw calls occur with 1 new texture gen/bind, i.e. both "
    "renderers are using different textures\n");

  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), true, TEST_LOCATION);
  DALI_TEST_EQUALS(drawTrace.CountMethod("DrawArrays"), 2, TEST_LOCATION);
  TraceCallStack::NamedParams tex1;
  tex1["texture"] << 1;
  TraceCallStack::NamedParams tex2;
  tex2["texture"] << 2;
  DALI_TEST_EQUALS(textureTrace.FindMethodAndParams("BindTexture", tex1), true, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethodAndParams("BindTexture", tex2), true, TEST_LOCATION);

  tet_infoline("Test that removing 1 actor deletes it's texture\n");

  application.GetScene().Remove(actor);
  application.SendNotification();
  application.Render();

  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);
  DALI_TEST_EQUALS(textureTrace.CountMethod("DeleteTextures"), 1, TEST_LOCATION);

  tet_infoline("Test that removing last actor deletes it's texture\n");

  application.GetScene().Remove(actor2);
  application.SendNotification();
  application.Render();

  DALI_TEST_CHECK(actor2.GetRendererCount() == 0u);
  DALI_TEST_EQUALS(textureTrace.CountMethod("DeleteTextures"), 2, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualCustomWrapModePixelArea(void)
{
  ToolkitTestApplication application;
  tet_infoline("Request image visual with a Property::Map, test custom wrap mode and pixel area");

  static std::vector<UniformData> customUniforms =
    {
      UniformData("pixelArea", Property::Type::VECTOR4),
      UniformData("wrapMode", Property::Type::VECTOR2),
    };

  TestGraphicsController& graphics = application.GetGraphicsController();
  graphics.AddCustomUniforms(customUniforms);

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  const int     width  = 34;
  const int     height = 34;
  const Vector4 pixelArea(-0.5f, -0.5f, 2.f, 2.f);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_SMALL_IMAGE_FILE_NAME);
  propertyMap.Insert(ImageVisual::Property::DESIRED_WIDTH, width);
  propertyMap.Insert(ImageVisual::Property::DESIRED_HEIGHT, height);
  propertyMap.Insert(ImageVisual::Property::SYNCHRONOUS_LOADING, true);
  propertyMap.Insert(ImageVisual::Property::PIXEL_AREA, pixelArea);
  propertyMap.Insert(ImageVisual::Property::WRAP_MODE_U, WrapMode::MIRRORED_REPEAT);
  propertyMap.Insert(ImageVisual::Property::WRAP_MODE_V, WrapMode::REPEAT);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);
  TraceCallStack& texParameterTrace = gl.GetTexParameterTrace();
  texParameterTrace.Enable(true);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);
  actor.SetProperty(Actor::Property::SIZE, Vector2(2000, 2000));
  actor.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  application.GetScene().Add(actor);

  // loading started
  application.SendNotification();
  application.Render();

  DALI_TEST_CHECK(actor.GetRendererCount() == 1u);

  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);

  std::stringstream out;
  out << std::hex << GL_TEXTURE_2D << ", " << GL_TEXTURE_WRAP_S << ", " << GL_MIRRORED_REPEAT;
  DALI_TEST_CHECK(texParameterTrace.FindMethodAndParams("TexParameteri", out.str()));
  out.str("");
  out << std::hex << GL_TEXTURE_2D << ", " << GL_TEXTURE_WRAP_T << ", " << GL_REPEAT;
  DALI_TEST_CHECK(texParameterTrace.FindMethodAndParams("TexParameteri", out.str()));

  // test the uniforms which used to handle the wrap mode
  Renderer renderer = actor.GetRendererAt(0u);
  DALI_TEST_CHECK(renderer);

  Property::Value pixelAreaValue = renderer.GetProperty(renderer.GetPropertyIndex("pixelArea"));
  DALI_TEST_EQUALS(pixelAreaValue.Get<Vector4>(), pixelArea, TEST_LOCATION);
  Vector4 pixelAreaUniform;
  DALI_TEST_CHECK(gl.GetUniformValue<Vector4>("pixelArea", pixelAreaUniform));
  DALI_TEST_EQUALS(pixelArea, pixelAreaUniform, Math::MACHINE_EPSILON_100, TEST_LOCATION);

  actor.Unparent();
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);

  END_TEST;
}

int UtcDaliImageVisualCustomWrapModePixelArea02(void)
{
  ToolkitTestApplication application;
  tet_infoline("Request image visual with a Property::Map, test custom wrap mode and pixel area");

  static std::vector<UniformData> customUniforms =
    {
      UniformData("pixelArea", Property::Type::VECTOR4),
      UniformData("wrapMode", Property::Type::VECTOR2),
    };

  TestGraphicsController& graphics = application.GetGraphicsController();
  graphics.AddCustomUniforms(customUniforms);

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  const int     width  = 34;
  const int     height = 34;
  const Vector4 pixelArea(-0.5f, -0.5f, 2.f, 2.f);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_SMALL_IMAGE_FILE_NAME);
  propertyMap.Insert(ImageVisual::Property::DESIRED_WIDTH, width);
  propertyMap.Insert(ImageVisual::Property::DESIRED_HEIGHT, height);
  propertyMap.Insert(ImageVisual::Property::SYNCHRONOUS_LOADING, false);
  propertyMap.Insert(ImageVisual::Property::PIXEL_AREA, pixelArea);
  propertyMap.Insert(ImageVisual::Property::WRAP_MODE_U, WrapMode::MIRRORED_REPEAT);
  propertyMap.Insert(ImageVisual::Property::WRAP_MODE_V, WrapMode::CLAMP_TO_EDGE);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);
  TraceCallStack& texParameterTrace = gl.GetTexParameterTrace();
  texParameterTrace.Enable(true);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);
  actor.SetProperty(Actor::Property::SIZE, Vector2(2000, 2000));
  actor.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  application.GetScene().Add(actor);

  // loading started
  application.SendNotification();
  application.Render();

  // Wait image load complete.
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_CHECK(actor.GetRendererCount() == 1u);

  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);

  // Following gl function should not be called
  std::stringstream out;
  out << std::hex << GL_TEXTURE_2D << ", " << GL_TEXTURE_WRAP_S << ", " << GL_MIRRORED_REPEAT;
  DALI_TEST_CHECK(texParameterTrace.FindMethodAndParams("TexParameteri", out.str()));
  out.str("");
  out << std::hex << GL_TEXTURE_2D << ", " << GL_TEXTURE_WRAP_T << ", " << GL_CLAMP_TO_EDGE;
  DALI_TEST_CHECK(texParameterTrace.FindMethodAndParams("TexParameteri", out.str()));

  // test the uniforms which used to handle the wrap mode
  Renderer renderer = actor.GetRendererAt(0u);
  DALI_TEST_CHECK(renderer);

  Property::Value pixelAreaValue = renderer.GetProperty(renderer.GetPropertyIndex("pixelArea"));
  DALI_TEST_EQUALS(pixelAreaValue.Get<Vector4>(), pixelArea, TEST_LOCATION);
  Vector4 pixelAreaUniform;
  DALI_TEST_CHECK(gl.GetUniformValue<Vector4>("pixelArea", pixelAreaUniform));
  DALI_TEST_EQUALS(pixelArea, pixelAreaUniform, Math::MACHINE_EPSILON_100, TEST_LOCATION);

  actor.Unparent();
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);

  END_TEST;
}

int UtcDaliImageVisualCustomWrapMode(void)
{
  ToolkitTestApplication application;
  tet_infoline("Request image visual with a Property::Map, test custom wrap mode and pixel area");

  static std::vector<UniformData> customUniforms =
    {
      UniformData("pixelArea", Property::Type::VECTOR4),
    };

  TestGraphicsController& graphics = application.GetGraphicsController();
  graphics.AddCustomUniforms(customUniforms);

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  const int     width  = 600;
  const int     height = 600;
  const Vector4 pixelArea(-0.5f, -0.5f, 2.f, 2.f);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_LARGE_IMAGE_FILE_NAME);
  propertyMap.Insert(ImageVisual::Property::DESIRED_WIDTH, width);
  propertyMap.Insert(ImageVisual::Property::DESIRED_HEIGHT, height);
  propertyMap.Insert(ImageVisual::Property::SYNCHRONOUS_LOADING, true);
  propertyMap.Insert(ImageVisual::Property::PIXEL_AREA, pixelArea);
  propertyMap.Insert(ImageVisual::Property::WRAP_MODE_U, WrapMode::MIRRORED_REPEAT);
  propertyMap.Insert(ImageVisual::Property::WRAP_MODE_V, WrapMode::REPEAT);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);
  textureTrace.EnableLogging(true);
  TraceCallStack& texParameterTrace = gl.GetTexParameterTrace();
  texParameterTrace.Enable(true);
  texParameterTrace.EnableLogging(true);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);
  actor.SetProperty(Actor::Property::SIZE, Vector2(2000, 2000));
  actor.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  application.GetScene().Add(actor);

  // loading started
  application.SendNotification();
  application.Render();
  application.SendNotification();

  DALI_TEST_CHECK(actor.GetRendererCount() == 1u);

  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);

  // The wrapping is handled by setting gl texture parameters
  std::stringstream out;
  out << std::hex << GL_TEXTURE_2D << ", " << GL_TEXTURE_WRAP_S << ", " << GL_MIRRORED_REPEAT;
  DALI_TEST_CHECK(texParameterTrace.FindMethodAndParams("TexParameteri", out.str()));
  out.str("");
  out << std::hex << GL_TEXTURE_2D << ", " << GL_TEXTURE_WRAP_T << ", " << GL_REPEAT;
  DALI_TEST_CHECK(texParameterTrace.FindMethodAndParams("TexParameteri", out.str()));

  // test the uniforms which used to handle the wrap mode
  Renderer renderer = actor.GetRendererAt(0u);
  DALI_TEST_CHECK(renderer);

  Property::Value pixelAreaValue = renderer.GetProperty(renderer.GetPropertyIndex("pixelArea"));
  DALI_TEST_EQUALS(pixelAreaValue.Get<Vector4>(), pixelArea, TEST_LOCATION);
  Vector4 pixelAreaUniform;
  DALI_TEST_CHECK(gl.GetUniformValue<Vector4>("pixelArea", pixelAreaUniform));
  DALI_TEST_EQUALS(pixelArea, pixelAreaUniform, Math::MACHINE_EPSILON_100, TEST_LOCATION);

  Property::Index wrapModeIndex = renderer.GetPropertyIndex("wrapMode");
  DALI_TEST_CHECK(wrapModeIndex == Property::INVALID_INDEX);

  actor.Unparent();
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);

  END_TEST;
}

int UtcDaliImageVisualAnimateMixColor(void)
{
  ToolkitTestApplication application;
  tet_infoline("Animate mix color");

  VisualFactory factory = VisualFactory::Get();
  Property::Map propertyMap;
  propertyMap.Insert(Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_COMPRESSED_ALPHA_IMAGE_FILE_NAME);
  propertyMap.Insert("mixColor", Color::BLUE);
  propertyMap.Insert(ImageVisual::Property::SYNCHRONOUS_LOADING, true);
  Visual::Base visual = factory.CreateVisual(propertyMap);

  DummyControl        actor     = DummyControl::New(true);
  Impl::DummyControl& dummyImpl = static_cast<Impl::DummyControl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL, visual);

  actor.SetProperty(Actor::Property::SIZE, Vector2(2000, 2000));
  actor.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  actor.SetProperty(Actor::Property::COLOR_MULTIPLIER, Color::BLACK);
  application.GetScene().Add(actor);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);

  Renderer renderer = actor.GetRendererAt(0);

  // @todo Should we add API to make this code work again?
  // Property::Index index = renderer.GetPropertyIndex( Visual::Property::MIX_COLOR );

  Property::Value blendModeValue = renderer.GetProperty(Renderer::Property::BLEND_MODE);
  DALI_TEST_EQUALS(blendModeValue.Get<int>(), (int)BlendMode::AUTO, TEST_LOCATION);

  const Vector4 TARGET_MIX_COLOR(1.0f, 0.0f, 0.0f, 0.5f);

  Property::Map map;
  map["target"]       = "testVisual";
  map["property"]     = "mixColor";
  map["initialValue"] = Color::MAGENTA;
  map["targetValue"]  = TARGET_MIX_COLOR;
  map["animator"]     = Property::Map()
                      .Add("alphaFunction", "LINEAR")
                      .Add("timePeriod", Property::Map().Add("delay", 0.0f).Add("duration", 4.0f));

  Dali::Toolkit::TransitionData transition = TransitionData::New(map);

  Animation animation = dummyImpl.CreateTransition(transition);

  animation.AnimateTo(Property(actor, Actor::Property::COLOR_MULTIPLIER), Color::WHITE);
  animation.Play();

  TestGlAbstraction& glAbstraction = application.GetGlAbstraction();
  glAbstraction.EnableEnableDisableCallTrace(true);
  TraceCallStack&    glEnableStack = glAbstraction.GetEnableDisableTrace();
  std::ostringstream blendStr;
  blendStr << std::hex << GL_BLEND;

  application.SendNotification();
  application.Render(0);     // Ensure animation starts
  application.Render(2000u); // Halfway point
  Vector4 testColor(1.0f, 0.0f, 0.5f, 0.75f);

  // uColor should be actor's color * mixColor.
  DALI_TEST_EQUALS(application.GetGlAbstraction().CheckUniformValue<Vector4>("uColor", Vector4(0.5f, 0.5f, 0.5f, 1.0f) * testColor), true, TEST_LOCATION);

  DALI_TEST_CHECK(glEnableStack.FindMethodAndParams("Enable", blendStr.str()));

  glEnableStack.Reset();

  application.SendNotification();
  application.Render(2000u);

  application.SendNotification();
  application.Render();
  application.SendNotification();

  DALI_TEST_EQUALS(actor.GetCurrentProperty<Vector4>(Actor::Property::COLOR_MULTIPLIER), Color::WHITE, TEST_LOCATION);
  DALI_TEST_EQUALS(application.GetGlAbstraction().CheckUniformValue<Vector4>("uColor", Color::WHITE * TARGET_MIX_COLOR), true, TEST_LOCATION);

  // (Don't test for caching of capabilities, toolkit uses Test graphics backend, not actual backend)

  TestMixColor(visual, Visual::Property::MIX_COLOR, TARGET_MIX_COLOR);

  END_TEST;
}

int UtcDaliImageVisualAnimateOpacity(void)
{
  ToolkitTestApplication application;
  tet_infoline("Animate image visual opacity");

  VisualFactory factory = VisualFactory::Get();
  Property::Map propertyMap;
  propertyMap.Insert(Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_IMAGE_FILE_NAME);
  propertyMap.Insert("opacity", 0.5f);
  propertyMap.Insert(ImageVisual::Property::SYNCHRONOUS_LOADING, true);
  Visual::Base visual = factory.CreateVisual(propertyMap);

  DummyControl        actor     = DummyControl::New(true);
  Impl::DummyControl& dummyImpl = static_cast<Impl::DummyControl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL, visual);

  actor.SetProperty(Actor::Property::SIZE, Vector2(2000, 2000));
  actor.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  actor.SetProperty(Actor::Property::COLOR_MULTIPLIER, Color::BLACK);
  application.GetScene().Add(actor);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);

  TestGlAbstraction& glAbstraction = application.GetGlAbstraction();
  glAbstraction.EnableEnableDisableCallTrace(true);
  TraceCallStack&    glEnableStack = glAbstraction.GetEnableDisableTrace();
  std::ostringstream blendStr;
  blendStr << std::hex << GL_BLEND;

  application.SendNotification();
  application.Render();

  DALI_TEST_CHECK(glEnableStack.FindMethodAndParams("Enable", blendStr.str()));

  {
    tet_infoline("Test that the opacity can be increased to full via animation, and that the blend mode is set appropriately at the start and end of the animation.");

    Property::Map map;
    map["target"]      = "testVisual";
    map["property"]    = "opacity";
    map["targetValue"] = 1.0f;
    map["animator"]    = Property::Map()
                        .Add("alphaFunction", "LINEAR")
                        .Add("timePeriod", Property::Map().Add("delay", 0.0f).Add("duration", 4.0f));

    Dali::Toolkit::TransitionData transition = TransitionData::New(map);
    Animation                     animation  = dummyImpl.CreateTransition(transition);
    animation.Play();

    glEnableStack.Reset();

    application.SendNotification();
    application.Render(0);          // Ensure animation starts
    application.Render(2000u);      // Halfway point through animation
    application.SendNotification(); // Handle any signals

    Vector4 color;
    DALI_TEST_CHECK(application.GetGlAbstraction().GetUniformValue<Vector4>("uColor", color));
    DALI_TEST_EQUALS(color.a, 0.75f, TEST_LOCATION);

    application.Render(2001u);      // end
    application.SendNotification(); // ensure animation finished signal is sent

    DALI_TEST_CHECK(application.GetGlAbstraction().GetUniformValue<Vector4>("uColor", color));
    DALI_TEST_EQUALS(color.a, 1.0f, TEST_LOCATION);

    // (Don't test for caching of capabilities, toolkit uses Test graphics backend, not actual backend)
    DALI_TEST_CHECK(glEnableStack.FindMethodAndParams("Disable", blendStr.str()));
  }

  {
    tet_infoline("Test that the opacity can be reduced via animation, and that the blend mode is set appropriately at the start and end of the animation.");

    Property::Map map;
    map["target"]      = "testVisual";
    map["property"]    = Visual::Property::OPACITY;
    map["targetValue"] = 0.1f;
    map["animator"]    = Property::Map()
                        .Add("alphaFunction", "LINEAR")
                        .Add("timePeriod", Property::Map().Add("delay", 0.0f).Add("duration", 4.0f));

    Dali::Toolkit::TransitionData transition = TransitionData::New(map);
    Animation                     animation  = dummyImpl.CreateTransition(transition);
    animation.Play();

    glEnableStack.Reset();

    application.SendNotification();
    application.Render(0);     // Ensure animation starts
    application.Render(2000u); // Halfway point
    application.SendNotification();

    Vector4 color;
    DALI_TEST_CHECK(application.GetGlAbstraction().GetUniformValue<Vector4>("uColor", color));
    DALI_TEST_EQUALS(color.a, 0.55f, TEST_LOCATION);

    DALI_TEST_CHECK(glEnableStack.FindMethodAndParams("Enable", blendStr.str()));

    glEnableStack.Reset();

    application.Render(2016u); // end
    application.SendNotification();

    DALI_TEST_CHECK(application.GetGlAbstraction().GetUniformValue<Vector4>("uColor", color));
    DALI_TEST_EQUALS(color.a, 0.1f, TEST_LOCATION);

    // (Don't test for caching of capabilities, toolkit uses Test graphics backend, not actual backend)
    DALI_TEST_CHECK(!glEnableStack.FindMethodAndParams("Disable", blendStr.str()));
  }

  END_TEST;
}

int UtcDaliImageVisualAnimateOpacity02(void)
{
  ToolkitTestApplication application;
  tet_infoline("Animate image visual opacity");

  VisualFactory factory = VisualFactory::Get();
  Property::Map propertyMap;
  propertyMap.Insert(Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_IMAGE_FILE_NAME);
  propertyMap.Insert("opacity", 0.5f);
  propertyMap.Insert(ImageVisual::Property::SYNCHRONOUS_LOADING, true);
  Visual::Base visual = factory.CreateVisual(propertyMap);

  DummyControl        actor     = DummyControl::New(true);
  Impl::DummyControl& dummyImpl = static_cast<Impl::DummyControl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL, visual);

  actor.SetProperty(Actor::Property::SIZE, Vector2(2000, 2000));
  actor.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  actor.SetProperty(Actor::Property::COLOR_MULTIPLIER, Color::BLACK);

  tet_infoline("Test that the opacity doesn't animate when actor not staged");

  Property::Array array;

  Property::Map map;
  map["target"]       = "testVisual";
  map["property"]     = "opacity";
  map["initialValue"] = 0.0f;
  map["targetValue"]  = 1.0f;
  map["animator"]     = Property::Map()
                      .Add("alphaFunction", "LINEAR")
                      .Add("timePeriod", Property::Map().Add("delay", 0.0f).Add("duration", 4.0f));

  Property::Map map2;
  map2["target"]      = "testVisual";
  map2["property"]    = "size";
  map2["targetValue"] = Vector2(1.0f, 1.0f);

  array.Add(map).Add(map2);

  Dali::Toolkit::TransitionData transition = TransitionData::New(array);
  Animation                     animation  = dummyImpl.CreateTransition(transition);

  application.GetScene().Add(actor);
  application.SendNotification();
  application.Render(0); // Ensure animation starts

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);

  Renderer        renderer       = actor.GetRendererAt(0);
  Property::Value blendModeValue = renderer.GetProperty(Renderer::Property::BLEND_MODE);
  DALI_TEST_EQUALS(blendModeValue.Get<int>(), (int)BlendMode::AUTO, TEST_LOCATION);

  animation = dummyImpl.CreateTransition(transition);
  animation.Play();

  TestGlAbstraction& glAbstraction = application.GetGlAbstraction();
  glAbstraction.EnableEnableDisableCallTrace(true);
  TraceCallStack&    glEnableStack = glAbstraction.GetEnableDisableTrace();
  std::ostringstream blendStr;
  blendStr << std::hex << GL_BLEND;

  application.SendNotification();
  application.Render(0);          // Ensure animation starts
  application.Render(2000u);      // Halfway point through animation
  application.SendNotification(); // Handle any signals

  DALI_TEST_CHECK(glEnableStack.FindMethodAndParams("Enable", blendStr.str()));

  Vector4 color;
  DALI_TEST_CHECK(application.GetGlAbstraction().GetUniformValue<Vector4>("uColor", color));
  DALI_TEST_EQUALS(color.a, 0.5f, TEST_LOCATION);

  glEnableStack.Reset();

  application.Render(2001u);      // end
  application.SendNotification(); // ensure animation finished signal is sent

  DALI_TEST_CHECK(application.GetGlAbstraction().GetUniformValue<Vector4>("uColor", color));
  DALI_TEST_EQUALS(color.a, 1.0f, TEST_LOCATION);

  DALI_TEST_CHECK(glEnableStack.FindMethodAndParams("Disable", blendStr.str()));

  END_TEST;
}

int UtcDaliImageVisualAnimatePixelArea(void)
{
  ToolkitTestApplication application;
  tet_infoline("ImageVisual animate pixel area");

  static std::vector<UniformData> customUniforms =
    {
      UniformData("pixelArea", Property::Type::VECTOR4),
    };

  TestGraphicsController& graphics = application.GetGraphicsController();
  graphics.AddCustomUniforms(customUniforms);

  VisualFactory factory = VisualFactory::Get();
  Property::Map propertyMap;
  propertyMap.Insert(Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_IMAGE_FILE_NAME);
  propertyMap.Insert("mixColor", Color::BLUE);
  propertyMap.Insert(ImageVisual::Property::SYNCHRONOUS_LOADING, true);
  Visual::Base visual = factory.CreateVisual(propertyMap);

  DummyControl        actor     = DummyControl::New(true);
  Impl::DummyControl& dummyImpl = static_cast<Impl::DummyControl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL, visual);

  actor.SetProperty(Actor::Property::SIZE, Vector2(2000, 2000));
  actor.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  actor.SetProperty(Actor::Property::COLOR_MULTIPLIER, Color::BLACK);
  application.GetScene().Add(actor);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);

  Renderer renderer = actor.GetRendererAt(0);
  // @todo Implement this feature?
  //Property::Index index = renderer.GetPropertyIndex( Visual::Property::MIX_COLOR );
  //tet_infoline("Test that the renderer has the mixColor property");
  //DALI_TEST_CHECK( index != Property::INVALID_INDEX );

  // TransitionData only takes string keys
  Property::Map map;
  map["target"]       = "testVisual";
  map["property"]     = "pixelArea";
  map["initialValue"] = Vector4(0, 0, 0, 1);
  map["targetValue"]  = Vector4(0, 0, 1, 1); // Animate width from zero to full
  map["animator"]     = Property::Map()
                      .Add("alphaFunction", "LINEAR")
                      .Add("timePeriod", Property::Map().Add("delay", 0.0f).Add("duration", 4.0f));

  Dali::Toolkit::TransitionData transition = TransitionData::New(map);

  Animation animation = dummyImpl.CreateTransition(transition);
  animation.AnimateTo(Property(actor, Actor::Property::COLOR_MULTIPLIER), Color::WHITE);
  animation.Play();

  application.SendNotification();
  application.Render(0);     // Ensure animation starts
  application.Render(2000u); // Halfway point

  DALI_TEST_EQUALS(application.GetGlAbstraction().CheckUniformValue<Vector4>("pixelArea", Vector4(0.0f, 0.0f, 0.5f, 1.0f)), true, TEST_LOCATION);

  application.Render(2000u); // End of animation

  DALI_TEST_EQUALS(application.GetGlAbstraction().CheckUniformValue<Vector4>("pixelArea", Vector4(0.0f, 0.0f, 1.0f, 1.0f)), true, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualTextureCancelRemoteLoad(void)
{
  ToolkitTestApplication application;
  tet_infoline("Request remote image visual, then destroy visual to cancel load");

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_REMOTE_IMAGE_FILE_NAME);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);
  TraceCallStack& drawTrace = gl.GetDrawTrace();
  drawTrace.Enable(true);

  Actor actor = CreateActorWithImageVisual(propertyMap);
  application.GetScene().Add(actor);
  application.SendNotification();

  application.GetScene().Remove(actor);
  application.SendNotification();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), false, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), false, TEST_LOCATION);
  DALI_TEST_EQUALS(drawTrace.FindMethod("DrawArrays"), false, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualTextureCancelAsyncLoad(void)
{
  ToolkitTestApplication application;
  tet_infoline("Load image asynchronously, cancel loading, then load again");

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_IMAGE_FILE_NAME);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);
  TraceCallStack& drawTrace = gl.GetDrawTrace();
  drawTrace.Enable(true);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::Property::BACKGROUND, visual);

  application.GetScene().Add(actor);

  // Cancel loading
  application.GetScene().Remove(actor);

  application.GetScene().Add(actor);

  // Create another visual with the same image
  visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  dummyImpl.RegisterVisual(Control::Property::BACKGROUND, visual);

  application.SendNotification();
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), true, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);
  DALI_TEST_EQUALS(drawTrace.FindMethod("DrawArrays"), true, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualSetInvalidAsyncImage(void)
{
  ToolkitTestApplication application;
  tet_infoline("Request image visual with invalid images - should draw broken.png");

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_INVALID_FILE_NAME);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);

  application.SendNotification();
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);

  application.GetScene().Remove(actor);
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);

  END_TEST;
}

int UtcDaliImageVisualSetInvalidSyncImage(void)
{
  ToolkitTestApplication application;
  tet_infoline("Request image visual with invalid images - should draw broken.png");

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_INVALID_FILE_NAME);
  propertyMap.Insert(ImageVisual::Property::SYNCHRONOUS_LOADING, true);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);

  application.SendNotification();
  application.Render();

  // Check resource status
  Visual::ResourceStatus status = actor.GetVisualResourceStatus(Control::CONTROL_PROPERTY_END_INDEX + 1);
  DALI_TEST_EQUALS(status, Visual::ResourceStatus::FAILED, TEST_LOCATION);

  // The broken image should be shown.
  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);

  application.GetScene().Remove(actor);
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);

  END_TEST;
}

int UtcDaliImageVisualSetInvalidRemoteImage(void)
{
  ToolkitTestApplication application;
  tet_infoline("Request image visual with invalid images - should draw broken.png");

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  // Local invalid file, asynchronous loading
  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_REMOTE_INVALID_FILE_NAME);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);

  application.SendNotification();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);

  application.GetScene().Remove(actor);
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);

  END_TEST;
}

int UtcDaliImageVisualSetInvalidImageWithDisabledBroken(void)
{
  ToolkitTestApplication application;
  tet_infoline("Request image visual with invalid images - should draw broken.png");

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  // Load invalid file
  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, "InvalidImage.png");

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);

  application.SendNotification();
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);

  application.GetScene().Remove(actor);
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);
  textureTrace.Reset();

  // Load invalid file with disabled broken
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, "InvalidImage.png");
  propertyMap.Insert(Toolkit::DevelImageVisual::Property::ENABLE_BROKEN_IMAGE, false);

  visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  actor                        = DummyControl::New();
  DummyControlImpl& dummyImpl2 = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl2.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);

  application.SendNotification();
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), false, TEST_LOCATION);

  application.GetScene().Remove(actor);
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);

  END_TEST;
}

int UtcDaliImageVisualAlphaMask01(void)
{
  ToolkitTestApplication application;
  tet_infoline("Request image visual with a Property::Map containing an Alpha mask");

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_LARGE_IMAGE_FILE_NAME);
  propertyMap.Insert(ImageVisual::Property::ALPHA_MASK_URL, TEST_MASK_IMAGE_FILE_NAME);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  Property::Map testMap;
  visual.CreatePropertyMap(testMap);
  DALI_TEST_EQUALS(*testMap.Find(ImageVisual::Property::ALPHA_MASK_URL), Property::Value(TEST_MASK_IMAGE_FILE_NAME), TEST_LOCATION);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), false, TEST_LOCATION);

  application.GetScene().Add(actor);
  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(3), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);

  dummyImpl.UnregisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1);
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualAlphaMask02(void)
{
  ToolkitTestApplication application;
  tet_infoline("Request image visual with a Property::Map containing an Alpha mask for GPU");

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_LARGE_IMAGE_FILE_NAME);
  propertyMap.Insert(ImageVisual::Property::ALPHA_MASK_URL, TEST_MASK_IMAGE_FILE_NAME);
  propertyMap.Insert(DevelImageVisual::Property::MASKING_TYPE, DevelImageVisual::MaskingType::MASKING_ON_RENDERING);
  propertyMap.Insert(DevelImageVisual::Property::CROP_TO_MASK, false);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  Property::Map testMap;
  visual.CreatePropertyMap(testMap);
  DALI_TEST_EQUALS(*testMap.Find(ImageVisual::Property::ALPHA_MASK_URL), Property::Value(TEST_MASK_IMAGE_FILE_NAME), TEST_LOCATION);
  DALI_TEST_EQUALS(*testMap.Find(DevelImageVisual::Property::MASKING_TYPE), Property::Value(DevelImageVisual::MaskingType::MASKING_ON_RENDERING), TEST_LOCATION);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), false, TEST_LOCATION);

  application.GetScene().Add(actor);
  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(2), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  Renderer   renderer = actor.GetRendererAt(0u);
  TextureSet textures = renderer.GetTextures();
  DALI_TEST_CHECK(textures);
  DALI_TEST_EQUALS(textures.GetTextureCount(), 2u, TEST_LOCATION);

  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);

  dummyImpl.UnregisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1);
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  auto index = renderer.GetPropertyIndex("maskTextureRatio");
  DALI_TEST_NOT_EQUALS(index, Property::INVALID_INDEX, 0.1f, TEST_LOCATION);
  DALI_TEST_EQUALS(renderer.GetProperty<Vector2>(index), Vector2::ONE, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualAlphaMask03(void)
{
  ToolkitTestApplication application;
  tet_infoline("Request image visual with a Property::Map containing an Alpha mask for GPU with fail case");

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_LARGE_IMAGE_FILE_NAME);
  propertyMap.Insert(ImageVisual::Property::ALPHA_MASK_URL, "dummy_path");
  propertyMap.Insert(DevelImageVisual::Property::MASKING_TYPE, DevelImageVisual::MaskingType::MASKING_ON_RENDERING);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  Property::Map testMap;
  visual.CreatePropertyMap(testMap);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), false, TEST_LOCATION);

  application.GetScene().Add(actor);
  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(2), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  Renderer   renderer = actor.GetRendererAt(0u);
  TextureSet textures = renderer.GetTextures();
  DALI_TEST_CHECK(textures);
  DALI_TEST_EQUALS(textures.GetTextureCount(), 1u, TEST_LOCATION);

  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);

  dummyImpl.UnregisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1);
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualSynchronousLoadAlphaMask01(void)
{
  ToolkitTestApplication application;
  tet_infoline("Request image visual with a Property::Map containing an Alpha mask with synchronous loading");

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_LARGE_IMAGE_FILE_NAME);
  propertyMap.Insert(ImageVisual::Property::ALPHA_MASK_URL, TEST_MASK_IMAGE_FILE_NAME);
  propertyMap.Insert(ImageVisual::Property::SYNCHRONOUS_LOADING, true);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  Property::Map testMap;
  visual.CreatePropertyMap(testMap);
  DALI_TEST_EQUALS(*testMap.Find(ImageVisual::Property::ALPHA_MASK_URL), Property::Value(TEST_MASK_IMAGE_FILE_NAME), TEST_LOCATION);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), false, TEST_LOCATION);

  application.GetScene().Add(actor);

  // Do not wait for any EventThreadTrigger in synchronous alpha mask.

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);

  dummyImpl.UnregisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1);
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualSynchronousLoadAlphaMask02(void)
{
  ToolkitTestApplication application;
  tet_infoline("Request image visual with a Property::Map containing an Alpha mask for GPU with synchronous loading");

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_LARGE_IMAGE_FILE_NAME);
  propertyMap.Insert(ImageVisual::Property::ALPHA_MASK_URL, TEST_MASK_IMAGE_FILE_NAME);
  propertyMap.Insert(ImageVisual::Property::SYNCHRONOUS_LOADING, true);
  propertyMap.Insert(DevelImageVisual::Property::MASKING_TYPE, DevelImageVisual::MaskingType::MASKING_ON_RENDERING);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  Property::Map testMap;
  visual.CreatePropertyMap(testMap);
  DALI_TEST_EQUALS(*testMap.Find(ImageVisual::Property::ALPHA_MASK_URL), Property::Value(TEST_MASK_IMAGE_FILE_NAME), TEST_LOCATION);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), false, TEST_LOCATION);

  application.GetScene().Add(actor);

  // Do not wait for any EventThreadTrigger in synchronous alpha mask.

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  Renderer   renderer = actor.GetRendererAt(0u);
  TextureSet textures = renderer.GetTextures();
  DALI_TEST_CHECK(textures);
  DALI_TEST_EQUALS(textures.GetTextureCount(), 2u, TEST_LOCATION);

  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);

  dummyImpl.UnregisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1);
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualRemoteAlphaMask(void)
{
  ToolkitTestApplication application;
  tet_infoline("Request image visual with a Property::Map containing an Alpha mask");

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  const String MASK_IMAGE = TEST_REMOTE_IMAGE_FILE_NAME;

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_IMAGE_FILE_NAME);
  propertyMap.Insert(ImageVisual::Property::ALPHA_MASK_URL, MASK_IMAGE);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  Property::Map testMap;
  visual.CreatePropertyMap(testMap);

  DALI_TEST_EQUALS(*testMap.Find(ImageVisual::Property::ALPHA_MASK_URL), Property::Value(MASK_IMAGE), TEST_LOCATION);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  DALI_TEST_EQUALS(actor.IsResourceReady(), false, TEST_LOCATION);

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);
  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(3), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualAlphaMaskCrop(void)
{
  ToolkitTestApplication application;
  tet_infoline("Request image visual with an Alpha mask and scale/cropping");

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_LARGE_IMAGE_FILE_NAME);
  propertyMap.Insert(ImageVisual::Property::ALPHA_MASK_URL, TEST_MASK_IMAGE_FILE_NAME);
  propertyMap.Insert(ImageVisual::Property::MASK_CONTENT_SCALE, 1.6f);
  propertyMap.Insert(ImageVisual::Property::CROP_TO_MASK, true);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  Property::Map testMap;
  visual.CreatePropertyMap(testMap);
  DALI_TEST_EQUALS(*testMap.Find(ImageVisual::Property::ALPHA_MASK_URL), Property::Value(TEST_MASK_IMAGE_FILE_NAME), TEST_LOCATION);
  DALI_TEST_EQUALS(*testMap.Find(ImageVisual::Property::MASK_CONTENT_SCALE), Property::Value(1.6f), TEST_LOCATION);
  DALI_TEST_EQUALS(*testMap.Find(ImageVisual::Property::CROP_TO_MASK), Property::Value(true), TEST_LOCATION);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), false, TEST_LOCATION);

  application.GetScene().Add(actor);
  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(3), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  Vector2 size;
  visual.GetNaturalSize(size);

  DALI_TEST_EQUALS(size, Vector2(100.0f, 100.0f), 0.001f, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualReleasePolicy01(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliImageVisualReleasePolicy01 Detached Policy, disabling visual with this policy deletes texture");

  Visual::Base imageVisual = CreateVisualWithPolicy(TEST_IMAGE_FILE_NAME, ImageVisual::Property::RELEASE_POLICY, ImageVisual::ReleasePolicy::DETACHED);
  DALI_TEST_CHECK(imageVisual);

  // Set up debug trace
  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  tet_infoline("Register visual with control and ensure it has the only handle");
  DummyControl        actor     = DummyControl::New(true);
  Impl::DummyControl& dummyImpl = static_cast<Impl::DummyControl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL, imageVisual);
  imageVisual.Reset();

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));

  application.SendNotification();
  application.Render(0);
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), false, TEST_LOCATION);

  application.GetScene().Add(actor);

  // Wait for image to load
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render(0);
  // Test renderer and texture created
  tet_infoline("Confirm texture created");
  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), true, TEST_LOCATION);

  tet_infoline("Disable visual causing the texture to be deleted");
  dummyImpl.EnableVisual(DummyControl::Property::TEST_VISUAL, false);

  application.SendNotification();
  application.Render(0);
  // Test renderer and textures removed.
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);
  DALI_TEST_EQUALS(textureTrace.CountMethod("DeleteTextures"), 1, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualReleasePolicy02(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliImageVisualReleasePolicy02 Destroyed Policy, Texture should be deleted when visual destroyed");

  Visual::Base imageVisual = CreateVisualWithPolicy(TEST_IMAGE_FILE_NAME, ImageVisual::Property::RELEASE_POLICY, ImageVisual::ReleasePolicy::DESTROYED);
  DALI_TEST_CHECK(imageVisual);

  // Setup debug trace
  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  tet_infoline("Register visual with control and ensure it has the only handle");
  DummyControl        actor     = DummyControl::New(true);
  Impl::DummyControl& dummyImpl = static_cast<Impl::DummyControl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL, imageVisual);
  imageVisual.Reset(); // reduce ref count so only the control keeps the visual alive.

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));

  application.SendNotification();
  application.Render(0);
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), false, TEST_LOCATION);

  application.GetScene().Add(actor);

  // Wait for image to load
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render(0);
  // Test renderer and texture created
  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), true, TEST_LOCATION);

  DALI_TEST_CHECK(actor.GetRendererCount() == 1u);
  tet_infoline("Destroy visual by UnRegistering visual with control, check renderer is destroyed");
  dummyImpl.UnregisterVisual(DummyControl::Property::TEST_VISUAL);
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);
  application.SendNotification();
  application.Render();

  // Test texture removed after visual destroyed.
  tet_infoline("Ensure texture is deleted after visual destroyed");
  DALI_TEST_EQUALS(textureTrace.CountMethod("DeleteTextures"), 1, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualReleasePolicy03(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliImageVisualReleasePolicy03 Never Policy, texture should not be deleted after visual destroyed");

  Visual::Base imageVisual = CreateVisualWithPolicy(TEST_IMAGE_FILE_NAME, ImageVisual::Property::RELEASE_POLICY, ImageVisual::ReleasePolicy::NEVER);
  DALI_TEST_CHECK(imageVisual);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  tet_infoline("Register visual with control and ensure it has the only handle");
  DummyControl        actor     = DummyControl::New(true);
  Impl::DummyControl& dummyImpl = static_cast<Impl::DummyControl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL, imageVisual);
  imageVisual.Reset(); // reduce ref count so only the control keeps the visual alive.

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));

  application.SendNotification();
  application.Render(0);
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), false, TEST_LOCATION);

  application.GetScene().Add(actor);

  // Wait for image to load
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render(0);
  // Test renderer and texture created
  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), true, TEST_LOCATION);

  tet_infoline("Destroy visual by UnRegistering visual with control, check renderer is destroyed");
  DALI_TEST_CHECK(actor.GetRendererCount() == 1u);
  dummyImpl.UnregisterVisual(DummyControl::Property::TEST_VISUAL);
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);
  application.SendNotification();
  application.Render();

  tet_infoline("Ensure texture is not deleted as policy is set to NEVER");
  DALI_TEST_EQUALS(textureTrace.CountMethod("DeleteTextures"), 0, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualReleasePolicy04(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliImageVisualReleasePolicy04 Two visuals with different policies sharing a texture");

  tet_infoline("Create first visual with Never release policy");
  Visual::Base imageVisualNever = CreateVisualWithPolicy(TEST_IMAGE_FILE_NAME, ImageVisual::Property::RELEASE_POLICY, ImageVisual::ReleasePolicy::NEVER);

  tet_infoline("Create second visual with Destroyed release policy");
  Visual::Base imageVisualDestroyed = CreateVisualWithPolicy(TEST_IMAGE_FILE_NAME, ImageVisual::Property::RELEASE_POLICY, ImageVisual::ReleasePolicy::DESTROYED);

  // Set up trace debug
  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  tet_infoline("Register visuals with control and ensure it has the only handles");
  DummyControl        actor     = DummyControl::New(true);
  Impl::DummyControl& dummyImpl = static_cast<Impl::DummyControl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL, imageVisualNever);
  dummyImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL2, imageVisualDestroyed);
  imageVisualNever.Reset();     // reduce ref count so only the control keeps the visual alive.
  imageVisualDestroyed.Reset(); // reduce ref count so only the control keeps the visual alive.

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));

  // Test initially zero renderers
  application.SendNotification();
  application.Render(0);
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), false, TEST_LOCATION);

  application.GetScene().Add(actor);

  // Wait for image to load
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render(0);
  tet_infoline("Ensure a texture is created, shared amongst both visuals.  Each visual has its own renderer");
  DALI_TEST_EQUALS(actor.GetRendererCount(), 2u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), true, TEST_LOCATION);

  // Test renderer removed when visual destroyed
  DALI_TEST_CHECK(actor.GetRendererCount() == 2u);
  dummyImpl.UnregisterVisual(DummyControl::Property::TEST_VISUAL2); // TEST_VISUAL2 no longer requires the texture as release policy DESTROYED
  DALI_TEST_CHECK(actor.GetRendererCount() == 1u);
  application.SendNotification();
  application.Render();

  // Test texture was not deleted as TEST_VISUAL release policy is NEVER so it is still required.
  DALI_TEST_EQUALS(textureTrace.CountMethod("DeleteTextures"), 0, TEST_LOCATION);

  dummyImpl.UnregisterVisual(DummyControl::Property::TEST_VISUAL);
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);
  application.SendNotification();
  application.Render();

  tet_infoline("Ensure a texture is not deleted as second visual used the NEVER release policy");
  // Test texture was not deleted as TEST_VISUAL release policy is NEVER so it is still required.
  DALI_TEST_EQUALS(textureTrace.CountMethod("DeleteTextures"), 0, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualReleasePolicy05(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliImageVisualReleasePolicy05 Testing settung by string currents correct enum");

  VisualFactory factory = VisualFactory::Get();

  Property::Map propertyMapNeverReleasePolicy;
  propertyMapNeverReleasePolicy.Insert(Visual::Property::TYPE, Visual::IMAGE);
  propertyMapNeverReleasePolicy.Insert(ImageVisual::Property::URL, TEST_IMAGE_FILE_NAME);
  propertyMapNeverReleasePolicy.Insert(ImageVisual::Property::DESIRED_WIDTH, 20);
  propertyMapNeverReleasePolicy.Insert(ImageVisual::Property::DESIRED_HEIGHT, 30);
  propertyMapNeverReleasePolicy.Insert("releasePolicy", "never");

  Visual::Base imageVisualNever = factory.CreateVisual(propertyMapNeverReleasePolicy);

  Property::Map resultMap;
  imageVisualNever.CreatePropertyMap(resultMap);
  DALI_TEST_CHECK(!resultMap.Empty());

  DALI_TEST_EQUALS((resultMap.Find(ImageVisual::Property::RELEASE_POLICY))->Get<int>(), (int)ImageVisual::ReleasePolicy::NEVER, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualReleasePolicy06(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliImageVisualReleasePolicy06 Never Policy, texture should not be affected by Disabling and Enabling visual");

  Visual::Base imageVisual = CreateVisualWithPolicy(TEST_IMAGE_FILE_NAME, ImageVisual::Property::RELEASE_POLICY, ImageVisual::ReleasePolicy::NEVER);
  DALI_TEST_CHECK(imageVisual);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  tet_infoline("Register visual with control and ensure it has the only handle");
  DummyControl        actor     = DummyControl::New(true);
  Impl::DummyControl& dummyImpl = static_cast<Impl::DummyControl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL, imageVisual);
  imageVisual.Reset(); // reduce ref count so only the control keeps the visual alive.

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));

  application.SendNotification();
  application.Render(0);
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), false, TEST_LOCATION);

  application.GetScene().Add(actor);

  // Wait for image to load
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render(0);
  // Test renderer and texture created
  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), true, TEST_LOCATION);
  textureTrace.Reset();

  tet_infoline("Disable Visual and check texture not affected");
  dummyImpl.EnableVisual(DummyControl::Property::TEST_VISUAL, false);
  application.SendNotification();
  application.Render(0);
  tet_infoline("Check renderer is destroyed when visual off stage");
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);
  DALI_TEST_EQUALS(textureTrace.CountMethod("DeleteTextures"), 0, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), false, TEST_LOCATION);
  textureTrace.Reset();

  tet_infoline("Re-enable Visual and check texture not affected");
  dummyImpl.EnableVisual(DummyControl::Property::TEST_VISUAL, true);
  application.SendNotification();
  application.Render(0);
  tet_infoline("Check texture not affected and renderer is destroyed when visual off stage");
  DALI_TEST_CHECK(actor.GetRendererCount() == 1u);
  DALI_TEST_EQUALS(textureTrace.CountMethod("DeleteTextures"), 0, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), false, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualReleasePolicy07(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliImageVisualReleasePolicy07 Two visuals with different policies sharing a texture DETACHED and DESTROYED");

  tet_infoline("Create first visual with DESTROYED release policy");
  Visual::Base imageVisualDestroyed = CreateVisualWithPolicy(TEST_IMAGE_FILE_NAME, ImageVisual::Property::RELEASE_POLICY, ImageVisual::ReleasePolicy::DESTROYED);

  tet_infoline("Create second visual with DETACHED release policy");
  Visual::Base imageVisualDetached = CreateVisualWithPolicy(TEST_IMAGE_FILE_NAME, ImageVisual::Property::RELEASE_POLICY, ImageVisual::ReleasePolicy::DETACHED);

  // Set up trace debug
  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  tet_infoline("Register visuals with control and ensure it has the only handles");
  DummyControl        actor     = DummyControl::New(true);
  Impl::DummyControl& dummyImpl = static_cast<Impl::DummyControl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL, imageVisualDestroyed);
  dummyImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL2, imageVisualDetached);
  imageVisualDestroyed.Reset(); // reduce ref count so only the control keeps the visual alive.
  imageVisualDetached.Reset();  // reduce ref count so only the control keeps the visual alive.

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));

  // Test initially zero renderers
  application.SendNotification();
  application.Render(0);
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), false, TEST_LOCATION);

  application.GetScene().Add(actor);

  // Wait for image to load
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render(0);
  tet_infoline("Ensure a texture is created, shared amongst both visuals.  Each visual has its own renderer");
  DALI_TEST_EQUALS(actor.GetRendererCount(), 2u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), true, TEST_LOCATION);

  // Test renderer removed when visual destroyed
  DALI_TEST_CHECK(actor.GetRendererCount() == 2u);
  dummyImpl.EnableVisual(DummyControl::Property::TEST_VISUAL2, false); // TEST_VISUAL2 no longer requires the texture as release policy DETACHED
  DALI_TEST_CHECK(actor.GetRendererCount() == 1u);
  application.SendNotification();
  application.Render();

  // Test texture was not deleted as TEST_VISUAL release policy is DESTROYED and is still required.
  DALI_TEST_EQUALS(textureTrace.CountMethod("DeleteTextures"), 0, TEST_LOCATION);

  dummyImpl.EnableVisual(DummyControl::Property::TEST_VISUAL, false);
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);
  application.SendNotification();
  application.Render();

  tet_infoline("Ensure a texture is not deleted as second visual used the DESTROYED release policy");
  DALI_TEST_EQUALS(textureTrace.CountMethod("DeleteTextures"), 0, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualReleasePolicy08(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliImageVisualReleasePolicy08 Ensure TextureSet is same after detach/attach on stage when texture used the DESTROYED release policy");

  tet_infoline("Create first visual with DESTROYED release policy");
  Visual::Base imageVisualDestroyed = CreateVisualWithPolicy(TEST_IMAGE_FILE_NAME, ImageVisual::Property::RELEASE_POLICY, ImageVisual::ReleasePolicy::DESTROYED);

  // Set up trace debug
  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  tet_infoline("Register visuals with control and ensure it has the only handles");
  DummyControl        actor     = DummyControl::New(true);
  Impl::DummyControl& dummyImpl = static_cast<Impl::DummyControl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL, imageVisualDestroyed);
  imageVisualDestroyed.Reset(); // reduce ref count so only the control keeps the visual alive.

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));

  // Test initially zero renderers
  application.SendNotification();
  application.Render(0);
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), false, TEST_LOCATION);
  textureTrace.Reset();

  application.GetScene().Add(actor);

  // Wait for image to load
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render(0);
  tet_infoline("Ensure a texture is created");
  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), true, TEST_LOCATION);
  textureTrace.Reset();

  // Ensure Texture is same after detach/attach on stage when texture used the DESTROYED release policy
  // 1. Get Texture
  Texture textureBefore = actor.GetRendererAt(0u).GetTextures().GetTexture(0u);

  // 2.Remove actor from stage. In this case, renderer also is deleted.
  tet_infoline("Remove actor from stage");
  application.GetScene().Remove(actor);
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);
  application.SendNotification();
  application.Render();

  tet_infoline("Ensure a texture is not deleted as visual used the DESTROYED release policy");
  DALI_TEST_EQUALS(textureTrace.CountMethod("DeleteTextures"), 0, TEST_LOCATION);
  textureTrace.Reset();

  // 3.Add actor in stage. In this case, renderer is created.
  tet_infoline("Add actor in stage");
  application.GetScene().Add(actor);
  DALI_TEST_CHECK(actor.GetRendererCount() == 1u);
  application.SendNotification();
  application.Render();
  tet_infoline("Ensure a texture is not created again");
  DALI_TEST_EQUALS(textureTrace.CountMethod("GenTextures"), 0, TEST_LOCATION);
  textureTrace.Reset();

  // 4.Compare Texture with before and after. texture need to be same because release policy is the DESTROYED.
  tet_infoline("Ensure a texture is not deleted because it is used the DESTROYED release policy");
  Texture textureAfter = actor.GetRendererAt(0u).GetTextures().GetTexture(0u);
  DALI_TEST_CHECK(textureBefore == textureAfter);
  textureBefore.Reset();
  textureAfter.Reset();

  dummyImpl.UnregisterVisual(DummyControl::Property::TEST_VISUAL);
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);
  application.SendNotification();
  application.Render();
  DALI_TEST_EQUALS(textureTrace.CountMethod("DeleteTextures"), 1, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualReleasePolicy09(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliImageVisualReleasePolicy09 Destroyed Policy with N-Patch, Texture should be deleted when visual destroyed");

  Property::Map propertyMapNPatchReleasePolicy;
  propertyMapNPatchReleasePolicy.Insert(Visual::Property::TYPE, Visual::N_PATCH);
  propertyMapNPatchReleasePolicy.Insert(ImageVisual::Property::URL, TEST_N_PATCH_IMAGE_FILE_NAME);
  propertyMapNPatchReleasePolicy.Insert(DevelImageVisual::Property::AUXILIARY_IMAGE, TEST_MASK_IMAGE_FILE_NAME);
  propertyMapNPatchReleasePolicy.Insert(DevelImageVisual::Property::AUXILIARY_IMAGE_ALPHA, 0.9f);
  propertyMapNPatchReleasePolicy.Insert(ImageVisual::Property::RELEASE_POLICY, ImageVisual::ReleasePolicy::DESTROYED);

  VisualFactory factory     = VisualFactory::Get();
  Visual::Base  imageVisual = factory.CreateVisual(propertyMapNPatchReleasePolicy);
  DALI_TEST_CHECK(imageVisual);

  // Setup debug trace
  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  tet_infoline("Register visual with control and ensure it has the only handle");
  DummyControl        actor     = DummyControl::New(true);
  Impl::DummyControl& dummyImpl = static_cast<Impl::DummyControl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL, imageVisual);
  imageVisual.Reset(); // reduce ref count so only the control keeps the visual alive.

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));

  application.SendNotification();
  application.Render(0);
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), false, TEST_LOCATION);

  application.GetScene().Add(actor);

  // Wait for image to load
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(2), true, TEST_LOCATION);

  application.SendNotification();
  application.Render(0);
  // Test renderer and texture created
  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), true, TEST_LOCATION);

  DALI_TEST_CHECK(actor.GetRendererCount() == 1u);
  tet_infoline("Destroy visual by UnRegistering visual with control, check renderer is destroyed");
  dummyImpl.UnregisterVisual(DummyControl::Property::TEST_VISUAL);
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);
  application.SendNotification();
  application.Render();

  // Test texture removed after visual destroyed.
  tet_infoline("Ensure texture is deleted after visual destroyed");
  DALI_TEST_EQUALS(textureTrace.CountMethod("DeleteTextures"), 2, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualLoadPolicy01(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliImageVisualLoadPolicy01 Load a visual image before attaching to stage");

  // Set up trace debug
  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  tet_infoline("Create visual with IMMEDIATE load policy");
  VisualFactory factory = VisualFactory::Get();

  Property::Map propertyMap;
  propertyMap.Insert(Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_IMAGE_FILE_NAME);
  propertyMap.Insert(ImageVisual::Property::DESIRED_WIDTH, 20);
  propertyMap.Insert(ImageVisual::Property::DESIRED_HEIGHT, 30);
  propertyMap.Insert("loadPolicy", ImageVisual::LoadPolicy::IMMEDIATE);

  Visual::Base imageVisual = factory.CreateVisual(propertyMap);

  Property::Map resultMap;
  imageVisual.CreatePropertyMap(resultMap);
  DALI_TEST_CHECK(!resultMap.Empty());
  DALI_TEST_EQUALS((resultMap.Find(ImageVisual::Property::LOAD_POLICY))->Get<int>(), (int)ImageVisual::LoadPolicy::IMMEDIATE, TEST_LOCATION);

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  // Ensure texture has been uploaded
  application.SendNotification();
  application.Render();

  tet_infoline("Ensure texture loading starts after visual created");
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), true, TEST_LOCATION);
  textureTrace.Reset();

  tet_infoline("Register visuals with control and ensure it has the only handles");
  DummyControl        actor     = DummyControl::New(true);
  Impl::DummyControl& dummyImpl = static_cast<Impl::DummyControl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL, imageVisual);
  imageVisual.Reset(); // reduce ref count so only the control keeps the visual alive.

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  application.GetScene().Add(actor);
  tet_infoline("Ensure nothing triggers another load as texure already loaded");
  const unsigned int TIME_OUT_3_SECONDS = 3;
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1, TIME_OUT_3_SECONDS), false, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), false, TEST_LOCATION);

  // Ensure texture is deleted when no longer needed (ref count was correct )
  dummyImpl.UnregisterVisual(DummyControl::Property::TEST_VISUAL);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.CountMethod("DeleteTextures"), 1, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualLoadPolicy02(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliImageVisualLoadPolicy01 Load a visual image only after attached to stage");

  // Set up trace debug
  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  tet_infoline("Create visual with IMMEDIATE load policy");
  Visual::Base imageVisual = CreateVisualWithPolicy(TEST_IMAGE_FILE_NAME, ImageVisual::Property::LOAD_POLICY, ImageVisual::LoadPolicy::ATTACHED);

  const unsigned int TIME_OUT_3_SECONDS = 3;
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1, TIME_OUT_3_SECONDS), false, TEST_LOCATION);

  // Act on meeage queue even although nothing expected to load
  application.SendNotification();
  application.Render();

  tet_infoline("Ensure texture is not generated yet");
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), false, TEST_LOCATION);
  textureTrace.Reset();

  tet_infoline("Register visuals with control and ensure it has the only handles");
  DummyControl        actor     = DummyControl::New(true);
  Impl::DummyControl& dummyImpl = static_cast<Impl::DummyControl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL, imageVisual);
  imageVisual.Reset(); // reduce ref count so only the control keeps the visual alive.

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  application.GetScene().Add(actor);
  tet_infoline("Allow image time to load");
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  tet_infoline("Ensure texture generated and renderer created");
  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), true, TEST_LOCATION);

  // Ensure texture is delete when no longer needed
  dummyImpl.UnregisterVisual(DummyControl::Property::TEST_VISUAL);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.CountMethod("DeleteTextures"), 1, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualLoadPolicy03(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliImageVisualLoadPolicy03 Load a visual image and receive ResourceReady Signal when loaded");

  const bool VISUAL_NOT_ENABLED(false); // Instead of just passing 'false' into an API.

  // Set up trace debug
  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  tet_infoline("Create a control and connect to resource ready signal without adding to stage");
  DummyControl actor = DummyControl::New(true);
  actor.ResourceReadySignal().Connect(&ResourceReadySignal);
  Impl::DummyControl& dummyImpl = static_cast<Impl::DummyControl&>(actor.GetImplementation());
  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));

  tet_infoline("Create visual with IMMEDIATE load policy");
  Visual::Base imageVisual = CreateVisualWithPolicy(TEST_IMAGE_FILE_NAME, ImageVisual::Property::LOAD_POLICY, ImageVisual::LoadPolicy::IMMEDIATE);

  tet_infoline("Registering visual allows control to get a signal once loaded even if visual not enabled( not staged )");
  dummyImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL, imageVisual, VISUAL_NOT_ENABLED);
  imageVisual.Reset(); // reduce ref count so only the control keeps the visual alive.

  tet_infoline("Allow image time to load resource");
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);
  application.SendNotification();
  application.Render();

  // Ensure texture has been uploaded
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), true, TEST_LOCATION);
  DALI_TEST_EQUALS(gResourceReadySignalFired, false, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualLoadPolicy04(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliImageVisualLoadPolicy04 First part  Load a visual image before attaching to stage");
  tet_infoline("Second part, Reuse the same image in aonther control and check resource ready signal fired");

  const bool VISUAL_NOT_ENABLED(false); // Instead of just passing false into an API.

  // Set up trace debug
  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  tet_infoline("Create a control and connect to resource ready signal");
  DummyControl actor = DummyControl::New(true);
  actor.ResourceReadySignal().Connect(&ResourceReadySignal);
  Impl::DummyControl& dummyImpl = static_cast<Impl::DummyControl&>(actor.GetImplementation());
  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));

  tet_infoline("Create visual with IMMEDIATE load policy");
  Visual::Base imageVisual = CreateVisualWithPolicy(TEST_IMAGE_FILE_NAME, ImageVisual::Property::LOAD_POLICY, ImageVisual::LoadPolicy::IMMEDIATE);

  tet_infoline("Registering visual allows control to get a signal once loaded even if visual not enabled( staged )");
  dummyImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL, imageVisual, VISUAL_NOT_ENABLED);
  imageVisual.Reset(); // reduce ref count so only the control keeps the visual alive.

  tet_infoline("Allow image time to load");
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);
  application.SendNotification();
  application.Render();

  tet_infoline("Testing texture is loaded and resource ready signal fired");
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), true, TEST_LOCATION);
  DALI_TEST_EQUALS(gResourceReadySignalFired, false, TEST_LOCATION);

  tet_infoline("Original control correctly signalled, now testing for signal with new Control reusing the image");

  gResourceReadySignalFired        = false; // Reset signal check ready for testing next Control
  Visual::Base        imageVisual2 = CreateVisualWithPolicy(TEST_IMAGE_FILE_NAME, ImageVisual::Property::LOAD_POLICY, ImageVisual::LoadPolicy::IMMEDIATE);
  DummyControl        actor2       = DummyControl::New(true);
  Impl::DummyControl& dummyImpl2   = static_cast<Impl::DummyControl&>(actor.GetImplementation());
  actor2.ResourceReadySignal().Connect(&ResourceReadySignal);

  tet_infoline("Registering visual this should trigger the loading signal as is already image loaded for previous control");
  dummyImpl2.RegisterVisual(DummyControl::Property::TEST_VISUAL, imageVisual2);
  imageVisual2.Reset(); // reduce ref count so only the control keeps the visual alive.
  actor2.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(0), true, TEST_LOCATION); // Not expecting any further loading as texture is being reused.
  DALI_TEST_EQUALS(gResourceReadySignalFired, true, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualLoadPolicy05(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliImageVisualLoadPolicy05 LoadPolicy::ATTACHED (default) First part  Load a visual image before attaching to stage");
  tet_infoline("Second part, Reuse the same image in aonther control and check resource ready signal fired");
  // Set up trace debug
  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  tet_infoline("Create a control and connect to resource ready signal");
  DummyControl actor = DummyControl::New(true);
  actor.ResourceReadySignal().Connect(&ResourceReadySignal);
  Impl::DummyControl& dummyImpl = static_cast<Impl::DummyControl&>(actor.GetImplementation());
  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  application.GetScene().Add(actor);

  tet_infoline("Create visual with ATTACHED load policy");
  Visual::Base imageVisual = CreateVisualWithPolicy(TEST_IMAGE_FILE_NAME, ImageVisual::Property::LOAD_POLICY, ImageVisual::LoadPolicy::ATTACHED);

  tet_infoline("Registering visual allows control to get a signal once loaded");
  dummyImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL, imageVisual);
  imageVisual.Reset(); // reduce ref count so only the control keeps the visual alive.

  tet_infoline("Allow image time to load");
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);
  application.SendNotification();
  application.Render();

  tet_infoline("Testing texture is loaded and resource ready signal fired");
  DALI_TEST_EQUALS(textureTrace.FindMethod("GenTextures"), true, TEST_LOCATION);
  DALI_TEST_EQUALS(gResourceReadySignalFired, true, TEST_LOCATION);

  tet_infoline("Original control correctly signalled, now testing for signal with new Control reusing the image");

  gResourceReadySignalFired        = false; // Reset signal check ready for testing next Control
  Visual::Base        imageVisual2 = CreateVisualWithPolicy(TEST_IMAGE_FILE_NAME, ImageVisual::Property::LOAD_POLICY, ImageVisual::LoadPolicy::ATTACHED);
  DummyControl        actor2       = DummyControl::New(true);
  Impl::DummyControl& dummyImpl2   = static_cast<Impl::DummyControl&>(actor.GetImplementation());
  actor2.ResourceReadySignal().Connect(&ResourceReadySignal);

  tet_infoline("Registering visual this should trigger the loading signal as is already image loaded for previous control");
  dummyImpl2.RegisterVisual(DummyControl::Property::TEST_VISUAL, imageVisual2);
  imageVisual2.Reset(); // reduce ref count so only the control keeps the visual alive.
  actor2.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(0), true, TEST_LOCATION); // Not expecting any further loading as texture is being reused.
  DALI_TEST_EQUALS(gResourceReadySignalFired, true, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualOrientationCorrection(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliImageVisualOrientationCorrection Enabling OrientationCorrection should rotate an image with exif (90deg) orientation data with requested");

  VisualFactory factory = VisualFactory::Get();
  tet_infoline("Create visual with Orientation correction set OFF");
  Property::Map propertyMap;
  propertyMap.Insert(Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_ROTATED_IMAGE);
  propertyMap.Insert("orientationCorrection", false);
  Visual::Base imageVisual = factory.CreateVisual(propertyMap);

  tet_infoline("Create control for visual, need to loaded it");
  DummyControl        actor     = DummyControl::New(true);
  Impl::DummyControl& dummyImpl = static_cast<Impl::DummyControl&>(actor.GetImplementation());
  application.GetScene().Add(actor);

  Property::Map resultMap;
  imageVisual.CreatePropertyMap(resultMap);

  // check the Property::ORIENTATION_CORRECTION value from the returned map
  Property::Value* typeValue = resultMap.Find(ImageVisual::Property::ORIENTATION_CORRECTION, Property::BOOLEAN);
  DALI_TEST_CHECK(typeValue);
  DALI_TEST_EQUALS(typeValue->Get<bool>(), false, TEST_LOCATION);

  Vector2 originalImageSize;
  tet_infoline("Get size of original visual before load image");
  imageVisual.GetNaturalSize(originalImageSize);
  dummyImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL, imageVisual);
  DALI_TEST_GREATER(originalImageSize.width, originalImageSize.height, TEST_LOCATION); // Width and Height must be different for this test.

  // Wait for image to load
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  Vector2 nonRotatedImageSize;
  tet_infoline("Get size of original visual to compare later with rotated image");
  imageVisual.GetNaturalSize(nonRotatedImageSize);
  DALI_TEST_GREATER(nonRotatedImageSize.width, nonRotatedImageSize.height, TEST_LOCATION); // Width and Height must be different for this test.

  // Note : The size of original image is bigger than MAX_TEXTURE_SIZE. origianImageSize might not be same as nonRotatedImageSize.
  // TODO : Shouldn't we need to fix it?

  dummyImpl.UnregisterVisual(DummyControl::Property::TEST_VISUAL);
  application.SendNotification();
  application.Render();

  tet_infoline("Create visual with Orientation correction set ON ");
  propertyMap.Clear();
  propertyMap.Insert(Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_ROTATED_IMAGE);
  propertyMap.Insert(ImageVisual::Property::ORIENTATION_CORRECTION, true);
  imageVisual = factory.CreateVisual(propertyMap);

  Vector2 rotatedImageSize;
  imageVisual.GetNaturalSize(rotatedImageSize);
  tet_infoline("Confirm that visual has rotated, even if ");
  DALI_TEST_EQUALS(originalImageSize.width, rotatedImageSize.height, TEST_LOCATION);
  DALI_TEST_EQUALS(originalImageSize.height, rotatedImageSize.width, TEST_LOCATION);

  dummyImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL, imageVisual);
  // Wait for image to load
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  imageVisual.GetNaturalSize(rotatedImageSize);
  tet_infoline("Confirm that visual has rotated");
  DALI_TEST_EQUALS(nonRotatedImageSize.width, rotatedImageSize.height, TEST_LOCATION);
  DALI_TEST_EQUALS(nonRotatedImageSize.height, rotatedImageSize.width, TEST_LOCATION);

  imageVisual.CreatePropertyMap(resultMap);

  // check the Property::ORIENTATION_CORRECTION value from the returned map
  typeValue = resultMap.Find(ImageVisual::Property::ORIENTATION_CORRECTION, Property::BOOLEAN);
  DALI_TEST_CHECK(typeValue);
  DALI_TEST_EQUALS(typeValue->Get<bool>(), true, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualOrientationCorrectionCache(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliImageVisualOrientationCorrectionCache Check orientation correction value give effort to cache hit");

  VisualFactory factory = VisualFactory::Get();
  tet_infoline("Create visual with Orientation correction set OFF");
  Property::Map propertyMap;
  propertyMap.Insert(Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_ROTATED_IMAGE);
  propertyMap.Insert("orientationCorrection", false);
  Visual::Base imageVisual1 = factory.CreateVisual(propertyMap);

  tet_infoline("Create control for visual, need to loaded it");
  DummyControl        actor1     = DummyControl::New(true);
  Impl::DummyControl& dummyImpl1 = static_cast<Impl::DummyControl&>(actor1.GetImplementation());
  dummyImpl1.RegisterVisual(DummyControl::Property::TEST_VISUAL, imageVisual1);
  application.GetScene().Add(actor1);

  // Wait for image to load
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  tet_infoline("Create visual with Orientation correction set ON ");
  propertyMap.Clear();
  propertyMap.Insert(Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_ROTATED_IMAGE);
  propertyMap.Insert(ImageVisual::Property::ORIENTATION_CORRECTION, true);
  Visual::Base imageVisual2 = factory.CreateVisual(propertyMap);

  tet_infoline("Create control for visual2, need to loaded it");
  DummyControl        actor2     = DummyControl::New(true);
  Impl::DummyControl& dummyImpl2 = static_cast<Impl::DummyControl&>(actor2.GetImplementation());
  dummyImpl2.RegisterVisual(DummyControl::Property::TEST_VISUAL, imageVisual2);
  application.GetScene().Add(actor2);

  // Wait for image to load. Check whether each correction and non-correction image have difference size.
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  Vector2 visual1NaturalSize;
  imageVisual1.GetNaturalSize(visual1NaturalSize);
  Vector2 visual2NaturalSize;
  imageVisual2.GetNaturalSize(visual2NaturalSize);

  DALI_TEST_NOT_EQUALS(visual1NaturalSize.width, visual1NaturalSize.height, 0.01f, TEST_LOCATION); // Width and Height must be different for this test.

  tet_infoline("Confirm that visual has rotated");
  DALI_TEST_EQUALS(visual1NaturalSize.width, visual2NaturalSize.height, TEST_LOCATION);
  DALI_TEST_EQUALS(visual1NaturalSize.height, visual2NaturalSize.width, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualCustomShader(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliImageVisualCustomShader Test custom shader");

  VisualFactory factory = VisualFactory::Get();
  Property::Map properties;
  Property::Map shader;
  const String  vertexShader                        = "Foobar";
  const String  fragmentShader                      = "Foobar";
  shader[Visual::Shader::Property::FRAGMENT_SHADER] = fragmentShader;
  shader[Visual::Shader::Property::VERTEX_SHADER]   = vertexShader;

  properties[Visual::Property::TYPE]     = Visual::IMAGE;
  properties[Visual::Property::SHADER]   = shader;
  properties[ImageVisual::Property::URL] = TEST_IMAGE_FILE_NAME;

  Visual::Base visual = factory.CreateVisual(properties);

  // trigger creation through setting on stage
  DummyControl        dummy     = DummyControl::New(true);
  Impl::DummyControl& dummyImpl = static_cast<Impl::DummyControl&>(dummy.GetImplementation());
  dummyImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL, visual);

  dummy.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  dummy.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  application.GetScene().Add(dummy);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  Renderer        renderer = dummy.GetRendererAt(0);
  Shader          shader2  = renderer.GetShader();
  Property::Value value    = shader2.GetProperty(Shader::Property::PROGRAM);
  Property::Map*  map      = value.GetMap();
  DALI_TEST_CHECK(map);

  Property::Value* fragment = map->Find("fragment"); // fragment key name from shader-impl.cpp
  DALI_TEST_EQUALS(fragmentShader, fragment->Get<Dali::String>(), TEST_LOCATION);

  Property::Value* vertex = map->Find("vertex"); // vertex key name from shader-impl.cpp
  DALI_TEST_EQUALS(vertexShader, vertex->Get<Dali::String>(), TEST_LOCATION);

  shader.Clear();

  shader[Visual::Shader::Property::HINTS] = Shader::Hint::OUTPUT_IS_TRANSPARENT;
  properties[Visual::Property::SHADER]    = shader;

  Visual::Base visual1 = factory.CreateVisual(properties);

  // trigger creation through setting on stage
  DummyControl        dummy1     = DummyControl::New(true);
  Impl::DummyControl& dummyImpl1 = static_cast<Impl::DummyControl&>(dummy1.GetImplementation());
  dummyImpl1.RegisterVisual(DummyControl::Property::TEST_VISUAL, visual1);
  dummy1.SetProperty(Actor::Property::SIZE, Vector2(200, 200));
  dummy1.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  application.GetScene().Add(dummy1);

  TestGlAbstraction& glAbstraction = application.GetGlAbstraction();
  glAbstraction.EnableEnableDisableCallTrace(true);

  application.SendNotification();
  application.Render();

  TraceCallStack&    glEnableStack = glAbstraction.GetEnableDisableTrace();
  std::ostringstream blendStr;
  blendStr << std::hex << GL_BLEND;
  DALI_TEST_CHECK(glEnableStack.FindMethodAndParams("Enable", blendStr.str()));

  END_TEST;
}

void ResourceReadyLoadNext(Control control)
{
  static int callNumber = 0;

  gResourceReadySignalFired = true;
  gReadyIds.push_back(control.GetProperty<int>(Actor::Property::ID));

  if(callNumber == 0)
  {
    DALI_TEST_EQUALS(control.GetVisualResourceStatus(DummyControl::Property::TEST_VISUAL), Toolkit::Visual::ResourceStatus::FAILED, TEST_LOCATION);

    tet_infoline("Create visual with loaded image from within the signal handler");
    VisualFactory factory     = VisualFactory::Get();
    Visual::Base  imageVisual = factory.CreateVisual(TEST_IMAGE_FILE_NAME, ImageDimensions{20, 30});

    Impl::DummyControl& controlImpl = static_cast<Impl::DummyControl&>(control.GetImplementation());
    controlImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL, imageVisual); // This should trigger another signal.
    callNumber = 1;
  }
  else
  {
    tet_infoline("3rd signal called");
    DALI_TEST_CHECK(true);
  }
}

int UtcDaliImageVisualLoadReady01(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliImageVisualLoadReady01");
  tet_infoline("First part:  Load an image visual for one resource, then another image visual for a second resource.");
  tet_infoline("Second part, In the ready signal for the second image visual, add a 3rd visual with the first URL");
  tet_infoline("Should get a ready signal for all three visuals");

  ClearReadyIds();

  tet_infoline("Create a control and connect to resource ready signal");
  DummyControl actor    = DummyControl::New(true);
  int          actor1Id = actor.GetProperty<int>(Actor::Property::ID);
  actor.ResourceReadySignal().Connect(&ResourceReadySignal);
  Impl::DummyControl& dummyImpl = static_cast<Impl::DummyControl&>(actor.GetImplementation());
  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  application.GetScene().Add(actor);

  tet_infoline("Create visual with IMMEDIATE load policy");
  Visual::Base imageVisual1 = CreateVisualWithPolicy(TEST_IMAGE_FILE_NAME, ImageVisual::Property::LOAD_POLICY, ImageVisual::LoadPolicy::IMMEDIATE);

  tet_infoline("Registering visual allows control to get a signal once loaded even if visual not enabled( staged )");
  dummyImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL, imageVisual1);

  tet_infoline("Allow image time to load");
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);
  application.SendNotification();
  application.Render();

  tet_infoline("Testing texture is loaded and resource ready signal fired");
  DALI_TEST_EQUALS(gResourceReadySignalFired, true, TEST_LOCATION);
  DALI_TEST_EQUALS(gReadyIds[0], actor1Id, TEST_LOCATION);

  tet_infoline("Original control correctly signalled, now testing failing image");

  gResourceReadySignalFired = false; // Reset signal check ready for testing next Control
  ClearReadyIds();

  Visual::Base imageVisual2 = CreateVisualWithPolicy(TEST_BROKEN_IMAGE_FILE_NAME, ImageVisual::Property::LOAD_POLICY, ImageVisual::LoadPolicy::IMMEDIATE);

  DummyControl        actor2     = DummyControl::New(true);
  int                 actor2Id   = actor2.GetProperty<int>(Actor::Property::ID);
  Impl::DummyControl& dummyImpl2 = static_cast<Impl::DummyControl&>(actor2.GetImplementation());
  actor2.ResourceReadySignal().Connect(&ResourceReadyLoadNext);

  tet_infoline("Registering visual this should trigger the ready signal when the image fails to load");
  dummyImpl2.RegisterVisual(DummyControl::Property::TEST_VISUAL, imageVisual2);

  actor2.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  application.GetScene().Add(actor2);

  tet_infoline("Wait for loading thread to finish");
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);
  DALI_TEST_EQUALS(gResourceReadySignalFired, true, TEST_LOCATION);

  DALI_TEST_EQUALS(gReadyIds[0], actor2Id, TEST_LOCATION);

  tet_infoline("Check for 3rd signal");
  application.SendNotification();
  DALI_TEST_EQUALS(gReadyIds.size(), 2, TEST_LOCATION);
  DALI_TEST_EQUALS(gReadyIds[1], actor2Id, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualLoadImagePlanes01(void)
{
  EnvironmentVariable::SetTestEnvironmentVariable(LOAD_IMAGE_YUV_PLANES_ENV, "1");
  EnvironmentVariable::SetTestEnvironmentVariable(ENABLE_DECODE_JPEG_TO_YUV_420_ENV, "1");

  ToolkitTestApplication application;

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_YUV420_IMAGE_FILE_NAME);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);
  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  application.GetScene().Add(actor);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.CountMethod("GenTextures"), 3, TEST_LOCATION);

  Renderer renderer           = actor.GetRendererAt(0);
  auto     preMultipliedAlpha = renderer.GetProperty<bool>(Renderer::Property::BLEND_PRE_MULTIPLIED_ALPHA);

  // Let we allow to premultiply alpha for YUV case, since it doesn't have alpha channel.
  DALI_TEST_EQUALS(preMultipliedAlpha, true, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualLoadImagePlanes02(void)
{
  EnvironmentVariable::SetTestEnvironmentVariable(LOAD_IMAGE_YUV_PLANES_ENV, "1");
  EnvironmentVariable::SetTestEnvironmentVariable(ENABLE_DECODE_JPEG_TO_YUV_420_ENV, "1");

  ToolkitTestApplication application;

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  // Alpha masking case - not support yuv planes
  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_YUV420_IMAGE_FILE_NAME);
  propertyMap.Insert(ImageVisual::Property::ALPHA_MASK_URL, TEST_MASK_IMAGE_FILE_NAME);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);
  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  application.GetScene().Add(actor);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(3), true, TEST_LOCATION);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.CountMethod("GenTextures"), 1, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualLoadImagePlanes03(void)
{
  EnvironmentVariable::SetTestEnvironmentVariable(LOAD_IMAGE_YUV_PLANES_ENV, "1");
  EnvironmentVariable::SetTestEnvironmentVariable(ENABLE_DECODE_JPEG_TO_YUV_420_ENV, "1");

  ToolkitTestApplication application;

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_YUV420_IMAGE_FILE_NAME);
  propertyMap.Insert(ImageVisual::Property::SYNCHRONOUS_LOADING, true);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);
  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  application.GetScene().Add(actor);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.CountMethod("GenTextures"), 3, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualLoadImagePlanesYUVA01(void)
{
  EnvironmentVariable::SetTestEnvironmentVariable(LOAD_IMAGE_YUV_PLANES_ENV, "1");
  EnvironmentVariable::SetTestEnvironmentVariable(ENABLE_DECODE_JPEG_TO_YUV_420_ENV, "1");

  ToolkitTestApplication application;

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_YUVA_WEBP_IMAGE_FILE_NAME);

  Visual::Base visual = factory.CreateVisual(propertyMap, Dali::Toolkit::VisualFactory::CreationOptions::IMAGE_VISUAL_LOAD_STATIC_IMAGES_ONLY);
  DALI_TEST_CHECK(visual);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);
  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  application.GetScene().Add(actor);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.CountMethod("GenTextures"), 4, TEST_LOCATION);

  Renderer renderer           = actor.GetRendererAt(0);
  auto     preMultipliedAlpha = renderer.GetProperty<bool>(Renderer::Property::BLEND_PRE_MULTIPLIED_ALPHA);

  // Let we allow to premultiply alpha for YUV case, since it doesn't have alpha channel.
  DALI_TEST_EQUALS(preMultipliedAlpha, true, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualLoadFastTrackImage01(void)
{
  tet_infoline("Test worker thread uploading with Local URL");
  ToolkitTestApplication application;

  Test::TextureUploadManager::InitalizeGraphicsController(application.GetGraphicsController());

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  // Pair of filename - expect GenTextures count.
  std::vector<std::pair<std::string, int>> testCases = {
    {TEST_IMAGE_FILE_NAME, 1},
    {TEST_REMOTE_IMAGE_FILE_NAME, 1},
    {TEST_INVALID_FILE_NAME, 0},
  };

  for(auto&& tc : testCases)
  {
    auto& filename    = tc.first;
    auto& expectValue = tc.second;

    tet_printf("Test %s\n", filename.c_str());

    Property::Map propertyMap;
    propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
    propertyMap.Insert(ImageVisual::Property::URL, filename.c_str());
    propertyMap.Insert(DevelImageVisual::Property::FAST_TRACK_UPLOADING, true);

    Visual::Base visual = factory.CreateVisual(propertyMap);
    DALI_TEST_CHECK(visual);

    DummyControl      actor     = DummyControl::New();
    DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
    dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);
    actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));

    TestGlAbstraction& gl           = application.GetGlAbstraction();
    TraceCallStack&    textureTrace = gl.GetTextureTrace();
    textureTrace.Enable(true);

    application.GetScene().Add(actor);

    application.SendNotification();
    application.Render();

    // EventThread without callback
    DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1, 30, false), true, TEST_LOCATION);

    DALI_TEST_EQUALS(textureTrace.CountMethod("GenTextures"), 0, TEST_LOCATION);

    {
      // TODO : There is no way to flush TextureUploadManager in test-application's Render() now.
      // How can we make it? Should it be integration-api?
      auto textureUploadManager = Dali::Devel::TextureUploadManager::Get();
      DALI_TEST_EQUALS(textureUploadManager.ResourceUpload(), expectValue > 0, TEST_LOCATION);
    }
    // Render only without SendNotification(). And check whether glTexImage2D called or not.
    application.Render();

    DALI_TEST_EQUALS(textureTrace.CountMethod("GenTextures"), expectValue, TEST_LOCATION);

    application.SendNotification();
    application.Render();

    textureTrace.Reset();
  }

  END_TEST;
}

int UtcDaliImageVisualLoadFastTrackImage02(void)
{
  tet_infoline("Test worker thread uploading with Local URL");
  ToolkitTestApplication application;

  Test::TextureUploadManager::InitalizeGraphicsController(application.GetGraphicsController());

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  {
    auto filename    = std::string(TEST_IMAGE_FILE_NAME);
    auto expectValue = 1;

    tet_printf("Test %s\n", filename.c_str());

    Property::Map propertyMap;
    propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
    propertyMap.Insert(ImageVisual::Property::URL, filename.c_str());
    propertyMap.Insert("fastTrackUploading", true);

    Visual::Base visual = factory.CreateVisual(propertyMap);
    DALI_TEST_CHECK(visual);

    DummyControl      actor     = DummyControl::New();
    DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
    dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);
    actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));

    TestGlAbstraction& gl           = application.GetGlAbstraction();
    TraceCallStack&    textureTrace = gl.GetTextureTrace();
    textureTrace.Enable(true);

    application.GetScene().Add(actor);

    application.SendNotification();
    application.Render();

    // EventThread without callback
    DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1, 30, false), true, TEST_LOCATION);

    DALI_TEST_EQUALS(textureTrace.CountMethod("GenTextures"), 0, TEST_LOCATION);

    {
      // TODO : There is no way to flush TextureUploadManager in test-application's Render() now.
      // How can we make it? Should it be integration-api?
      auto textureUploadManager = Dali::Devel::TextureUploadManager::Get();
      DALI_TEST_EQUALS(textureUploadManager.ResourceUpload(), expectValue > 0, TEST_LOCATION);
    }
    // Render only without SendNotification(). And check whether glTexImage2D called or not.
    application.Render();

    DALI_TEST_EQUALS(textureTrace.CountMethod("GenTextures"), expectValue, TEST_LOCATION);

    application.SendNotification();
    application.Render();

    textureTrace.Reset();
  }

  END_TEST;
}

int UtcDaliImageVisualLoadFastTrackImageResourceReady(void)
{
  tet_infoline("Test worker thread uploading with Local URL");
  ToolkitTestApplication application;

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_IMAGE_FILE_NAME);
  propertyMap.Insert(DevelImageVisual::Property::FAST_TRACK_UPLOADING, true);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);
  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  application.GetScene().Add(actor);

  application.SendNotification();
  application.Render();

  // EventThread with callback
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  // Check resource ready comes after
  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);

  // Fast-track textures bypass Texture::Upload(), so the task must carry the premultiplied flag over.
  Texture texture = actor.GetRendererAt(0u).GetTextures().GetTexture(0u);
  DALI_TEST_CHECK(texture.IsAlphaPreMultiplied());

  END_TEST;
}

namespace
{
int TestImageVisualReloadFromLoadComplete(bool sharedTexture)
{
  ToolkitTestApplication application;
  ConnectionTracker      tracker;
  ImageView              view = ImageView::New();
  ImageView              otherView;
  Texture                firstTexture;
  unsigned int           readyCount           = 0u;
  unsigned int           otherReadyCount      = 0u;
  bool                   preparingAfterReload = false;

  Property::Map imageMap;
  imageMap.Add(Visual::Property::TYPE, Visual::IMAGE)
    .Add(ImageVisual::Property::URL, TEST_IMAGE_FILE_NAME)
    .Add(ImageVisual::Property::SYNCHRONOUS_LOADING, false)
    .Add(DevelImageVisual::Property::FAST_TRACK_UPLOADING, false);
  view.SetProperty(Actor::Property::SIZE, Vector2(100.0f, 100.0f));
  view.SetProperty(ImageView::Property::IMAGE, imageMap);
  view.ResourceReadySignal().Connect(&tracker, [&](Control control)
  {
    ++readyCount;
    if(readyCount == 1u)
    {
      firstTexture = view.GetRendererAt(0u).GetTextures().GetTexture(0u);
      // ResourceReady is emitted inside ImageVisual::LoadComplete, while
      // TextureManager::NotifyObservers is still walking its observer list.
      DevelControl::DoAction(control, ImageView::Property::IMAGE, DevelImageVisual::Action::RELOAD, Property::Map());
      preparingAfterReload = view.GetVisualResourceStatus(ImageView::Property::IMAGE) == Visual::ResourceStatus::PREPARING;
    }
  });
  application.GetScene().Add(view);

  if(sharedTexture)
  {
    otherView = ImageView::New();
    otherView.SetProperty(Actor::Property::SIZE, Vector2(100.0f, 100.0f));
    otherView.SetProperty(ImageView::Property::IMAGE, imageMap);
    otherView.ResourceReadySignal().Connect(&tracker, [&](Control)
    {
      ++otherReadyCount;
    });
    application.GetScene().Add(otherView);
  }

  application.SendNotification();
  application.Render();
  DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1));
  DALI_TEST_EQUALS(readyCount, 1u, TEST_LOCATION);
  DALI_TEST_CHECK(firstTexture);
  DALI_TEST_CHECK(preparingAfterReload);
  DALI_TEST_EQUALS(view.GetVisualResourceStatus(ImageView::Property::IMAGE), Visual::ResourceStatus::PREPARING, TEST_LOCATION);
  if(sharedTexture)
  {
    DALI_TEST_EQUALS(otherReadyCount, 1u, TEST_LOCATION);
    DALI_TEST_EQUALS(otherView.GetVisualResourceStatus(ImageView::Property::IMAGE), Visual::ResourceStatus::READY, TEST_LOCATION);
    DALI_TEST_EQUALS(otherView.GetRendererAt(0u).GetTextures().GetTexture(0u), firstTexture, TEST_LOCATION);
  }

  // A forced reload must perform another asynchronous load and notify again.
  DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1));
  application.SendNotification();
  application.Render();
  DALI_TEST_EQUALS(readyCount, 2u, TEST_LOCATION);
  DALI_TEST_EQUALS(view.GetVisualResourceStatus(ImageView::Property::IMAGE), Visual::ResourceStatus::READY, TEST_LOCATION);
  DALI_TEST_EQUALS(view.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_CHECK(view.GetRendererAt(0u).GetTextures().GetTexture(0u) != firstTexture);
  if(sharedTexture)
  {
    DALI_TEST_EQUALS(otherReadyCount, 1u, TEST_LOCATION);
  }
  application.SendNotification();
  application.Render();
  DALI_TEST_EQUALS(readyCount, 2u, TEST_LOCATION);
  END_TEST;
}
} // namespace

int UtcDaliImageVisualReloadFromLoadComplete(void)
{
  return TestImageVisualReloadFromLoadComplete(false);
}

int UtcDaliImageVisualReloadFromLoadCompleteSharedTexture(void)
{
  return TestImageVisualReloadFromLoadComplete(true);
}

namespace
{
int TestImageVisualReloadPendingObserverFromLoadComplete(unsigned int reloadCount)
{
  ToolkitTestApplication application;
  ConnectionTracker      tracker;
  ImageView              views[3];
  Texture                completedTextures[3];
  Texture                reloadedTexture;
  unsigned int           readyCounts[3] = {0u, 0u, 0u};
  std::string            callbackOrder;

  Property::Map imageMap;
  imageMap.Add(Visual::Property::TYPE, Visual::IMAGE)
    .Add(ImageVisual::Property::URL, TEST_IMAGE_FILE_NAME)
    .Add(ImageVisual::Property::SYNCHRONOUS_LOADING, false)
    .Add(DevelImageVisual::Property::FAST_TRACK_UPLOADING, false);

  for(unsigned int index = 0u; index < 3u; ++index)
  {
    views[index] = ImageView::New();
    views[index].SetProperty(Actor::Property::SIZE, Vector2(100.0f, 100.0f));
    views[index].SetProperty(ImageView::Property::IMAGE, imageMap);
    views[index].ResourceReadySignal().Connect(&tracker, [&, index](Control)
    {
      ++readyCounts[index];
      callbackOrder += static_cast<char>('A' + index);
      const auto texture = views[index].GetRendererAt(0u).GetTextures().GetTexture(0u);
      if(index != 1u)
      {
        completedTextures[index] = texture;
      }
      else
      {
        reloadedTexture = texture;
      }
      if(index == 0u && readyCounts[index] == 1u)
      {
        callbackOrder += '[';
        // The first request removes B from the current observer list; later
        // requests must reuse its pending reload instead of duplicating it.
        for(unsigned int request = 0u; request < reloadCount; ++request)
        {
          DevelControl::DoAction(views[1], ImageView::Property::IMAGE, DevelImageVisual::Action::RELOAD, Property::Map());
        }
        callbackOrder += ']';
      }
    });
    application.GetScene().Add(views[index]);
  }

  application.SendNotification();
  application.Render();
  DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1));
  tet_printf("After original load: callbacks=%s, counts=%u/%u/%u\n", callbackOrder.c_str(), readyCounts[0], readyCounts[1], readyCounts[2]);
  DALI_TEST_EQUALS(callbackOrder, std::string("A[]C"), TEST_LOCATION);
  DALI_TEST_EQUALS(readyCounts[1], 0u, TEST_LOCATION);
  DALI_TEST_EQUALS(views[1].GetVisualResourceStatus(ImageView::Property::IMAGE), Visual::ResourceStatus::PREPARING, TEST_LOCATION);
  for(unsigned int index = 0u; index < 3u; index += 2u)
  {
    DALI_TEST_EQUALS(readyCounts[index], 1u, TEST_LOCATION);
    DALI_TEST_CHECK(completedTextures[index]);
    DALI_TEST_EQUALS(completedTextures[index], completedTextures[0], TEST_LOCATION);
  }

  DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1));
  application.SendNotification();
  application.Render();
  tet_printf("After reload: callbacks=%s, counts=%u/%u/%u\n", callbackOrder.c_str(), readyCounts[0], readyCounts[1], readyCounts[2]);
  tet_printf("B renderer has a replacement texture: %s\n", views[1].GetRendererAt(0u).GetTextures().GetTexture(0u) != completedTextures[0] ? "yes" : "no");
  DALI_TEST_EQUALS(callbackOrder, std::string("A[]CB"), TEST_LOCATION);
  DALI_TEST_EQUALS(readyCounts[0], 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(readyCounts[1], 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(readyCounts[2], 1u, TEST_LOCATION);
  DALI_TEST_CHECK(reloadedTexture);
  DALI_TEST_CHECK(reloadedTexture != completedTextures[0]);
  for(unsigned int index = 0u; index < 3u; ++index)
  {
    DALI_TEST_EQUALS(views[index].GetVisualResourceStatus(ImageView::Property::IMAGE), Visual::ResourceStatus::READY, TEST_LOCATION);
    DALI_TEST_EQUALS(views[index].GetRendererCount(), 1u, TEST_LOCATION);
  }
  application.SendNotification();
  application.Render();
  DALI_TEST_EQUALS(callbackOrder, std::string("A[]CB"), TEST_LOCATION);
  DALI_TEST_EQUALS(readyCounts[1], 1u, TEST_LOCATION);
  END_TEST;
}

} // namespace

int UtcDaliImageVisualReloadPendingObserverFromLoadComplete(void)
{
  return TestImageVisualReloadPendingObserverFromLoadComplete(1u);
}

int UtcDaliImageVisualReloadPendingObserverMultipleTimesFromLoadComplete(void)
{
  return TestImageVisualReloadPendingObserverFromLoadComplete(3u);
}

int UtcDaliImageVisualLoadFastTrackImageReload(void)
{
  tet_infoline("Test worker thread uploading with Local URL");
  ToolkitTestApplication application;

  Test::TextureUploadManager::InitalizeGraphicsController(application.GetGraphicsController());

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_IMAGE_FILE_NAME);
  propertyMap.Insert(DevelImageVisual::Property::FAST_TRACK_UPLOADING, true);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);
  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  application.GetScene().Add(actor);

  application.SendNotification();
  application.Render();

  // EventThread without callback
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1, 30, false), true, TEST_LOCATION);

  DALI_TEST_EQUALS(textureTrace.CountMethod("GenTextures"), 0, TEST_LOCATION);

  {
    // TODO : There is no way to flush TextureUploadManager in test-application's Render() now.
    // How can we make it? Should it be integration-api?
    auto textureUploadManager = Dali::Devel::TextureUploadManager::Get();
    DALI_TEST_EQUALS(textureUploadManager.ResourceUpload(), true, TEST_LOCATION);
  }
  // Render only without SendNotification(). And check whether glTexImage2D called or not.
  application.Render();

  DALI_TEST_EQUALS(textureTrace.CountMethod("GenTextures"), 1, TEST_LOCATION);

  // Reload
  Property::Map attributes;
  DevelControl::DoAction(actor, Control::CONTROL_PROPERTY_END_INDEX + 1, DevelImageVisual::Action::RELOAD, attributes);

  // EventThread with callback
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  // Check resource ready comes after
  application.SendNotification();
  application.Render();

  // Check whether renderer count is 1 or not.
  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualLoadFastTrackImagePlanes01(void)
{
  EnvironmentVariable::SetTestEnvironmentVariable(LOAD_IMAGE_YUV_PLANES_ENV, "1");
  EnvironmentVariable::SetTestEnvironmentVariable(ENABLE_DECODE_JPEG_TO_YUV_420_ENV, "1");

  ToolkitTestApplication application;

  Test::TextureUploadManager::InitalizeGraphicsController(application.GetGraphicsController());

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_YUV420_IMAGE_FILE_NAME);
  propertyMap.Insert(DevelImageVisual::Property::FAST_TRACK_UPLOADING, true);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);
  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  application.GetScene().Add(actor);

  application.SendNotification();
  application.Render();

  // EventThread without callback
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1, 30, false), true, TEST_LOCATION);

  DALI_TEST_EQUALS(textureTrace.CountMethod("GenTextures"), 0, TEST_LOCATION);

  {
    // TODO : There is no way to flush TextureUploadManager in test-application's Render() now.
    // How can we make it? Should it be integration-api?
    auto textureUploadManager = Dali::Devel::TextureUploadManager::Get();
    textureUploadManager.ResourceUpload();
    application.Render();
  }
  // Render only without SendNotification(). And check whether glTexImage2D called or not.
  application.Render();

  DALI_TEST_EQUALS(textureTrace.CountMethod("GenTextures"), 4, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  END_TEST;
}

int UtcDaliImageVisualLoadFastTrackImagePlanes02(void)
{
  EnvironmentVariable::SetTestEnvironmentVariable(LOAD_IMAGE_YUV_PLANES_ENV, "1");
  EnvironmentVariable::SetTestEnvironmentVariable(ENABLE_DECODE_JPEG_TO_YUV_420_ENV, "1");

  ToolkitTestApplication application;

  Test::TextureUploadManager::InitalizeGraphicsController(application.GetGraphicsController());

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_YUVA_WEBP_IMAGE_FILE_NAME);
  propertyMap.Insert(DevelImageVisual::Property::FAST_TRACK_UPLOADING, true);

  Visual::Base visual = factory.CreateVisual(propertyMap, Dali::Toolkit::VisualFactory::CreationOptions::IMAGE_VISUAL_LOAD_STATIC_IMAGES_ONLY);
  DALI_TEST_CHECK(visual);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);
  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  application.GetScene().Add(actor);

  application.SendNotification();
  application.Render();

  // EventThread without callback
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1, 30, false), true, TEST_LOCATION);

  DALI_TEST_EQUALS(textureTrace.CountMethod("GenTextures"), 0, TEST_LOCATION);

  {
    // TODO : There is no way to flush TextureUploadManager in test-application's Render() now.
    // How can we make it? Should it be integration-api?
    auto textureUploadManager = Dali::Devel::TextureUploadManager::Get();
    textureUploadManager.ResourceUpload();
    application.Render();
  }
  // Render only without SendNotification(). And check whether glTexImage2D called or not.
  application.Render();

  DALI_TEST_EQUALS(textureTrace.CountMethod("GenTextures"), 4, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  END_TEST;
}

int UtcDaliImageVisualLoadFastTrackImagePlanes03(void)
{
  EnvironmentVariable::SetTestEnvironmentVariable(LOAD_IMAGE_YUV_PLANES_ENV, "1");
  EnvironmentVariable::SetTestEnvironmentVariable(ENABLE_DECODE_JPEG_TO_YUV_420_ENV, "1");

  ToolkitTestApplication application;

  Test::TextureUploadManager::InitalizeGraphicsController(application.GetGraphicsController());

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_IMAGE_FILE_NAME);
  propertyMap.Insert(DevelImageVisual::Property::FAST_TRACK_UPLOADING, true);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);
  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  application.GetScene().Add(actor);

  application.SendNotification();
  application.Render();

  // EventThread without callback
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1, 30, false), true, TEST_LOCATION);

  DALI_TEST_EQUALS(textureTrace.CountMethod("GenTextures"), 0, TEST_LOCATION);

  {
    // TODO : There is no way to flush TextureUploadManager in test-application's Render() now.
    // How can we make it? Should it be integration-api?
    auto textureUploadManager = Dali::Devel::TextureUploadManager::Get();
    textureUploadManager.ResourceUpload();
    application.Render();
  }
  // Render only without SendNotification(). And check whether glTexImage2D called or not.
  application.Render();

  DALI_TEST_GREATER(textureTrace.CountMethod("GenTextures"), 0, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  END_TEST;
}

int UtcDaliImageVisualLoadFastTrackImageResourcePlanesReady(void)
{
  EnvironmentVariable::SetTestEnvironmentVariable(LOAD_IMAGE_YUV_PLANES_ENV, "1");
  EnvironmentVariable::SetTestEnvironmentVariable(ENABLE_DECODE_JPEG_TO_YUV_420_ENV, "1");

  tet_infoline("Test worker thread uploading with Local URL");
  ToolkitTestApplication application;

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_YUVA_WEBP_IMAGE_FILE_NAME);
  propertyMap.Insert(DevelImageVisual::Property::FAST_TRACK_UPLOADING, true);

  Visual::Base visual = factory.CreateVisual(propertyMap, Dali::Toolkit::VisualFactory::CreationOptions::IMAGE_VISUAL_LOAD_STATIC_IMAGES_ONLY);
  DALI_TEST_CHECK(visual);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);
  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  application.GetScene().Add(actor);

  application.SendNotification();
  application.Render();

  // EventThread with callback
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  // Check resource ready comes after
  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualLoadFastTrackImagePlanesLoadFailed(void)
{
  EnvironmentVariable::SetTestEnvironmentVariable(LOAD_IMAGE_YUV_PLANES_ENV, "1");
  EnvironmentVariable::SetTestEnvironmentVariable(ENABLE_DECODE_JPEG_TO_YUV_420_ENV, "1");

  tet_infoline("Test YUV plane loading with FastTrackUploading when load fails - shader should be updated correctly");
  ToolkitTestApplication application;

  Test::TextureUploadManager::InitalizeGraphicsController(application.GetGraphicsController());

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_INVALID_FILE_NAME); // Use invalid file to trigger load failure
  propertyMap.Insert(DevelImageVisual::Property::FAST_TRACK_UPLOADING, true);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);
  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  application.GetScene().Add(actor);

  application.SendNotification();
  application.Render();

  // EventThread with callback - wait for the fast track loading task to complete
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  // Verify that the resource status is FAILED (not stuck with wrong shader)
  Visual::ResourceStatus status = actor.GetVisualResourceStatus(Control::CONTROL_PROPERTY_END_INDEX + 1);
  DALI_TEST_EQUALS(status, Visual::ResourceStatus::FAILED, TEST_LOCATION);

  // Verify that the broken image is shown (renderer should exist with broken image)
  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);

  // Verify that the resource is ready (even though it failed, the broken image should be shown)
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);

  // Get the renderer and verify it has a valid shader (not a YUV shader that would cause rendering issues)
  Renderer renderer = actor.GetRendererAt(0);
  DALI_TEST_CHECK(renderer);

  Shader shader = renderer.GetShader();
  DALI_TEST_CHECK(shader);

  // Verify the shader is not using YUV samplers (which would indicate the shader wasn't updated properly)
  Property::Value programValue = shader.GetProperty(Shader::Property::PROGRAM);
  DALI_TEST_CHECK(programValue.GetType() == Property::MAP);
  const Property::Map* programMap = programValue.GetMap();
  DALI_TEST_CHECK(programMap);

  const Property::Value* fragmentValue = programMap->Find("fragment");
  DALI_TEST_CHECK(fragmentValue);

  Dali::String fragmentShader = fragmentValue->Get<Dali::String>();
  std::string  fragmentStr(fragmentShader.CStr(), fragmentShader.Size());

  // The fragment shader should NOT contain YUV-specific sampler names like "IS_REQUIRED_YUV_TO_RGB", "IS_REQUIRED_UNIFIED_YUV_AND_RGB", "IS_REQUIRED_YUV_ALPHA"
  bool hasYuvSamplers = (fragmentStr.find("#define IS_REQUIRED_YUV_TO_RGB") != std::string::npos ||
                         fragmentStr.find("#define IS_REQUIRED_UNIFIED_YUV_AND_RGB") != std::string::npos ||
                         fragmentStr.find("#define IS_REQUIRED_YUV_ALPHA") != std::string::npos);

  // Note: The broken image shader should use regular sampler, not YUV samplers
  // This test verifies the shader was updated correctly after load failure
  DALI_TEST_EQUALS(hasYuvSamplers, false, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualDebugImageVisualShaderP1(void)
{
  EnvironmentVariable::SetTestEnvironmentVariable(DALI_DEBUG_IMAGE_VISUAL_SHADER_ENV, "1");
  EnvironmentVariable::SetTestEnvironmentVariable(DALI_DEBUG_IMAGE_VISUAL_SHADER_SCRIPT_FILE_NAME_ENV, "validFile"); // Try to load not exist file.

  // Set valid script file
  Test::StyleMonitor::SetThemeFileOutput("validFile", VALID_DEBUG_SHADER_SCRIPT);

  ToolkitTestApplication application;

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_IMAGE_FILE_NAME);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);
  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  application.GetScene().Add(actor);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.CountMethod("GenTextures"), 1, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualDebugImageVisualShaderN1(void)
{
  EnvironmentVariable::SetTestEnvironmentVariable(DALI_DEBUG_IMAGE_VISUAL_SHADER_ENV, "1");
  EnvironmentVariable::SetTestEnvironmentVariable(DALI_DEBUG_IMAGE_VISUAL_SHADER_SCRIPT_FILE_NAME_ENV, "notJsonFile"); // Try to load exist file, but not a json

  // Set invalid script file
  Test::StyleMonitor::SetThemeFileOutput("notJsonFile", "1");

  ToolkitTestApplication application;

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_IMAGE_FILE_NAME);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);
  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  application.GetScene().Add(actor);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.CountMethod("GenTextures"), 1, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualDebugImageVisualShaderN2(void)
{
  EnvironmentVariable::SetTestEnvironmentVariable(DALI_DEBUG_IMAGE_VISUAL_SHADER_ENV, "1");
  EnvironmentVariable::SetTestEnvironmentVariable(DALI_DEBUG_IMAGE_VISUAL_SHADER_SCRIPT_FILE_NAME_ENV, std::string(THROW_EXCEPTION_STYLE_FILE_NAME).c_str()); // Try to load file that throw some exception

  // Set throw exception script file
  Test::StyleMonitor::SetThemeFileOutput(std::string(THROW_EXCEPTION_STYLE_FILE_NAME), "1");

  ToolkitTestApplication application;

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_IMAGE_FILE_NAME);

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);
  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  application.GetScene().Add(actor);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.CountMethod("GenTextures"), 1, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualSynchronousSizing01(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliImageVisualSynchronousSizing01");

  Vector2  size   = Vector2(64.0f, 64.0f);
  uint32_t width  = 64;
  uint32_t height = 64;

  Property::Map imagePropertyMap;
  imagePropertyMap.Insert(Toolkit::Visual::Property::TYPE, Toolkit::Visual::IMAGE);
  imagePropertyMap.Insert(Toolkit::ImageVisual::Property::URL, TEST_IMAGE_FILE_NAME);
  imagePropertyMap.Insert(Toolkit::DevelImageVisual::Property::SYNCHRONOUS_SIZING, true);

  Toolkit::ImageView imageView = Toolkit::ImageView::New();
  imageView.SetProperty(Toolkit::ImageView::Property::IMAGE, imagePropertyMap);
  imageView.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  imageView.SetProperty(Actor::Property::PIVOT, Pivot::CENTER);
  imageView.SetProperty(Actor::Property::SIZE, size);

  DALI_TEST_EQUALS(imageView.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(imageView);

  // Explicit dimensions are available before the first layout: never upload 128x128.
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  // The first texture already has the requested size.
  Renderer   renderer = imageView.GetRendererAt(0);
  TextureSet textures = renderer.GetTextures();
  DALI_TEST_EQUALS(textures.GetTextureCount(), 1u, TEST_LOCATION);

  Texture texture = textures.GetTexture(0);
  DALI_TEST_EQUALS(texture.GetWidth(), width, TEST_LOCATION);
  DALI_TEST_EQUALS(texture.GetHeight(), height, TEST_LOCATION);
  Texture firstTexture = texture;

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(imageView.GetRendererCount(), 1u, TEST_LOCATION);

  // Set size again
  imageView.SetProperty(Actor::Property::SIZE, size);

  // Check (reloaded image texture size == actor size)
  renderer = imageView.GetRendererAt(0);
  textures = renderer.GetTextures();
  DALI_TEST_EQUALS(textures.GetTextureCount(), 1u, TEST_LOCATION);

  texture = textures.GetTexture(0);
  DALI_TEST_CHECK(texture == firstTexture);
  DALI_TEST_EQUALS(texture.GetWidth(), width, TEST_LOCATION);
  DALI_TEST_EQUALS(texture.GetHeight(), height, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualSynchronousSizing02(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliImageVisualSynchronousSizing02");

  Property::Map imagePropertyMap;
  imagePropertyMap.Insert(Toolkit::Visual::Property::TYPE, Toolkit::Visual::IMAGE);
  imagePropertyMap.Insert(Toolkit::ImageVisual::Property::URL, TEST_IMAGE_FILE_NAME);
  imagePropertyMap.Insert(Toolkit::DevelImageVisual::Property::SYNCHRONOUS_SIZING, true);

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Visual::Base visual = factory.CreateVisual(imagePropertyMap);

  Vector2 size;

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f)); // set size(1), no renderer yet
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), false, TEST_LOCATION);

  application.GetScene().Add(actor);

  // load image as size 0x0 (Since we cannot ensure the size of actor yet)
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification(); // require to load size(1)

  // load image as size 200x200 (Now we can ensure the size of actor is 200x200)
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  actor.SetProperty(Actor::Property::SIZE, Vector2(100.f, 100.f)); // set size(2), no renderer yet
  visual.GetNaturalSize(size);                                     // get size(1)
  DALI_TEST_EQUALS(size, Vector2(200.0f, 200.0f), 0.001f, TEST_LOCATION);

  application.SendNotification(); // require to load size(2)
  application.Render();

  // reload image
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  visual.GetNaturalSize(size); // get size(2)
  DALI_TEST_EQUALS(size, Vector2(100.0f, 100.0f), 0.001f, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualSynchronousSizing03(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcDaliImageVisualSynchronousSizing03");

  Property::Map imagePropertyMap;
  imagePropertyMap.Insert(Toolkit::Visual::Property::TYPE, Toolkit::Visual::IMAGE);
  imagePropertyMap.Insert(Toolkit::ImageVisual::Property::URL, TEST_IMAGE_FILE_NAME);
  imagePropertyMap.Insert("synchronousSizing", true);

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Visual::Base visual1 = factory.CreateVisual(imagePropertyMap); // Create duplicated visuals, to check whether cache system works well.
  Visual::Base visual2 = factory.CreateVisual(imagePropertyMap);
  Visual::Base visual3 = factory.CreateVisual(imagePropertyMap);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual1);
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 2, visual2);
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 3, visual3);

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f)); // set size(1), no renderer yet
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), false, TEST_LOCATION);

  application.GetScene().Add(actor);

  // load image as size 0x0 (Since we cannot ensure the size of actor yet)
  // NOTE : This behavior might be changed in future.
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.GetRendererCount(), 3u, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);

  application.SendNotification(); // require to load size(1)

  // load image as size 200x200 (Now we can ensure the size of actor is 200x200)
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 3u, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.CountMethod("GenTextures"), 2, TEST_LOCATION);

  textureTrace.Reset();

  // Unparent and Add again. Check whether the texture is cached.
  actor.Unparent();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(actor.GetRendererCount(), 3u, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.CountMethod("GenTextures"), 0, TEST_LOCATION);

  textureTrace.Reset();

  actor.SetProperty(Actor::Property::SIZE, Vector2(100.f, 100.f)); // set size(2)

  DALI_TEST_EQUALS(actor.GetRendererCount(), 3u, TEST_LOCATION);
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.CountMethod("GenTextures"), 0, TEST_LOCATION);

  application.SendNotification(); // require to load size(2)

  // load image as size 100x100 (Now we can ensure the size of actor is 100x100)
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(textureTrace.CountMethod("GenTextures"), 1, TEST_LOCATION);

  END_TEST;
}

int UtcDaliImageVisualSynchronousRemoteImageLoading(void)
{
  ToolkitTestApplication application;
  tet_infoline("Test synchronous loading with remote image should be forced to async and not fail");

  VisualFactory factory = VisualFactory::Get();
  DALI_TEST_CHECK(factory);

  Property::Map propertyMap;
  propertyMap.Insert(Toolkit::Visual::Property::TYPE, Visual::IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_REMOTE_IMAGE_FILE_NAME);
  propertyMap.Insert(ImageVisual::Property::SYNCHRONOUS_LOADING, true); // Request synchronous loading

  Visual::Base visual = factory.CreateVisual(propertyMap);
  DALI_TEST_CHECK(visual);

  TestGlAbstraction& gl           = application.GetGlAbstraction();
  TraceCallStack&    textureTrace = gl.GetTextureTrace();
  textureTrace.Enable(true);

  DummyControl      actor     = DummyControl::New();
  DummyControlImpl& dummyImpl = static_cast<DummyControlImpl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(Control::CONTROL_PROPERTY_END_INDEX + 1, visual);

  actor.SetProperty(Actor::Property::SIZE, Vector2(200.f, 200.f));
  DALI_TEST_EQUALS(actor.GetRendererCount(), 0u, TEST_LOCATION);

  application.GetScene().Add(actor);
  application.SendNotification();

  // For remote images, even with synchronous loading requested, it should be forced to async
  // So we need to wait for async loading to complete
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  // Verify that the image loaded successfully (renderer created and texture bound)
  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(textureTrace.FindMethod("BindTexture"), true, TEST_LOCATION);

  // Verify that the resource is ready (async loading completed successfully)
  DALI_TEST_EQUALS(actor.IsResourceReady(), true, TEST_LOCATION);

  // Verify that the visual resource status is READY (not FAILED)
  Visual::ResourceStatus status = actor.GetVisualResourceStatus(Control::CONTROL_PROPERTY_END_INDEX + 1);
  DALI_TEST_EQUALS(status, Visual::ResourceStatus::READY, TEST_LOCATION);

  application.GetScene().Remove(actor);
  DALI_TEST_CHECK(actor.GetRendererCount() == 0u);

  END_TEST;
}

int UtcDaliImageVisualUpdatePixelAreaByAction(void)
{
  ToolkitTestApplication application;
  tet_infoline("ImageVisual animate pixel area");

  static std::vector<UniformData> customUniforms =
    {
      UniformData("pixelArea", Property::Type::VECTOR4),
    };

  TestGraphicsController& graphics = application.GetGraphicsController();
  graphics.AddCustomUniforms(customUniforms);

  VisualFactory factory = VisualFactory::Get();
  Property::Map propertyMap;
  propertyMap.Insert(Visual::Property::TYPE, Visual::ANIMATED_IMAGE);
  propertyMap.Insert(ImageVisual::Property::URL, TEST_IMAGE_FILE_NAME);
  propertyMap.Insert("mixColor", Color::BLUE);
  propertyMap.Insert(ImageVisual::Property::SYNCHRONOUS_LOADING, true);
  Visual::Base visual = factory.CreateVisual(propertyMap);

  DummyControl        actor     = DummyControl::New(true);
  Impl::DummyControl& dummyImpl = static_cast<Impl::DummyControl&>(actor.GetImplementation());
  dummyImpl.RegisterVisual(DummyControl::Property::TEST_VISUAL, visual);

  actor.SetProperty(Actor::Property::SIZE, Vector2(2000, 2000));
  actor.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  actor.SetProperty(Actor::Property::COLOR_MULTIPLIER, Color::BLACK);
  application.GetScene().Add(actor);

  DALI_TEST_EQUALS(actor.GetRendererCount(), 1u, TEST_LOCATION);

  Renderer renderer = actor.GetRendererAt(0);

  application.SendNotification();
  application.Render(0);

  // Default uniform is full-rect
  DALI_TEST_EQUALS(application.GetGlAbstraction().CheckUniformValue<Vector4>("pixelArea", Vector4(0.0f, 0.0f, 1.0f, 1.0f)), true, TEST_LOCATION);

  Property::Map attributes;
  Vector4       targetPixelArea = Vector4(0.0f, 1.0f, 1.0f, -1.0f);

  attributes.Add(ImageVisual::Property::PIXEL_AREA, targetPixelArea);
  DevelControl::DoAction(actor, DummyControl::Property::TEST_VISUAL, Dali::Toolkit::DevelVisual::Action::UPDATE_PROPERTY, attributes);

  Property::Map resultMap;
  resultMap = actor.GetProperty<Property::Map>(DummyControl::Property::TEST_VISUAL);

  Property::Value* value = resultMap.Find(ImageVisual::Property::PIXEL_AREA);
  DALI_TEST_CHECK(value);
  DALI_TEST_EQUALS(targetPixelArea, value->Get<Vector4>(), TEST_LOCATION);

  application.SendNotification();
  application.Render(0);

  // Check uniform value updated
  DALI_TEST_EQUALS(application.GetGlAbstraction().CheckUniformValue<Vector4>("pixelArea", targetPixelArea), true, TEST_LOCATION);

  targetPixelArea = Vector4(-1.0f, -1.0f, 3.0f, 3.0f);

  attributes.Clear();
  attributes.Add(ImageVisual::Property::PIXEL_AREA, targetPixelArea);
  DevelControl::DoAction(actor, DummyControl::Property::TEST_VISUAL, Dali::Toolkit::DevelVisual::Action::UPDATE_PROPERTY, attributes);

  resultMap = actor.GetProperty<Property::Map>(DummyControl::Property::TEST_VISUAL);

  value = resultMap.Find(ImageVisual::Property::PIXEL_AREA);
  DALI_TEST_CHECK(value);
  DALI_TEST_EQUALS(targetPixelArea, value->Get<Vector4>(), TEST_LOCATION);

  application.SendNotification();
  application.Render(0);

  // Check uniform value updated
  DALI_TEST_EQUALS(application.GetGlAbstraction().CheckUniformValue<Vector4>("pixelArea", targetPixelArea), true, TEST_LOCATION);

  END_TEST;
}

// Inspect the first completed upload before sending any relayout notification.
int UtcDaliImageVisualExplicitSizeFirstUpload(void)
{
  ToolkitTestApplication   application;
  std::vector<std::string> urls{TEST_IMAGE_FILE_NAME, TEST_LARGE_IMAGE_FILE_NAME};
  if(const char* remote = std::getenv("DALI_TEST_SIZING_REMOTE_URL"))
  {
    urls.emplace_back(remote); // Optional loopback HTTP fixture for integration runs.
  }
  for(const auto& url : urls)
  {
    for(bool synchronous : {false, true})
    {
      Property::Map properties;
      properties.Add(Toolkit::Visual::Property::TYPE, Toolkit::Visual::IMAGE)
        .Add(Toolkit::ImageVisual::Property::URL, url.c_str())
        .Add(Toolkit::ImageVisual::Property::SYNCHRONOUS_LOADING, synchronous)
        .Add(Toolkit::DevelImageVisual::Property::SYNCHRONOUS_SIZING, true)
        .Add(Toolkit::ImageVisual::Property::DESIRED_WIDTH, 16)
        .Add(Toolkit::ImageVisual::Property::DESIRED_HEIGHT, 16);
      auto view = Toolkit::ImageView::New();
      view.SetProperty(Toolkit::ImageView::Property::IMAGE, properties);
      // Size is intentionally set after the image; the hint must use current values.
      view.SetProperty(Actor::Property::SIZE, synchronous ? Vector2(100, 100) : Vector2(40, 40));
      view.SetProperty(DevelActor::Property::MINIMUM_SIZE, Vector2(80, 80));
      view.SetProperty(DevelActor::Property::MAXIMUM_SIZE, Vector2(80, 80));
      view.SetProperty(Toolkit::Control::Property::PADDING, Extents(8, 8, 8, 8));
      DALI_TEST_EQUALS(view.GetRendererCount(), 0u, TEST_LOCATION);
      application.GetScene().Add(view);
      if(!synchronous || url.find("http") == 0)
      {
        DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1));
      }
      DALI_TEST_EQUALS(view.GetRendererCount(), 1u, TEST_LOCATION);
      auto texture = view.GetRendererAt(0).GetTextures().GetTexture(0);
      DALI_TEST_EQUALS(texture.GetWidth(), 64u, TEST_LOCATION);
      DALI_TEST_EQUALS(texture.GetHeight(), 64u, TEST_LOCATION);
      application.SendNotification();
      application.Render();
      DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1, 1), false, TEST_LOCATION);
      DALI_TEST_CHECK(view.GetRendererAt(0).GetTextures().GetTexture(0) == texture);
      // Later size changes must reload without being constrained by the initial size.
      view.SetProperty(DevelActor::Property::MINIMUM_SIZE, Vector2::ZERO);
      view.SetProperty(Actor::Property::SIZE, Vector2(64, 64));
      application.SendNotification();
      application.Render();
      if(!synchronous || url.find("http") == 0)
      {
        DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1));
      }
      application.SendNotification();
      application.Render();
      texture = view.GetRendererAt(0).GetTextures().GetTexture(0);
      DALI_TEST_EQUALS(texture.GetWidth(), 48u, TEST_LOCATION);
      DALI_TEST_EQUALS(texture.GetHeight(), 48u, TEST_LOCATION);
      application.GetScene().Remove(view);
      application.SendNotification();
      application.Render();
    }
  }
  END_TEST;
}

int UtcDaliImageVisualExplicitSizeFallbacks(void)
{
  ToolkitTestApplication application;
  // The optimization must not alter desired-size, immediate, fitting, or auto-layout semantics.
  for(int scenario = 0; scenario < 6; ++scenario)
  {
    Property::Map properties;
    properties.Add(Toolkit::Visual::Property::TYPE, Toolkit::Visual::IMAGE)
      .Add(Toolkit::ImageVisual::Property::URL, TEST_IMAGE_FILE_NAME)
      .Add(Toolkit::ImageVisual::Property::SYNCHRONOUS_LOADING, true)
      .Add(Toolkit::DevelImageVisual::Property::SYNCHRONOUS_SIZING, scenario != 0);
    if(scenario == 0)
    {
      properties.Add(Toolkit::ImageVisual::Property::DESIRED_WIDTH, 32)
        .Add(Toolkit::ImageVisual::Property::DESIRED_HEIGHT, 32);
    }
    if(scenario == 1)
    {
      properties.Add(Toolkit::ImageVisual::Property::LOAD_POLICY, Toolkit::ImageVisual::LoadPolicy::IMMEDIATE);
    }
    if(scenario == 2)
    {
      properties.Add(DevelVisual::Property::VISUAL_FITTING_MODE, DevelVisual::CENTER);
    }
    auto view = Toolkit::ImageView::New();
    view.SetProperty(Actor::Property::SIZE, scenario == 4 ? Vector2(0, 64) : Vector2(64, 64));
    if(scenario == 3)
    {
      DevelActor::SetResizePolicy(view, ResizePolicy::FILL_TO_PARENT, Dimension::WIDTH);
    }
    if(scenario == 5)
    {
      Property::Map transform;
      transform.Add(Visual::Transform::Property::SIZE, Vector2(0.5f, 0.5f));
      properties.Add(Visual::Property::TRANSFORM, transform);
    }
    view.SetProperty(Toolkit::ImageView::Property::IMAGE, properties);
    application.GetScene().Add(view);
    auto texture = view.GetRendererAt(0).GetTextures().GetTexture(0);
    DALI_TEST_EQUALS(texture.GetWidth(), scenario == 0 ? 32u : 128u, TEST_LOCATION);
    DALI_TEST_EQUALS(texture.GetHeight(), scenario == 0 ? 32u : 128u, TEST_LOCATION);
    application.GetScene().Remove(view);
  }
  END_TEST;
}

int UtcDaliImageVisualExplicitSizeShaderAndMask(void)
{
  ToolkitTestApplication application;
  for(int scenario = 0; scenario < 3; ++scenario)
  {
    for(bool synchronous : {false, true})
    {
      Property::Map properties;
      properties.Add(Visual::Property::TYPE, Visual::IMAGE)
        .Add(ImageVisual::Property::URL, TEST_IMAGE_FILE_NAME)
        .Add(ImageVisual::Property::SYNCHRONOUS_LOADING, synchronous)
        .Add(DevelImageVisual::Property::SYNCHRONOUS_SIZING, true);
      if(scenario == 0)
      {
        Property::Map shader;
        shader.Add(Visual::Shader::Property::FRAGMENT_SHADER, "Foobar");
        properties.Add(Visual::Property::SHADER, shader);
      }
      else
      {
        properties.Add(ImageVisual::Property::ALPHA_MASK_URL, TEST_MASK_IMAGE_FILE_NAME)
          .Add(ImageVisual::Property::CROP_TO_MASK, true)
          .Add(DevelImageVisual::Property::MASKING_TYPE, scenario == 1 ? DevelImageVisual::MaskingType::MASKING_ON_LOADING : DevelImageVisual::MaskingType::MASKING_ON_RENDERING);
      }
      auto view = Toolkit::ImageView::New();
      view.SetProperty(Actor::Property::SIZE, Vector2(64, 64));
      view.SetProperty(Toolkit::ImageView::Property::IMAGE, properties);
      application.GetScene().Add(view);
      if(!synchronous)
      {
        DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(scenario == 0 ? 1 : scenario == 1 ? 3
                                                                                          : 2));
      }
      auto textures = view.GetRendererAt(0).GetTextures();
      auto texture  = textures.GetTexture(0);
      DALI_TEST_EQUALS(texture.GetWidth(), 64u, TEST_LOCATION);
      DALI_TEST_EQUALS(texture.GetHeight(), 64u, TEST_LOCATION);
      DALI_TEST_EQUALS(textures.GetTextureCount(), scenario == 2 ? 2u : 1u, TEST_LOCATION);
      application.SendNotification();
      application.Render();
      DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1, 1), false, TEST_LOCATION);
      DALI_TEST_CHECK(view.GetRendererAt(0).GetTextures().GetTexture(0) == texture);
      if(synchronous)
      {
        for(uint32_t size : {32u, 96u, 48u})
        {
          view.SetProperty(Actor::Property::SIZE, Vector2(size, size));
          application.SendNotification();
          textures = view.GetRendererAt(0).GetTextures();
          texture  = textures.GetTexture(0);
          DALI_TEST_EQUALS(texture.GetWidth(), size, TEST_LOCATION);
          DALI_TEST_EQUALS(texture.GetHeight(), size, TEST_LOCATION);
          DALI_TEST_EQUALS(textures.GetTextureCount(), scenario == 2 ? 2u : 1u, TEST_LOCATION);
          application.Render();
        }
      }
      application.GetScene().Remove(view);
      application.SendNotification();
      application.Render();
    }
  }
  END_TEST;
}

int UtcDaliImageVisualSynchronousSizingResizeReleasesTextures(void)
{
  ToolkitTestApplication application;
  auto&                  gl = application.GetGlAbstraction();
  Property::Map          properties;
  properties.Add(Visual::Property::TYPE, Visual::IMAGE)
    .Add(ImageVisual::Property::URL, TEST_IMAGE_FILE_NAME)
    .Add(ImageVisual::Property::SYNCHRONOUS_LOADING, true)
    .Add(DevelImageVisual::Property::SYNCHRONOUS_SIZING, true);
  auto view = Toolkit::ImageView::New();
  view.SetProperty(Actor::Property::SIZE, Vector2(64, 64));
  view.SetProperty(Toolkit::ImageView::Property::IMAGE, properties);
  application.GetScene().Add(view);
  application.SendNotification();
  application.Render();
  const auto liveTextures = gl.GetNumGeneratedTextures();

  for(uint32_t size : {48u, 32u, 80u, 48u})
  {
    auto           texture = view.GetRendererAt(0).GetTextures().GetTexture(0);
    WeakHandleBase previous(texture);
    texture.Reset(); // The test must not keep the old texture alive.
    const auto previousId = gl.GetLastGenTextureId();
    gl.ClearDeletedTextures();

    view.SetProperty(Actor::Property::SIZE, Vector2(size, size));
    application.SendNotification();
    texture = view.GetRendererAt(0).GetTextures().GetTexture(0);
    DALI_TEST_EQUALS(texture.GetWidth(), size, TEST_LOCATION);
    DALI_TEST_EQUALS(texture.GetHeight(), size, TEST_LOCATION);
    DALI_TEST_CHECK(texture != previous.GetBaseHandle());
    texture.Reset();

    // Flush queued cache removal and render-side resource destruction.
    for(int frame = 0; frame < 3; ++frame)
    {
      application.SendNotification();
      application.Render();
    }
    DALI_TEST_CHECK(!previous.GetBaseHandle());
    DALI_TEST_CHECK(gl.CheckTextureDeleted(previousId));
    DALI_TEST_EQUALS(gl.GetNumGeneratedTextures(), liveTextures, TEST_LOCATION);
  }
  END_TEST;
}

int UtcDaliImageVisualExplicitSizeFittingAndBuffer(void)
{
  ToolkitTestApplication application;
  auto                   bufferUrl = Dali::Toolkit::ImageUrlUtils::GenerateUrl(ConvertFileToEncodedImageBuffer(TEST_IMAGE_FILE_NAME));
  const std::string      localUrl  = TEST_IMAGE_FILE_NAME;
  for(const auto& url : {localUrl, std::string(bufferUrl.GetUrl().CStr())})
  {
    for(auto mode : {DevelVisual::FILL, DevelVisual::FIT_KEEP_ASPECT_RATIO, DevelVisual::OVER_FIT_KEEP_ASPECT_RATIO})
    {
      for(bool synchronous : {false, true})
      {
        auto view = Toolkit::ImageView::New();
        view.SetProperty(Actor::Property::SIZE, Vector2(80, 40));
        Property::Map properties;
        properties.Add(Visual::Property::TYPE, Visual::IMAGE)
          .Add(ImageVisual::Property::URL, url.c_str())
          .Add(ImageVisual::Property::SYNCHRONOUS_LOADING, synchronous)
          .Add(DevelImageVisual::Property::SYNCHRONOUS_SIZING, true)
          .Add(DevelVisual::Property::VISUAL_FITTING_MODE, mode);
        view.SetProperty(Toolkit::ImageView::Property::IMAGE, properties);
        application.GetScene().Add(view);
        if(!synchronous)
        {
          DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1));
        }
        // The square source covers the rectangular request without losing its aspect ratio.
        auto texture = view.GetRendererAt(0).GetTextures().GetTexture(0);
        DALI_TEST_EQUALS(texture.GetWidth(), 80u, TEST_LOCATION);
        DALI_TEST_EQUALS(texture.GetHeight(), 80u, TEST_LOCATION);
        application.SendNotification();
        application.Render();
        if(!synchronous && mode == DevelVisual::FIT_KEEP_ASPECT_RATIO)
        {
          DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1));
        }
        application.SendNotification();
        application.Render();
        texture                 = view.GetRendererAt(0).GetTextures().GetTexture(0);
        const uint32_t expected = mode == DevelVisual::FIT_KEEP_ASPECT_RATIO ? 40u : 80u;
        DALI_TEST_EQUALS(texture.GetWidth(), expected, TEST_LOCATION);
        DALI_TEST_EQUALS(texture.GetHeight(), expected, TEST_LOCATION);
        application.GetScene().Remove(view);
        application.SendNotification();
        application.Render();
      }
    }
  }
  END_TEST;
}

int UtcDaliImageVisualInitialSizeOnEnableAndReplacement(void)
{
  ToolkitTestApplication application;
  for(bool synchronous : {false, true})
  {
    // The first scene attachment is delayed until after the size changes.
    auto view = Toolkit::ImageView::New();
    view.SetProperty(Actor::Property::SIZE, Vector2(64, 64));
    Property::Map properties;
    properties.Add(Visual::Property::TYPE, Visual::IMAGE)
      .Add(ImageVisual::Property::URL, TEST_IMAGE_FILE_NAME)
      .Add(ImageVisual::Property::SYNCHRONOUS_LOADING, synchronous)
      .Add(DevelImageVisual::Property::SYNCHRONOUS_SIZING, true);
    view.SetProperty(Toolkit::ImageView::Property::IMAGE, properties);
    auto& impl = Toolkit::GetImplementation(view);
    DevelControl::EnableVisual(impl, Toolkit::ImageView::Property::IMAGE, false);
    application.GetScene().Add(view);
    view.SetProperty(Actor::Property::SIZE, Vector2(40, 40));
    DevelControl::EnableVisual(impl, Toolkit::ImageView::Property::IMAGE, true);
    if(!synchronous)
    {
      DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1));
    }
    auto texture = view.GetRendererAt(0).GetTextures().GetTexture(0);
    DALI_TEST_EQUALS(texture.GetWidth(), 40u, TEST_LOCATION);
    DALI_TEST_EQUALS(texture.GetHeight(), 40u, TEST_LOCATION);

    // Replacing a visual on scene must also use the latest size before relayout.
    view.SetProperty(Actor::Property::SIZE, Vector2(80, 80));
    properties.Add(ImageVisual::Property::DESIRED_WIDTH, 16)
      .Add(ImageVisual::Property::DESIRED_HEIGHT, 16);
    view.SetProperty(Toolkit::ImageView::Property::IMAGE, properties);
    if(!synchronous)
    {
      DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1));
    }
    texture = view.GetRendererAt(0).GetTextures().GetTexture(0);
    DALI_TEST_EQUALS(texture.GetWidth(), 80u, TEST_LOCATION);
    DALI_TEST_EQUALS(texture.GetHeight(), 80u, TEST_LOCATION);
    application.GetScene().Remove(view);
    application.SendNotification();
    application.Render();
  }
  END_TEST;
}

namespace
{
struct TemporaryImageFile
{
  TemporaryImageFile()
  {
    const int descriptor = mkstemp(filename);
    DALI_ASSERT_ALWAYS(descriptor >= 0);
    close(descriptor);
  }

  ~TemporaryImageFile()
  {
    std::remove(filename);
  }

  bool CopyFrom(const char* source)
  {
    std::ifstream input(source, std::ios::binary);
    std::ofstream output(filename, std::ios::binary | std::ios::trunc);
    output << input.rdbuf();
    return input.good() && output.good();
  }

  void Clear()
  {
    std::ofstream output(filename, std::ios::trunc);
  }

  char filename[32] = "/tmp/dali-image-visual-XXXXXX";
};

int TestSynchronousImageRecovery(bool reload, bool brokenImage = true, bool synchronousSizing = true)
{
  ToolkitTestApplication application;
  TemporaryImageFile     file;
  Property::Map          imageMap;
  imageMap.Add(Visual::Property::TYPE, Visual::IMAGE)
    .Add(ImageVisual::Property::URL, file.filename)
    .Add(ImageVisual::Property::SYNCHRONOUS_LOADING, true)
    .Add(DevelImageVisual::Property::ENABLE_BROKEN_IMAGE, brokenImage)
    .Add(DevelImageVisual::Property::SYNCHRONOUS_SIZING, synchronousSizing);

  auto view = ImageView::New();
  view.SetProperty(Actor::Property::SIZE, Vector2(64, 64));
  view.SetProperty(ImageView::Property::IMAGE, imageMap);
  view.ResourceReadySignal().Connect(&ResourceReadySignal);
  application.GetScene().Add(view);
  application.SendNotification();
  application.Render();
  DALI_TEST_EQUALS(view.GetVisualResourceStatus(ImageView::Property::IMAGE), Visual::ResourceStatus::FAILED, TEST_LOCATION);

  // Exercise both failure -> success and success -> failure, then recover again.
  for(uint32_t size : {48u, 32u, 16u})
  {
    const bool success = size != 32u;
    if(success)
    {
      DALI_TEST_CHECK(file.CopyFrom(TEST_IMAGE_FILE_NAME));
    }
    else
    {
      file.Clear();
    }
    ClearReadyIds();
    if(reload)
    {
      DevelControl::DoAction(view, ImageView::Property::IMAGE, DevelImageVisual::Action::RELOAD, Property::Map());
    }
    else
    {
      view.SetProperty(Actor::Property::SIZE, Vector2(size, size));
    }
    application.SendNotification();
    application.Render();
    DALI_TEST_EQUALS(view.GetVisualResourceStatus(ImageView::Property::IMAGE), success ? Visual::ResourceStatus::READY : Visual::ResourceStatus::FAILED, TEST_LOCATION);
    DALI_TEST_EQUALS(gReadyIds.size(), 1u, TEST_LOCATION);
    if(success)
    {
      DALI_TEST_EQUALS(view.GetRendererCount(), 1u, TEST_LOCATION);
      const auto     texture      = view.GetRendererAt(0).GetTextures().GetTexture(0);
      const uint32_t expectedSize = synchronousSizing ? (reload ? 64u : size) : 128u;
      DALI_TEST_EQUALS(texture.GetWidth(), expectedSize, TEST_LOCATION);
      DALI_TEST_EQUALS(texture.GetHeight(), expectedSize, TEST_LOCATION);
    }
    // Further layout notifications must not duplicate the completion signal.
    application.SendNotification();
    application.Render();
    DALI_TEST_EQUALS(gReadyIds.size(), 1u, TEST_LOCATION);
  }
  END_TEST;
}

int TestImageReloadBeforeLayout(bool zeroSizeLayout, bool parentSizing)
{
  ToolkitTestApplication application;
  Property::Map          imageMap;
  imageMap.Add(Visual::Property::TYPE, Visual::IMAGE)
    .Add(ImageVisual::Property::URL, TEST_IMAGE_FILE_NAME)
    .Add(DevelImageVisual::Property::SYNCHRONOUS_SIZING, true)
    .Add(ImageVisual::Property::RELEASE_POLICY, ImageVisual::ReleasePolicy::NEVER);

  auto parent = Actor::New();
  parent.SetProperty(Actor::Property::SIZE, Vector2(64, 84));
  application.GetScene().Add(parent);
  auto view = ImageView::New();
  view.SetProperty(Actor::Property::SIZE, Vector2(64, 84));
  if(parentSizing)
  {
    DevelActor::SetResizePolicy(view, ResizePolicy::FILL_TO_PARENT, Dimension::ALL_DIMENSIONS);
  }
  view.SetProperty(ImageView::Property::IMAGE, imageMap);
  parent.Add(view);
  DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1));
  application.SendNotification();
  if(parentSizing)
  {
    DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1));
  }
  application.SendNotification();
  application.Render();
  const auto previousTexture = view.GetRendererAt(0).GetTextures().GetTexture(0);

  // Rebuild before layout with no usable initial size, retaining the sized cache.
  if(!parentSizing)
  {
    view.SetProperty(Actor::Property::SIZE, Vector2::ZERO);
  }
  view.SetProperty(ImageView::Property::IMAGE, imageMap);
  DevelControl::DoAction(view, ImageView::Property::IMAGE, DevelImageVisual::Action::RELOAD, Property::Map());
  DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1));
  if(zeroSizeLayout)
  {
    application.SendNotification();
    application.Render();
  }
  if(!parentSizing)
  {
    view.SetProperty(Actor::Property::SIZE, Vector2(64, 84));
  }
  application.SendNotification();
  application.Render();
  DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1));
  application.SendNotification();
  application.Render();
  const auto texture = view.GetRendererAt(0).GetTextures().GetTexture(0);
  DALI_TEST_CHECK(texture != previousTexture);
  DALI_TEST_EQUALS(texture.GetWidth(), previousTexture.GetWidth(), TEST_LOCATION);
  DALI_TEST_EQUALS(texture.GetHeight(), previousTexture.GetHeight(), TEST_LOCATION);
  DALI_TEST_EQUALS(view.GetVisualResourceStatus(ImageView::Property::IMAGE), Visual::ResourceStatus::READY, TEST_LOCATION);
  END_TEST;
}
} // namespace

int UtcDaliImageVisualSynchronousResizeRecovery(void)
{
  return TestSynchronousImageRecovery(false);
}

int UtcDaliImageVisualSynchronousReloadRecovery(void)
{
  return TestSynchronousImageRecovery(true);
}

int UtcDaliImageVisualSynchronousResizeRecoveryWithoutBrokenImage(void)
{
  return TestSynchronousImageRecovery(false, false);
}

int UtcDaliImageVisualSynchronousReloadRecoveryWithoutBrokenImage(void)
{
  return TestSynchronousImageRecovery(true, false);
}

int UtcDaliImageVisualSynchronousReloadRecoveryWithoutSynchronousSizing(void)
{
  return TestSynchronousImageRecovery(true, true, false);
}

int UtcDaliImageVisualSynchronousSizingReloadBeforeLayout(void)
{
  return TestImageReloadBeforeLayout(false, false);
}

int UtcDaliImageVisualSynchronousSizingReloadBeforeZeroSizeLayout(void)
{
  return TestImageReloadBeforeLayout(true, false);
}

int UtcDaliImageVisualSynchronousSizingReloadWithParentSize(void)
{
  return TestImageReloadBeforeLayout(false, true);
}

int UtcDaliImageVisualSynchronousSizingReloadPreservesOtherSizes(void)
{
  ToolkitTestApplication application;
  Property::Map          imageMap;
  imageMap.Add(Visual::Property::TYPE, Visual::IMAGE)
    .Add(ImageVisual::Property::URL, TEST_IMAGE_FILE_NAME)
    .Add(DevelImageVisual::Property::SYNCHRONOUS_SIZING, true)
    .Add(ImageVisual::Property::RELEASE_POLICY, ImageVisual::ReleasePolicy::NEVER);

  auto otherView = ImageView::New();
  otherView.SetProperty(Actor::Property::SIZE, Vector2(100, 100));
  otherView.SetProperty(ImageView::Property::IMAGE, imageMap);
  application.GetScene().Add(otherView);
  DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1));
  application.SendNotification();
  application.Render();
  const auto otherTexture = otherView.GetRendererAt(0).GetTextures().GetTexture(0);

  auto view = ImageView::New();
  view.SetProperty(Actor::Property::SIZE, Vector2(64, 84));
  view.SetProperty(ImageView::Property::IMAGE, imageMap);
  application.GetScene().Add(view);
  DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1));
  application.SendNotification();
  application.Render();
  const auto previousTexture = view.GetRendererAt(0).GetTextures().GetTexture(0);

  view.SetProperty(Actor::Property::SIZE, Vector2::ZERO);
  view.SetProperty(ImageView::Property::IMAGE, imageMap);
  DevelControl::DoAction(view, ImageView::Property::IMAGE, DevelImageVisual::Action::RELOAD, Property::Map());
  DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1));
  view.SetProperty(Actor::Property::SIZE, Vector2(64, 84));
  application.SendNotification();
  application.Render();
  DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1));
  application.SendNotification();
  application.Render();
  DALI_TEST_CHECK(view.GetRendererAt(0).GetTextures().GetTexture(0) != previousTexture);
  DALI_TEST_CHECK(otherView.GetRendererAt(0).GetTextures().GetTexture(0) == otherTexture);

  // The one-shot forced load must not change subsequent ordinary resize caching.
  view.SetProperty(Actor::Property::SIZE, Vector2(100, 100));
  application.SendNotification();
  application.Render();
  DALI_TEST_CHECK(view.GetRendererAt(0).GetTextures().GetTexture(0) == otherTexture);
  END_TEST;
}

int UtcDaliImageVisualImmediateAsyncSizing(void)
{
  ToolkitTestApplication application;
  auto                   view = ImageView::New();
  view.SetProperty(Actor::Property::SIZE, Vector2(64, 64));
  Property::Map imageMap;
  imageMap.Add(Visual::Property::TYPE, Visual::IMAGE)
    .Add(ImageVisual::Property::URL, TEST_IMAGE_FILE_NAME)
    .Add(ImageVisual::Property::LOAD_POLICY, ImageVisual::LoadPolicy::IMMEDIATE)
    .Add(DevelImageVisual::Property::SYNCHRONOUS_SIZING, true);
  view.SetProperty(ImageView::Property::IMAGE, imageMap);
  application.GetScene().Add(view);
  DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1));
  // IMMEDIATE starts before scene attachment; preserve its actual request size.
  DALI_TEST_EQUALS(view.GetRendererAt(0).GetTextures().GetTexture(0).GetWidth(), 128u, TEST_LOCATION);
  application.SendNotification();
  application.Render();
  DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1));
  const auto texture = view.GetRendererAt(0).GetTextures().GetTexture(0);
  DALI_TEST_EQUALS(texture.GetWidth(), 64u, TEST_LOCATION);
  DALI_TEST_EQUALS(texture.GetHeight(), 64u, TEST_LOCATION);
  END_TEST;
}
