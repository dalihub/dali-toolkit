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

#include <iostream>

#include <stdlib.h>

#include <dali-toolkit-test-suite-utils.h>
#include <toolkit-environment-variable.h>
#include <toolkit-event-thread-callback.h>
#include <toolkit-timer.h>
#include <filesystem>

#include <dali-toolkit/internal/image-loader/remote-decode-task.h>
#include <dali-toolkit/internal/texture-manager/texture-async-loading-helper.h>
#include <dali-toolkit/internal/texture-manager/texture-manager-impl.h>
#include <dali-toolkit/internal/texture-manager/texture-upload-observer.h>
#include <dali-toolkit/internal/visuals/visual-factory-impl.h> ///< For VisualFactory's member TextureManager.
#include <dali-toolkit/public-api/image-loader/image-url-utils.h>
#include <dali-toolkit/public-api/image-loader/image-url.h>

#include <dali/integration-api/string-utils.h>
#include <dali/integration-api/texture-integ.h>
#include <dali/public-api/images/pixel-buffer.h>

#include <test-encoded-image-buffer.h>

#if defined(ELDBUS_ENABLED)
#include <automated-tests/src/dali-toolkit-internal/dali-toolkit-test-utils/dbus-wrapper.h>
#endif

using Dali::Integration::ToStdString;

using namespace Dali::Toolkit::Internal;

void utc_dali_toolkit_texture_manager_startup(void)
{
  setenv("LOG_TEXTURE_MANAGER", "3", 1);
  test_return_value = TET_UNDEF;
#if defined(ELDBUS_ENABLED)
  DBusWrapper::Install(std::unique_ptr<DBusWrapper>(new TestDBusWrapper));
#endif
}

void utc_dali_toolkit_texture_manager_cleanup(void)
{
  test_return_value = TET_PASS;
#if defined(ELDBUS_ENABLED)
  DBusWrapper::Install({}); // Clean up TestDBusWrapper
#endif
}

namespace
{
const char* TEST_IMAGE_FILE_NAME   = TEST_RESOURCE_DIR "/gallery-small-1.jpg";
const char* TEST_IMAGE_2_FILE_NAME = TEST_RESOURCE_DIR "/icon-delete.png";
const char* TEST_IMAGE_3_FILE_NAME = TEST_RESOURCE_DIR "/icon-edit.png";
const char* TEST_IMAGE_4_FILE_NAME = TEST_RESOURCE_DIR "/application-icon-20.png";
const char* TEST_MASK_FILE_NAME    = TEST_RESOURCE_DIR "/mask.png";

const char* TEST_COMPRESSED_ALPHA_IMAGE_FILE_NAME = TEST_RESOURCE_DIR "/RGBA_ASTC_4x4.ktx";

const char* TEST_SVG_FILE_NAME                   = TEST_RESOURCE_DIR "/svg1.svg";
const char* TEST_ANIMATED_VECTOR_IMAGE_FILE_NAME = TEST_RESOURCE_DIR "/insta_camera.json";

class TestObserver : public Dali::Toolkit::TextureUploadObserver
{
public:
  enum class CompleteType
  {
    NOT_COMPLETED = 0,
    UPLOAD_COMPLETE,
    LOAD_COMPLETE
  };

public:
  TestObserver()
  : mCompleteType(CompleteType::NOT_COMPLETED),
    mLoaded(false),
    mObserverCalled(false),
    mTextureSet()
  {
  }

  virtual void LoadComplete(bool loadSuccess, TextureInformation textureInformation) override
  {
    if(textureInformation.returnType == TextureUploadObserver::ReturnType::TEXTURE)
    {
      mCompleteType = CompleteType::UPLOAD_COMPLETE;
    }
    else
    {
      mCompleteType = CompleteType::LOAD_COMPLETE;
    }
    mLoaded         = loadSuccess;
    mObserverCalled = true;
    mTextureSet     = textureInformation.textureSet;
  }

  CompleteType mCompleteType;
  bool         mLoaded;
  bool         mObserverCalled;
  TextureSet   mTextureSet;
};

class TestObserverRemoveAndGenerateUrl : public TestObserver
{
public:
  TestObserverRemoveAndGenerateUrl(TextureManager* textureManagerPtr)
  : TestObserver(),
    mTextureManagerPtr(textureManagerPtr)
  {
  }

  virtual void LoadComplete(bool loadSuccess, TextureInformation textureInformation) override
  {
    if(textureInformation.returnType == TextureUploadObserver::ReturnType::TEXTURE)
    {
      mCompleteType = CompleteType::UPLOAD_COMPLETE;
    }
    else
    {
      mCompleteType = CompleteType::LOAD_COMPLETE;
    }
    mLoaded         = loadSuccess;
    mObserverCalled = true;
    mTextureSet     = textureInformation.textureSet;

    // Remove during LoadComplete
    mTextureManagerPtr->RequestRemove(textureInformation.textureId, nullptr);

    // ...And generate string which using texture id.
    mGeneratedExternalUrl = mTextureManagerPtr->AddExternalTexture(mTextureSet);
  }

public:
  std::string mGeneratedExternalUrl;

protected:
  TextureManager* mTextureManagerPtr; // Keep the pointer of texture manager.
};

class TestObserverWithCustomFunction : public TestObserver
{
public:
  TestObserverWithCustomFunction()
  : TestObserver(),
    mSignals{},
    mData{nullptr},
    mKeepSignal{false}
  {
  }

  virtual void LoadComplete(bool loadSuccess, TextureInformation textureInformation) override
  {
    if(textureInformation.returnType == TextureUploadObserver::ReturnType::TEXTURE)
    {
      mCompleteType = CompleteType::UPLOAD_COMPLETE;
    }
    else
    {
      mCompleteType = CompleteType::LOAD_COMPLETE;
    }
    mLoaded         = loadSuccess;
    mObserverCalled = true;
    mTextureSet     = textureInformation.textureSet;

    // Execute signals.
    for(size_t i = 0; i < mSignals.size(); i++)
    {
      mSignals[i](mData);
    }

    // Clear signals.
    if(!mKeepSignal)
    {
      mSignals.clear();
    }
  }

  void ConnectFunction(std::function<void(void*)> signal)
  {
    mSignals.push_back(signal);
  }

public:
  std::vector<std::function<void(void*)>> mSignals;
  void*                                   mData;
  bool                                    mKeepSignal;
};

} // namespace

int UtcTextureManagerReloadPendingObserverDuringNotify(void)
{
  ToolkitTestApplication             application;
  TextureManager                     textureManager;
  TestObserverWithCustomFunction     observers[3];
  TextureManager::TextureId          textureIds[3];
  TextureManager::MaskingDataPointer maskInfo;
  auto                               preMultiply = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;
  bool                               loading     = false;
  unsigned int                       counts[3]   = {0u, 0u, 0u};
  Texture                            firstTextures[3];
  Texture                            reloadedTexture;
  std::string                        order;

  for(unsigned int index = 0u; index < 3u; ++index)
  {
    textureIds[index]            = TextureManager::INVALID_TEXTURE_ID;
    observers[index].mKeepSignal = true;
    observers[index].ConnectFunction([&, index](void*)
    {
      ++counts[index];
      order += static_cast<char>('A' + index);
      if(index != 1u)
      {
        firstTextures[index] = observers[index].mTextureSet.GetTexture(0u);
      }
      else
      {
        reloadedTexture = observers[index].mTextureSet.GetTexture(0u);
      }
      if(index == 0u && counts[index] == 1u)
      {
        order += '[';
        textureManager.LoadTexture(VisualUrl(TEST_IMAGE_FILE_NAME), ImageDimensions(), SamplingMode::BOX_THEN_LINEAR, maskInfo, false, textureIds[1], loading, &observers[1], true, TextureManager::ReloadPolicy::FORCED, preMultiply);
        // Repeated reloads must not queue duplicate completion callbacks.
        textureManager.LoadTexture(VisualUrl(TEST_IMAGE_FILE_NAME), ImageDimensions(), SamplingMode::BOX_THEN_LINEAR, maskInfo, false, textureIds[1], loading, &observers[1], true, TextureManager::ReloadPolicy::FORCED, preMultiply);
        order += ']';
      }
    });
    textureManager.LoadTexture(VisualUrl(TEST_IMAGE_FILE_NAME), ImageDimensions(), SamplingMode::BOX_THEN_LINEAR, maskInfo, false, textureIds[index], loading, &observers[index], true, TextureManager::ReloadPolicy::CACHED, preMultiply);
  }
  DALI_TEST_EQUALS(textureIds[0], textureIds[1], TEST_LOCATION);
  DALI_TEST_EQUALS(textureIds[0], textureIds[2], TEST_LOCATION);
  DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1));
  tet_printf("Original LoadComplete: %s (%u/%u/%u)\n", order.c_str(), counts[0], counts[1], counts[2]);
  DALI_TEST_EQUALS(order, std::string("A[]C"), TEST_LOCATION);
  for(unsigned int index = 0u; index < 3u; index += 2u)
  {
    DALI_TEST_CHECK(observers[index].mLoaded);
    DALI_TEST_CHECK(firstTextures[index]);
    DALI_TEST_EQUALS(firstTextures[index], firstTextures[0], TEST_LOCATION);
  }
  DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1));
  tet_printf("Reload LoadComplete: %s (%u/%u/%u)\n", order.c_str(), counts[0], counts[1], counts[2]);
  DALI_TEST_EQUALS(order, std::string("A[]CB"), TEST_LOCATION);
  DALI_TEST_EQUALS(counts[0], 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(counts[1], 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(counts[2], 1u, TEST_LOCATION);
  DALI_TEST_CHECK(reloadedTexture);
  DALI_TEST_CHECK(reloadedTexture != firstTextures[0]);
  END_TEST;
}

int UtcTextureManagerQueuedObserverCancellation(void)
{
  ToolkitTestApplication         application;
  TextureManager                 textureManager;
  TestObserver                   cachedObserver;
  TestObserverWithCustomFunction sourceObserver;
  TestObserverWithCustomFunction firstQueuedObserver;
  TestObserver                   removedObserver;
  TestObserver                   loadingObservers[2];
  auto                           destroyedObserver = std::make_unique<TestObserver>();
  auto                           preMultiply       = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;
  TextureManager::TextureId      cachedId          = textureManager.RequestLoad(VisualUrl(TEST_IMAGE_FILE_NAME), ImageDimensions(), SamplingMode::BOX_THEN_LINEAR, &cachedObserver, true, TextureManager::ReloadPolicy::CACHED, preMultiply);
  DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1));
  DALI_TEST_CHECK(cachedObserver.mLoaded);

  firstQueuedObserver.ConnectFunction([&](void*)
  {
    // These entries are later in the same vector currently being processed.
    // Neither cancellation may erase elements or invalidate that iteration.
    destroyedObserver.reset();
    textureManager.RequestRemove(cachedId, &removedObserver);
  });
  sourceObserver.ConnectFunction([&](void*)
  {
    textureManager.RequestLoad(VisualUrl(TEST_IMAGE_FILE_NAME), ImageDimensions(), SamplingMode::BOX_THEN_LINEAR, &firstQueuedObserver, true, TextureManager::ReloadPolicy::CACHED, preMultiply);
    textureManager.RequestLoad(VisualUrl(TEST_IMAGE_FILE_NAME), ImageDimensions(), SamplingMode::BOX_THEN_LINEAR, destroyedObserver.get(), true, TextureManager::ReloadPolicy::CACHED, preMultiply);
    textureManager.RequestLoad(VisualUrl(TEST_IMAGE_FILE_NAME), ImageDimensions(), SamplingMode::BOX_THEN_LINEAR, &removedObserver, true, TextureManager::ReloadPolicy::CACHED, preMultiply);
    // A different texture gets its own vector, with observers kept in order.
    for(auto& observer : loadingObservers)
    {
      textureManager.RequestLoad(VisualUrl(TEST_IMAGE_3_FILE_NAME), ImageDimensions(), SamplingMode::BOX_THEN_LINEAR, &observer, true, TextureManager::ReloadPolicy::CACHED, preMultiply);
    }
  });
  textureManager.RequestLoad(VisualUrl(TEST_IMAGE_2_FILE_NAME), ImageDimensions(), SamplingMode::BOX_THEN_LINEAR, &sourceObserver, true, TextureManager::ReloadPolicy::CACHED, preMultiply);
  DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1));
  DALI_TEST_CHECK(sourceObserver.mLoaded);
  DALI_TEST_CHECK(firstQueuedObserver.mLoaded);
  DALI_TEST_CHECK(!destroyedObserver);
  DALI_TEST_CHECK(!removedObserver.mObserverCalled);
  DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1));
  DALI_TEST_CHECK(loadingObservers[0].mLoaded);
  DALI_TEST_CHECK(loadingObservers[1].mLoaded);
  DALI_TEST_EQUALS(loadingObservers[0].mTextureSet.GetTexture(0u), loadingObservers[1].mTextureSet.GetTexture(0u), TEST_LOCATION);
  DALI_TEST_CHECK(!removedObserver.mObserverCalled);
  END_TEST;
}

int UtcTextureManagerRequestLoad(void)
{
  ToolkitTestApplication application;

  TextureManager textureManager; // Create new texture manager

  TestObserver              observer;
  std::string               filename("image.png");
  auto                      preMultiply = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;
  TextureManager::TextureId textureId   = textureManager.RequestLoad(
    filename,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    &observer,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  VisualUrl url = textureManager.GetVisualUrl(textureId);

  DALI_TEST_EQUALS(url.GetUrl().compare(filename), 0, TEST_LOCATION);

  END_TEST;
}

int UtcTextureManagerRemoteAsyncDownloadLoad(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcTextureManagerRemoteAsyncDownloadLoad");

  Dali::EnvironmentVariable::SetTestEnvironmentVariable("DALI_FILE_DOWNLOAD_PLUGIN_NAME", ADDON_LIBS_PATH "/libdali3-file-download-plugin-test.so");
  setenv("DALI_TEST_REMOTE_FILE_DOWNLOAD_PATH", TEST_IMAGE_FILE_NAME, 1);

  TextureManager textureManager;

  TestObserver              observer;
  auto                      preMultiply = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;
  TextureManager::TextureId textureId   = textureManager.RequestLoad(
    VisualUrl("https://dali.test/remote-image.jpg"),
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    &observer,
    true,
    TextureManager::ReloadPolicy::FORCED,
    preMultiply);

  DALI_TEST_CHECK(textureId != TextureManager::INVALID_TEXTURE_ID);
  DALI_TEST_EQUALS(observer.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer.mObserverCalled, false, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(observer.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer.mCompleteType, TestObserver::CompleteType::UPLOAD_COMPLETE, TEST_LOCATION);

  END_TEST;
}

int UtcTextureManagerRemoteAsyncDownloadFailure(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcTextureManagerRemoteAsyncDownloadFailure");

  Dali::EnvironmentVariable::SetTestEnvironmentVariable("DALI_FILE_DOWNLOAD_PLUGIN_NAME", ADDON_LIBS_PATH "/libdali3-file-download-plugin-test.so");
  unsetenv("DALI_TEST_REMOTE_FILE_DOWNLOAD_PATH");

  TextureManager textureManager;

  TestObserver              observer;
  auto                      preMultiply = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;
  TextureManager::TextureId textureId   = textureManager.RequestLoad(
    VisualUrl("https://dali.test/missing-remote-image.jpg"),
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    &observer,
    true,
    TextureManager::ReloadPolicy::FORCED,
    preMultiply);

  DALI_TEST_CHECK(textureId != TextureManager::INVALID_TEXTURE_ID);
  DALI_TEST_EQUALS(observer.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer.mObserverCalled, false, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(observer.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer.mCompleteType, TestObserver::CompleteType::UPLOAD_COMPLETE, TEST_LOCATION);

  END_TEST;
}

int UtcTextureManagerRemoteDecodeTaskPremultiply(void)
{
  tet_infoline("UtcTextureManagerRemoteDecodeTaskPremultiply");

  RemoteDecodeTaskPtr remoteDecodeTask = RemoteDecodeTask::New(
    1,
    TEST_IMAGE_4_FILE_NAME,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    true,
    Dali::Toolkit::DevelAsyncImageLoader::PreMultiplyOnLoad::ON,
    false,
    nullptr);

  remoteDecodeTask->Process();

  DALI_TEST_CHECK(!remoteDecodeTask->pixelBuffers.empty());

  END_TEST;
}

int UtcTextureManagerGenerateHash(void)
{
  ToolkitTestApplication application;

  TextureManager textureManager; // Create new texture manager

  TestObserver              observer;
  std::string               filename("image.png");
  auto                      preMultiply = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;
  TextureManager::TextureId textureId   = textureManager.RequestLoad(
    filename,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    &observer,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  VisualUrl url = textureManager.GetVisualUrl(textureId);

  DALI_TEST_EQUALS(url.GetUrl().compare(filename), 0, TEST_LOCATION);

  END_TEST;
}

int UtcTextureManagerEncodedImageBuffer(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcTextureManagerEncodedImageBuffer");

  auto  visualFactory  = Toolkit::VisualFactory::Get();
  auto& textureManager = GetImplementation(visualFactory).GetTextureManager(); // Use VisualFactory's texture manager

  // Get encoded raw-buffer image and generate url
  EncodedImageBuffer buffer1 = ConvertFileToEncodedImageBuffer(TEST_IMAGE_FILE_NAME);
  EncodedImageBuffer buffer2 = ConvertFileToEncodedImageBuffer(TEST_IMAGE_FILE_NAME);

  std::string url1 = textureManager.AddEncodedImageBuffer(buffer1);
  std::string url2 = textureManager.AddEncodedImageBuffer(buffer1);
  std::string url3 = VisualUrl::CreateBufferUrl("", ""); ///< Impossible Buffer URL. for coverage

  // Check if same EncodedImageBuffer get same url
  DALI_TEST_CHECK(url1 == url2);
  // Reduce reference count
  textureManager.RemoveEncodedImageBuffer(url1);
  // Check whethere url1 still valid
  DALI_TEST_CHECK(textureManager.GetEncodedImageBuffer(url1));

  url2 = textureManager.AddEncodedImageBuffer(buffer2);
  // Check if difference EncodedImageBuffer get difference url
  DALI_TEST_CHECK(url1 != url2);

  auto preMultiply = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;

  TestObserver observer1;
  textureManager.RequestLoad(
    url1,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    &observer1,
    true, ///< orientationCorrection
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  DALI_TEST_EQUALS(observer1.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mObserverCalled, false, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(observer1.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mCompleteType, TestObserver::CompleteType::UPLOAD_COMPLETE, TEST_LOCATION);

  TestObserver observer2;
  // Syncload
  PixelBuffer pixelBuffer = textureManager.LoadPixelBuffer(
    url2,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    true, ///< synchronousLoading
    &observer2,
    true, ///< orientationCorrection
    preMultiply);

  DALI_TEST_CHECK(pixelBuffer);
  DALI_TEST_EQUALS(observer2.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mObserverCalled, false, TEST_LOCATION);

  // Asyncload
  pixelBuffer = textureManager.LoadPixelBuffer(
    url2,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    false, ///< synchronousLoading
    &observer2,
    true, ///< orientationCorrection
    preMultiply);

  DALI_TEST_EQUALS(observer2.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mObserverCalled, false, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(observer2.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mCompleteType, TestObserver::CompleteType::LOAD_COMPLETE, TEST_LOCATION);

  textureManager.RemoveEncodedImageBuffer(url1);
  textureManager.RemoveEncodedImageBuffer(url2);

  // Now url1 and url2 is invalid type. mLoaded will return false

  TestObserver observer3;
  textureManager.RequestLoad(
    url1,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    &observer3,
    true, ///< orientationCorrection
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  // Load will be success because url1 is cached
  DALI_TEST_EQUALS(observer3.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer3.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer3.mCompleteType, TestObserver::CompleteType::UPLOAD_COMPLETE, TEST_LOCATION);

  TestObserver observer4;
  textureManager.RequestLoad(
    url2,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    &observer4,
    true, ///< orientationCorrection
    TextureManager::ReloadPolicy::FORCED,
    preMultiply);

  DALI_TEST_EQUALS(observer4.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer4.mObserverCalled, false, TEST_LOCATION);
  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  // Load will be failed becuase reloadpolicy is forced
  DALI_TEST_EQUALS(observer4.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer4.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer4.mCompleteType, TestObserver::CompleteType::UPLOAD_COMPLETE, TEST_LOCATION);

  TestObserver observer5;
  pixelBuffer = textureManager.LoadPixelBuffer(
    url2,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    true, ///< synchronousLoading
    &observer5,
    true, ///< orientationCorrection
    preMultiply);

  // Load will be faild because synchronousLoading doesn't use cached texture
  DALI_TEST_CHECK(!pixelBuffer);
  DALI_TEST_EQUALS(observer5.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer5.mObserverCalled, false, TEST_LOCATION);

  TestObserver observer6;
  pixelBuffer = textureManager.LoadPixelBuffer(
    url3,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    false, ///< synchronousLoading
    &observer6,
    true, ///< orientationCorrection
    preMultiply);

  DALI_TEST_EQUALS(observer6.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer6.mObserverCalled, false, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  // Load will be failed because url3 is invalid URL
  DALI_TEST_EQUALS(observer6.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer6.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer6.mCompleteType, TestObserver::CompleteType::LOAD_COMPLETE, TEST_LOCATION);

  END_TEST;
}

int UtcTextureManagerEncodedImageBufferWithImageType(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcTextureManagerEncodedImageBufferWithImageType");

  auto  visualFactory  = Toolkit::VisualFactory::Get();
  auto& textureManager = GetImplementation(visualFactory).GetTextureManager(); // Use VisualFactory's texture manager

  // Get encoded raw-buffer image and generate url
  EncodedImageBuffer buffer1 = ConvertFileToEncodedImageBuffer(TEST_SVG_FILE_NAME);
  EncodedImageBuffer buffer2 = ConvertFileToEncodedImageBuffer(TEST_ANIMATED_VECTOR_IMAGE_FILE_NAME);

  std::string url1 = textureManager.AddEncodedImageBuffer(buffer1);
  std::string url2 = textureManager.AddEncodedImageBuffer(buffer1);

  // Check if same EncodedImageBuffer get same url
  DALI_TEST_CHECK(url1 == url2);
  // Reduce reference count
  textureManager.RemoveEncodedImageBuffer(url1);
  // Check whethere url1 still valid
  DALI_TEST_CHECK(textureManager.GetEncodedImageBuffer(url1));

  url2 = textureManager.AddEncodedImageBuffer(buffer2);
  // Check if difference EncodedImageBuffer get difference url
  DALI_TEST_CHECK(url1 != url2);

  buffer1.SetImageType(EncodedImageBuffer::ImageType::SVG);
  buffer2.SetImageType(EncodedImageBuffer::ImageType::LOTTIE);

  std::string url1AfterType = textureManager.AddEncodedImageBuffer(buffer1);
  std::string url2AfterType = textureManager.AddEncodedImageBuffer(buffer2);

  // Check if EncodedImageBuffer with imagetype get difference url.
  DALI_TEST_CHECK(url1 != url1AfterType);
  DALI_TEST_CHECK(url2 != url2AfterType);
  DALI_TEST_CHECK(url1AfterType != url2AfterType);

  int  bufferId      = std::atoi(VisualUrl::GetLocationWithoutExtension(url1AfterType).c_str());
  auto urlFromBuffer = textureManager.GetVisualUrl(bufferId);

  // Check url from buffer id is equal with what we know.
  DALI_TEST_CHECK(url1AfterType == urlFromBuffer.GetUrl());

  // Reduce reference count
  textureManager.RemoveEncodedImageBuffer(url1AfterType);
  // Check whethere url1 still valid
  DALI_TEST_CHECK(textureManager.GetEncodedImageBuffer(url1AfterType));

  // Reduce reference count
  textureManager.RemoveEncodedImageBuffer(url1AfterType);
  // Check whethere url1 is invalid
  DALI_TEST_CHECK(!textureManager.GetEncodedImageBuffer(url1AfterType));

  // Reduce reference count
  textureManager.RemoveEncodedImageBuffer(url2);
  // Check whethere url2 is still valid
  DALI_TEST_CHECK(textureManager.GetEncodedImageBuffer(url2));

  // Reduce reference count
  textureManager.RemoveEncodedImageBuffer(url2);
  // Check whethere url2 is invalid
  DALI_TEST_CHECK(!textureManager.GetEncodedImageBuffer(url2));

  END_TEST;
}

int UtcTextureManagerEncodedImageBufferUrlExtension(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcTextureManagerEncodedImageBufferUrlExtension");

  auto  visualFactory  = Toolkit::VisualFactory::Get();
  auto& textureManager = GetImplementation(visualFactory).GetTextureManager(); // Use VisualFactory's texture manager

  // The generated buffer url carries the extension matching the buffer's ImageType,
  // so that the loader picks the decoder from the url.
  EncodedImageBuffer regularBuffer = ConvertFileToEncodedImageBuffer(TEST_IMAGE_FILE_NAME);
  EncodedImageBuffer svgBuffer     = ConvertFileToEncodedImageBuffer(TEST_SVG_FILE_NAME);
  EncodedImageBuffer lottieBuffer  = ConvertFileToEncodedImageBuffer(TEST_ANIMATED_VECTOR_IMAGE_FILE_NAME);

  svgBuffer.SetImageType(EncodedImageBuffer::ImageType::SVG);
  lottieBuffer.SetImageType(EncodedImageBuffer::ImageType::LOTTIE);

  std::string regularUrl = textureManager.AddEncodedImageBuffer(regularBuffer);
  std::string svgUrl     = textureManager.AddEncodedImageBuffer(svgBuffer);
  std::string lottieUrl  = textureManager.AddEncodedImageBuffer(lottieBuffer);

  auto endsWith = [](const std::string& url, const std::string& extension)
  {
    return url.size() >= extension.size() && url.compare(url.size() - extension.size(), extension.size(), extension) == 0;
  };

  DALI_TEST_CHECK(endsWith(svgUrl, ".svg"));
  DALI_TEST_CHECK(endsWith(lottieUrl, ".json"));

  // REGULAR_IMAGE, the default, appends no extension.
  DALI_TEST_CHECK(regularUrl.find('.') == std::string::npos);

  // GetVisualUrl by buffer id regenerates the same extension.
  int bufferId = std::atoi(VisualUrl::GetLocationWithoutExtension(svgUrl).c_str());
  DALI_TEST_CHECK(endsWith(textureManager.GetVisualUrl(bufferId).GetUrl(), ".svg"));

  textureManager.RemoveEncodedImageBuffer(regularUrl);
  textureManager.RemoveEncodedImageBuffer(svgUrl);
  textureManager.RemoveEncodedImageBuffer(lottieUrl);

  END_TEST;
}

int UtcTextureManagerExternalTexture(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcTextureManagerExternalTexture check TextureManager using external texture as image, or masking, or both works well");

  auto  visualFactory  = Toolkit::VisualFactory::Get();
  auto& textureManager = GetImplementation(visualFactory).GetTextureManager(); // Use VisualFactory's texture manager

  uint32_t width(64);
  uint32_t height(64);
  uint32_t bufferSize = width * height * Pixel::GetBytesPerPixel(Pixel::RGBA8888);

  uint8_t*  buffer    = reinterpret_cast<uint8_t*>(malloc(bufferSize));
  PixelData pixelData = PixelData::New(buffer, bufferSize, width, height, Pixel::RGBA8888, PixelData::FREE);

  DALI_TEST_CHECK(pixelData);

  Dali::Toolkit::ImageUrl imageUrl          = Dali::Toolkit::ImageUrlUtils::GenerateUrl(pixelData, true);
  String                  externalImageUrl  = imageUrl.GetUrl();
  Dali::Toolkit::ImageUrl imageUrl2         = Dali::Toolkit::ImageUrlUtils::GenerateUrl(pixelData, false);
  String                  externalImageUrl2 = imageUrl2.GetUrl();

  for(int testCase = 0; testCase < 6; testCase++)
  {
    // Test case config
    // Note tat we don't need to test (!testExternalTexture && !testExternalMask) case.
    const bool testSyncLoad        = ((testCase & 0x01) == 0);
    const bool testExternalTexture = ((testCase & 0x02) == 0);
    const bool testExternalMask    = ((testCase & 0x04) == 0);

    tet_printf("Testcase, syncload : %d, externalTexture : %d, externalMask : %d\n", testSyncLoad, testExternalTexture, testExternalMask);

    // texture loaded only if it is syncload, or both of textures are external.
    const bool expectTextureLoadedResult = testSyncLoad || (testExternalTexture && testExternalMask);
    const bool expectObserverNotified    = !testSyncLoad && (testExternalTexture && testExternalMask);

    auto textureId1(TextureManager::INVALID_TEXTURE_ID);
    auto textureId2(TextureManager::INVALID_TEXTURE_ID);

    TestObserver observer1;
    TestObserver observer2;

    String                             maskname(testExternalMask ? externalImageUrl2 : TEST_MASK_FILE_NAME);
    TextureManager::MaskingDataPointer maskInfo = nullptr;
    maskInfo.reset(new TextureManager::MaskingData());
    maskInfo->mAlphaMaskUrl       = ToStdString(maskname);
    maskInfo->mAlphaMaskId        = TextureManager::INVALID_TEXTURE_ID;
    maskInfo->mCropToMask         = true;
    maskInfo->mContentScaleFactor = 1.0f;
    maskInfo->mPreappliedMasking  = false;

    bool synchronousLoading(testSyncLoad);
    bool loadingStatus(false);
    auto preMultiply = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;

    String url(testExternalTexture ? externalImageUrl : TEST_IMAGE_FILE_NAME);

    TextureSet texture1 = textureManager.LoadTexture(
      ToStdString(url),
      ImageDimensions(),
      SamplingMode::BOX_THEN_LINEAR,
      maskInfo,
      synchronousLoading,
      textureId1,
      loadingStatus,
      &observer1,
      true,
      TextureManager::ReloadPolicy::CACHED,
      preMultiply);

    DALI_TEST_EQUALS(!!texture1, expectTextureLoadedResult, TEST_LOCATION);

    TextureSet texture2 = textureManager.LoadTexture(
      ToStdString(url),
      ImageDimensions(),
      SamplingMode::BOX_THEN_LINEAR,
      maskInfo,
      synchronousLoading,
      textureId2,
      loadingStatus,
      &observer2,
      true,
      TextureManager::ReloadPolicy::CACHED,
      preMultiply);

    DALI_TEST_EQUALS(!!texture2, expectTextureLoadedResult, TEST_LOCATION);

    DALI_TEST_EQUALS(observer1.mLoaded, expectObserverNotified, TEST_LOCATION);
    DALI_TEST_EQUALS(observer1.mObserverCalled, expectObserverNotified, TEST_LOCATION);
    DALI_TEST_EQUALS(observer2.mLoaded, expectObserverNotified, TEST_LOCATION);
    DALI_TEST_EQUALS(observer2.mObserverCalled, expectObserverNotified, TEST_LOCATION);

    DALI_TEST_EQUALS(textureId1 == textureId2, true, TEST_LOCATION);

    application.SendNotification();
    application.Render();

    if(!expectTextureLoadedResult)
    {
      DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);
    }

    if(!testSyncLoad)
    {
      DALI_TEST_EQUALS(observer1.mLoaded, true, TEST_LOCATION);
      DALI_TEST_EQUALS(observer1.mObserverCalled, true, TEST_LOCATION);
      DALI_TEST_EQUALS(observer1.mCompleteType, TestObserver::CompleteType::UPLOAD_COMPLETE, TEST_LOCATION);

      DALI_TEST_EQUALS(observer2.mLoaded, true, TEST_LOCATION);
      DALI_TEST_EQUALS(observer2.mObserverCalled, true, TEST_LOCATION);
      DALI_TEST_EQUALS(observer2.mCompleteType, TestObserver::CompleteType::UPLOAD_COMPLETE, TEST_LOCATION);
    }

    application.SendNotification();
    application.Render();

    texture1 = textureManager.LoadTexture(
      ToStdString(url),
      ImageDimensions(),
      SamplingMode::BOX_THEN_LINEAR,
      maskInfo,
      synchronousLoading,
      textureId1,
      loadingStatus,
      &observer1,
      true,
      TextureManager::ReloadPolicy::CACHED,
      preMultiply);

    DALI_TEST_CHECK(texture1); // texture is loaded.

    texture2 = textureManager.LoadTexture(
      ToStdString(url),
      ImageDimensions(),
      SamplingMode::BOX_THEN_LINEAR,
      maskInfo,
      synchronousLoading,
      textureId2,
      loadingStatus,
      &observer2,
      true,
      TextureManager::ReloadPolicy::CACHED,
      preMultiply);

    DALI_TEST_CHECK(texture2); // texture is loaded.

    application.SendNotification();
    application.Render();

    DALI_TEST_EQUALS(textureId1 == textureId2, true, TEST_LOCATION);
    DALI_TEST_EQUALS(texture1 != texture2, true, TEST_LOCATION);

    // Ensure to remove cache.
    textureManager.RequestRemove(textureId1, nullptr);
    textureManager.RequestRemove(textureId1, nullptr);
    textureManager.RequestRemove(textureId1, nullptr);
    textureManager.RequestRemove(textureId1, nullptr);

    application.SendNotification();
    application.Render();
    application.SendNotification();
    application.Render();
  }

  END_TEST;
}

int UtcTextureManagerRemoveExternalTextureAndLoadAgain(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcTextureManagerRemoveExternalTextureAndLoadAgain check TextureManager RequestRemove and RemoveExternalTexture lifecycle works well");

  auto  visualFactory  = Toolkit::VisualFactory::Get();
  auto& textureManager = GetImplementation(visualFactory).GetTextureManager(); // Use VisualFactory's texture manager

  TestObserver observer1;
  TestObserver observer2;

  auto                               textureId1(TextureManager::INVALID_TEXTURE_ID);
  auto                               textureId2(TextureManager::INVALID_TEXTURE_ID);
  TextureManager::MaskingDataPointer maskInfo = nullptr;

  bool synchronousLoading(false);
  bool loadingStatus(false);
  auto preMultiply = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;

  uint32_t width(64);
  uint32_t height(64);
  uint32_t bufferSize = width * height * Pixel::GetBytesPerPixel(Pixel::RGBA8888);

  uint8_t*  buffer    = reinterpret_cast<uint8_t*>(malloc(bufferSize));
  PixelData pixelData = PixelData::New(buffer, bufferSize, width, height, Pixel::RGBA8888, PixelData::FREE);

  DALI_TEST_CHECK(pixelData);

  Dali::Toolkit::ImageUrl imageUrl = Dali::Toolkit::ImageUrlUtils::GenerateUrl(pixelData, true);
  String                  url1     = imageUrl.GetUrl();
  String                  url2     = TEST_IMAGE_FILE_NAME;

  // Step 1 : Load request for external url
  TextureSet texture1 = textureManager.LoadTexture(
    ToStdString(url1),
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    maskInfo,
    synchronousLoading,
    textureId1,
    loadingStatus,
    &observer1,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  DALI_TEST_CHECK(textureId1 != TextureManager::INVALID_TEXTURE_ID);

  // Note that ExernalTexture will notify observer.
  DALI_TEST_EQUALS(observer1.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mObserverCalled, true, TEST_LOCATION);

  // Reset flags for observer1.
  observer1.mLoaded         = false;
  observer1.mObserverCalled = false;

  // Step 2 : Request remove for external url
  textureManager.RequestRemove(textureId1, &observer1);

  // Step 3 : Reduce imageUrl reference count.
  imageUrl.Reset();

  // Step 4 : Request new load by normal image.
  TextureSet texture2 = textureManager.LoadTexture(
    ToStdString(url2),
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    maskInfo,
    synchronousLoading,
    textureId2,
    loadingStatus,
    &observer2,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  DALI_TEST_CHECK(textureId2 != TextureManager::INVALID_TEXTURE_ID);

  DALI_TEST_EQUALS(observer1.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mObserverCalled, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mObserverCalled, false, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  DALI_TEST_EQUALS(observer1.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mObserverCalled, false, TEST_LOCATION);

  DALI_TEST_EQUALS(observer2.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mCompleteType, TestObserver::CompleteType::UPLOAD_COMPLETE, TEST_LOCATION);

  END_TEST;
}

int UtcTextureManagerEncodedImageBufferReferenceCount(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcTextureManagerEncodedImageBuffer check reference count works well");

  auto  visualFactory  = Toolkit::VisualFactory::Get();
  auto& textureManager = GetImplementation(visualFactory).GetTextureManager(); // Use VisualFactory's texture manager

  // Get encoded raw-buffer image and generate url
  EncodedImageBuffer buffer1 = ConvertFileToEncodedImageBuffer(TEST_IMAGE_FILE_NAME);
  EncodedImageBuffer buffer2 = ConvertFileToEncodedImageBuffer(TEST_IMAGE_FILE_NAME);

  std::string url1 = textureManager.AddEncodedImageBuffer(buffer1);
  std::string url2 = textureManager.AddEncodedImageBuffer(buffer1);

  // Check if same EncodedImageBuffer get same url
  DALI_TEST_CHECK(url1 == url2);

  // Reduce reference count
  textureManager.RemoveEncodedImageBuffer(url1);
  // Check whethere url1 still valid
  DALI_TEST_CHECK(textureManager.GetEncodedImageBuffer(url1));

  // Reduce reference count
  textureManager.RemoveEncodedImageBuffer(url1);
  // Check whethere url1 is not valid anymore
  DALI_TEST_CHECK(!textureManager.GetEncodedImageBuffer(url1));

  // UseExternalTexture doesn't create new buffer.
  // So, reference count is still zero.
  textureManager.UseExternalResource(url1);
  DALI_TEST_CHECK(!textureManager.GetEncodedImageBuffer(url1));

  url1 = textureManager.AddEncodedImageBuffer(buffer1);

  url2 = textureManager.AddEncodedImageBuffer(buffer2);
  // Check if difference EncodedImageBuffer get difference url
  DALI_TEST_CHECK(url1 != url2);

  auto preMultiply = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;

  // url1 load image by cache
  TestObserver observer1;
  textureManager.RequestLoad(
    url1,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    &observer1,
    true, ///< orientationCorrection
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  DALI_TEST_EQUALS(observer1.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mObserverCalled, false, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(observer1.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mCompleteType, TestObserver::CompleteType::UPLOAD_COMPLETE, TEST_LOCATION);

  // LoadPixelBuffer doen't use cache. url2 will not be cached
  TestObserver observer2;
  PixelBuffer  pixelBuffer = textureManager.LoadPixelBuffer(
    url2,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    false, ///< synchronousLoading
    &observer2,
    true, ///< orientationCorrection
    preMultiply);

  DALI_TEST_EQUALS(observer2.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mObserverCalled, false, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(observer2.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mCompleteType, TestObserver::CompleteType::LOAD_COMPLETE, TEST_LOCATION);

  // Decrease each url's reference count.
  textureManager.RemoveEncodedImageBuffer(url1);
  textureManager.RemoveEncodedImageBuffer(url2);

  // url1 buffer is still have 1 reference count because it is cached.
  // But url2 not valid because it is not cached.
  DALI_TEST_CHECK(textureManager.GetEncodedImageBuffer(url1));
  DALI_TEST_CHECK(!textureManager.GetEncodedImageBuffer(url2));

  // Check url1 buffer have 1 reference count because it is cached.
  textureManager.RemoveEncodedImageBuffer(url1);
  DALI_TEST_CHECK(!textureManager.GetEncodedImageBuffer(url1));

  END_TEST;
}

int UtcTextureManagerCachingForDifferentLoadingType(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcTextureManagerCachingForDifferentLoadingType");

  TextureManager textureManager; // Create new texture manager

  TestObserver observer1;
  std::string  filename(TEST_IMAGE_FILE_NAME);
  auto         preMultiply = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;
  textureManager.RequestLoad(
    filename,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    &observer1,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  DALI_TEST_EQUALS(observer1.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mObserverCalled, false, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(observer1.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mCompleteType, TestObserver::CompleteType::UPLOAD_COMPLETE, TEST_LOCATION);

  TestObserver observer2;
  PixelBuffer  pixelBuffer = textureManager.LoadPixelBuffer(
    filename,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    false,
    &observer2,
    true,
    preMultiply);

  DALI_TEST_EQUALS(observer2.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mObserverCalled, false, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(observer2.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mCompleteType, TestObserver::CompleteType::LOAD_COMPLETE, TEST_LOCATION);

  END_TEST;
}

int UtcTextureManagerUseInvalidMask(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcTextureManagerUseInvalidMask");

  TextureManager textureManager; // Create new texture manager

  TestObserver                       observer;
  std::string                        filename(TEST_IMAGE_FILE_NAME);
  std::string                        maskname("");
  TextureManager::MaskingDataPointer maskInfo = nullptr;
  maskInfo.reset(new TextureManager::MaskingData());
  maskInfo->mAlphaMaskUrl       = maskname;
  maskInfo->mAlphaMaskId        = TextureManager::INVALID_TEXTURE_ID;
  maskInfo->mCropToMask         = true;
  maskInfo->mContentScaleFactor = 1.0f;

  auto textureId(TextureManager::INVALID_TEXTURE_ID);
  bool synchronousLoading(false);
  bool loadingStatus(false);
  auto preMultiply = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;

  textureManager.LoadTexture(
    filename,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    maskInfo,
    synchronousLoading,
    textureId,
    loadingStatus,
    &observer,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  DALI_TEST_EQUALS(observer.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer.mObserverCalled, false, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(observer.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer.mCompleteType, TestObserver::CompleteType::UPLOAD_COMPLETE, TEST_LOCATION);

  END_TEST;
}

int UtcTextureManagerUseInvalidMaskAndMaskLoadedFirst(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcTextureManagerUseInvalidMask when normal image loaded first, and mask image loaded first");
  tet_infoline("Try to check PostLoad works well");

  TextureManager textureManager; // Create new texture manager

  TestObserver                       observer;
  std::string                        filename(TEST_IMAGE_FILE_NAME);
  std::string                        maskname("invalid.png");
  TextureManager::MaskingDataPointer maskInfo = nullptr;
  maskInfo.reset(new TextureManager::MaskingData());
  maskInfo->mAlphaMaskUrl       = maskname;
  maskInfo->mAlphaMaskId        = TextureManager::INVALID_TEXTURE_ID;
  maskInfo->mCropToMask         = true;
  maskInfo->mContentScaleFactor = 1.0f;

  auto textureId(TextureManager::INVALID_TEXTURE_ID);
  bool synchronousLoading(false);
  bool loadingStatus(false);
  auto preMultiply = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;

  textureManager.LoadTexture(
    filename,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    maskInfo,
    synchronousLoading,
    textureId,
    loadingStatus,
    &observer,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  DALI_TEST_EQUALS(observer.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer.mObserverCalled, false, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(2), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(observer.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer.mCompleteType, TestObserver::CompleteType::UPLOAD_COMPLETE, TEST_LOCATION);

  END_TEST;
}

int UtcTextureManagerUseInvalidMaskAndMaskLoadedLater(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcTextureManagerUseInvalidMask when normal image loaded first, and mask image loaded later");
  tet_infoline("Try to check CheckForWaitingTexture called");

  TextureManager textureManager; // Create new texture manager

  TestObserver                       observer;
  std::string                        filename(TEST_IMAGE_FILE_NAME);
  std::string                        maskname("invalid.png");
  TextureManager::MaskingDataPointer maskInfo = nullptr;
  maskInfo.reset(new TextureManager::MaskingData());
  maskInfo->mAlphaMaskUrl       = maskname;
  maskInfo->mAlphaMaskId        = TextureManager::INVALID_TEXTURE_ID;
  maskInfo->mCropToMask         = true;
  maskInfo->mContentScaleFactor = 1.0f;

  auto textureId(TextureManager::INVALID_TEXTURE_ID);
  bool synchronousLoading(false);
  bool loadingStatus(false);
  auto preMultiply = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;

  textureManager.LoadTexture(
    filename,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    maskInfo,
    synchronousLoading,
    textureId,
    loadingStatus,
    &observer,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  DALI_TEST_EQUALS(observer.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer.mObserverCalled, false, TEST_LOCATION);

  // CAPTION : HARD-CODING for coverage.
  {
    Dali::PixelBuffer pixelBuffer = textureManager.LoadPixelBuffer(
      filename,
      ImageDimensions(),
      SamplingMode::BOX_THEN_LINEAR,
      true, ///< synchronousLoading
      nullptr,
      true, ///< orientationCorrection
      preMultiply);

    std::vector<PixelBuffer> pixelBuffers;
    pixelBuffers.push_back(pixelBuffer);
    textureManager.AsyncLoadComplete(textureId, pixelBuffers);
    std::vector<PixelBuffer> maskBuffers;
    textureManager.AsyncLoadComplete(maskInfo->mAlphaMaskId, maskBuffers);
    textureManager.RequestRemove(maskInfo->mAlphaMaskId, nullptr);
    textureManager.RequestRemove(textureId, &observer);
  }

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(observer.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer.mCompleteType, TestObserver::CompleteType::UPLOAD_COMPLETE, TEST_LOCATION);

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(2), true, TEST_LOCATION);

  END_TEST;
}

int UtcTextureManagerSynchronousLoadingFail(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcTextureManagerSynchronousLoadingFail");

  TextureManager textureManager; // Create new texture manager

  std::string                        maskname("");
  TextureManager::MaskingDataPointer maskInfo = nullptr;
  maskInfo.reset(new TextureManager::MaskingData());
  maskInfo->mAlphaMaskUrl       = maskname;
  maskInfo->mAlphaMaskId        = TextureManager::INVALID_TEXTURE_ID;
  maskInfo->mCropToMask         = true;
  maskInfo->mContentScaleFactor = 1.0f;

  std::string filename("dummy");
  auto        textureId(TextureManager::INVALID_TEXTURE_ID);
  bool        loadingStatus(false);
  auto        preMultiply = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;

  // load image synchronously.
  TestObserver observer;
  TextureSet   textureSet = textureManager.LoadTexture(
    filename,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    maskInfo,
    true, // synchronous loading.
    textureId,
    loadingStatus,
    &observer,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  DALI_TEST_EQUALS(loadingStatus, false, TEST_LOCATION);
  DALI_TEST_CHECK(!textureSet);                                     // texture loading fail.
  DALI_TEST_CHECK(textureId == TextureManager::INVALID_TEXTURE_ID); // invalid texture id is returned.

  END_TEST;
}

int UtcTextureManagerSynchronousExternalTextureWithoutImage(void)
{
  ToolkitTestApplication application;
  tet_infoline("A synchronous request for an external texture set that holds no image fails, and its url is not loaded as a file");

  TextureManager textureManager; // Create new texture manager

  TextureSet        emptySet = TextureSet::New();
  const std::string url      = textureManager.AddExternalTexture(emptySet);

  TextureManager::MaskingDataPointer maskInfo = nullptr;
  auto                               textureId(TextureManager::INVALID_TEXTURE_ID);
  bool                               loadingStatus(true);
  auto                               preMultiply = TextureManager::MultiplyOnLoad::MULTIPLY_ON_LOAD;

  TestObserver observer;
  TextureSet   textureSet = textureManager.LoadTexture(
    url,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    maskInfo,
    true, // synchronous loading.
    textureId,
    loadingStatus,
    &observer,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  DALI_TEST_EQUALS(loadingStatus, false, TEST_LOCATION);
  DALI_TEST_CHECK(!textureSet);

  // A file that fails to load synchronously gives back an invalid id. The external texture keeps its cache entry.
  DALI_TEST_CHECK(textureId != TextureManager::INVALID_TEXTURE_ID);

  textureManager.RequestRemove(textureId, &observer);
  application.SendNotification();
  DALI_TEST_CHECK(textureManager.RemoveExternalTexture(url) == emptySet);

  END_TEST;
}

int UtcTextureManagerIsAlphaPreMultiplied(void)
{
  ToolkitTestApplication application;
  tet_infoline("A texture set reports what its first texture declares");

  auto createTextureSet = [](bool preMultiplied)
  {
    Texture texture = Texture::New(TextureType::TEXTURE_2D, Pixel::RGBA8888, 4u, 4u);
    Dali::Integration::SetTextureAlphaPreMultiplied(texture, preMultiplied);
    TextureSet textureSet = TextureSet::New();
    textureSet.SetTexture(0u, texture);
    return textureSet;
  };

  DALI_TEST_CHECK(TextureManager::IsAlphaPreMultiplied(createTextureSet(true)));
  DALI_TEST_CHECK(!TextureManager::IsAlphaPreMultiplied(createTextureSet(false)));

  tet_infoline("A texture set without a usable first texture is not pre-multiplied");
  DALI_TEST_CHECK(!TextureManager::IsAlphaPreMultiplied(TextureSet()));
  DALI_TEST_CHECK(!TextureManager::IsAlphaPreMultiplied(TextureSet::New()));
  TextureSet emptyFirstSlot = TextureSet::New();
  emptyFirstSlot.SetTexture(1u, createTextureSet(true).GetTexture(0u));
  DALI_TEST_EQUALS(emptyFirstSlot.GetTextureCount(), static_cast<size_t>(2u), TEST_LOCATION);
  DALI_TEST_CHECK(!TextureManager::IsAlphaPreMultiplied(emptyFirstSlot));

  END_TEST;
}

int UtcTextureManagerCachingSynchronousLoading(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcTextureManagerCachingSynchronousLoading");

  TextureManager textureManager; // Create new texture manager

  std::string filename(TEST_IMAGE_FILE_NAME);

  std::string                        maskname("");
  TextureManager::MaskingDataPointer maskInfo = nullptr;
  maskInfo.reset(new TextureManager::MaskingData());
  maskInfo->mAlphaMaskUrl       = maskname;
  maskInfo->mAlphaMaskId        = TextureManager::INVALID_TEXTURE_ID;
  maskInfo->mCropToMask         = true;
  maskInfo->mContentScaleFactor = 1.0f;

  bool loadingStatus(false);
  auto preMultiply = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;

  // load image synchronously.
  TestObserver observer;
  auto         textureId(TextureManager::INVALID_TEXTURE_ID);
  TextureSet   textureSet = textureManager.LoadTexture(
    filename,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    maskInfo,
    true, // synchronous loading.
    textureId,
    loadingStatus,
    &observer,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  DALI_TEST_EQUALS(loadingStatus, false, TEST_LOCATION);
  DALI_TEST_CHECK(textureSet); // texture is loaded.

  // observer isn't called in synchronous loading.
  DALI_TEST_EQUALS(observer.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer.mObserverCalled, false, TEST_LOCATION);

  // load same image asynchronously.
  TestObserver asyncObserver;
  auto         asyncTextureId(TextureManager::INVALID_TEXTURE_ID);
  loadingStatus              = false;
  TextureSet asyncTextureSet = textureManager.LoadTexture(
    filename,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    maskInfo,
    false, // asynchronous loading.
    asyncTextureId,
    loadingStatus,
    &asyncObserver,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  DALI_TEST_EQUALS(asyncTextureId, textureId, TEST_LOCATION); // texture is loaded.
  DALI_TEST_EQUALS(loadingStatus, false, TEST_LOCATION);
  DALI_TEST_CHECK(asyncTextureSet); // Cached texture.

  // observer is directly called because textureSet is retrieved by cache.
  DALI_TEST_EQUALS(asyncObserver.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(asyncObserver.mObserverCalled, true, TEST_LOCATION);

  END_TEST;
}

int UtcTextureManagerAsyncSyncAsync(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcTextureManagerAsyncSyncAsync");

  TextureManager textureManager; // Create new texture manager

  std::string filename(TEST_IMAGE_FILE_NAME);

  std::string                        maskname("");
  TextureManager::MaskingDataPointer maskInfo = nullptr;
  maskInfo.reset(new TextureManager::MaskingData());
  maskInfo->mAlphaMaskUrl       = maskname;
  maskInfo->mAlphaMaskId        = TextureManager::INVALID_TEXTURE_ID;
  maskInfo->mCropToMask         = true;
  maskInfo->mContentScaleFactor = 1.0f;

  auto preMultiply = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;

  // load image asynchronously.
  TestObserver asyncObserver1;
  auto         asyncTextureId1(TextureManager::INVALID_TEXTURE_ID);
  bool         asyncLoadingStatus1 = false;
  TextureSet   asyncTextureSet1    = textureManager.LoadTexture(
    filename,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    maskInfo,
    false, // asynchronous loading.
    asyncTextureId1,
    asyncLoadingStatus1,
    &asyncObserver1,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  DALI_TEST_EQUALS(asyncLoadingStatus1, true, TEST_LOCATION); // texture is loading now.
  DALI_TEST_CHECK(!asyncTextureSet1);                         // texture is not loaded yet.

  // observer is still not called.
  DALI_TEST_EQUALS(asyncObserver1.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(asyncObserver1.mObserverCalled, false, TEST_LOCATION);

  // load same image synchronously just after asynchronous loading.
  TestObserver syncObserver;
  auto         textureId(TextureManager::INVALID_TEXTURE_ID);
  bool         syncLoadingStatus = false;
  TextureSet   syncTextureSet    = textureManager.LoadTexture(
    filename,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    maskInfo,
    true, // synchronous loading.
    textureId,
    syncLoadingStatus,
    &syncObserver,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  DALI_TEST_EQUALS(asyncTextureId1, textureId, TEST_LOCATION); // texture is loaded.
  DALI_TEST_EQUALS(syncLoadingStatus, false, TEST_LOCATION);   // texture is loaded.
  DALI_TEST_CHECK(syncTextureSet);                             // texture is loaded.

  // syncObserver isn't called in synchronous loading.
  DALI_TEST_EQUALS(syncObserver.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(syncObserver.mObserverCalled, false, TEST_LOCATION);

  // asyncObserver1 is still not called too.
  DALI_TEST_EQUALS(asyncObserver1.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(asyncObserver1.mObserverCalled, false, TEST_LOCATION);

  // load image asynchronously.
  TestObserver asyncObserver2;
  auto         asyncTextureId2(TextureManager::INVALID_TEXTURE_ID);
  bool         asyncLoadingStatus2 = false;
  TextureSet   asyncTextureSet2    = textureManager.LoadTexture(
    filename,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    maskInfo,
    false, // asynchronous loading.
    asyncTextureId2,
    asyncLoadingStatus2,
    &asyncObserver2,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  DALI_TEST_EQUALS(asyncLoadingStatus2, false, TEST_LOCATION); // texture is loaded by previous sync request
  DALI_TEST_CHECK(asyncTextureSet2);                           // texture is loaded
  Texture syncTexture   = syncTextureSet.GetTexture(0u);
  Texture asyncTexture2 = asyncTextureSet2.GetTexture(0u);
  DALI_TEST_CHECK(syncTexture);
  DALI_TEST_CHECK(asyncTexture2);
  DALI_TEST_CHECK(asyncTexture2 == syncTexture); // check loaded two texture is same.

  // observer is called synchronously because the texture is cached.
  DALI_TEST_EQUALS(asyncObserver2.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(asyncObserver2.mObserverCalled, true, TEST_LOCATION);

  asyncObserver2.mLoaded         = false;
  asyncObserver2.mObserverCalled = false;

  application.SendNotification();
  application.Render();

  // Requested asynchronous loading at first is finished now and async observer is called now.
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);
  DALI_TEST_EQUALS(asyncObserver1.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(asyncObserver1.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_CHECK(asyncObserver1.mTextureSet);

  Texture observerTexture = asyncObserver1.mTextureSet.GetTexture(0u);
  DALI_TEST_CHECK(observerTexture == asyncTexture2); // check loaded two texture is same.

  // asyncObserver2 was already called so it isn't called here.
  DALI_TEST_EQUALS(asyncObserver2.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(asyncObserver2.mObserverCalled, false, TEST_LOCATION);

  END_TEST;
}

int UtcTextureManagerQueueRemoveDuringObserve(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcTextureManagerQueueRemoveDuringObserve");

  TextureManager textureManager; // Create new texture manager

  TestObserverRemoveAndGenerateUrl observer(&textureManager); // special observer for this UTC.

  std::string filename(TEST_IMAGE_FILE_NAME);
  auto        preMultiply = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;

  TextureManager::TextureId textureId = textureManager.RequestLoad(
    filename,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    &observer,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  DALI_TEST_EQUALS(observer.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer.mObserverCalled, false, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(observer.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer.mCompleteType, TestObserver::CompleteType::UPLOAD_COMPLETE, TEST_LOCATION);

  tet_printf("loaded textureId is %d, generated url is %s\n", static_cast<int>(textureId), observer.mGeneratedExternalUrl.c_str());

  DALI_TEST_CHECK(static_cast<int>(textureId) != std::stoi(VisualUrl::GetLocation(observer.mGeneratedExternalUrl))); // Check we don't reuse textureId during observe

  // Decrease external texture reference count who observer created
  textureManager.RemoveExternalTexture(observer.mGeneratedExternalUrl);

  application.SendNotification();
  application.Render();

  END_TEST;
}

int UtcTextureManagerRemoveDuringApplyMasking(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcTextureManagerRemoveDuringApplyMasking");

  TextureManager textureManager; // Create new texture manager

  TestObserver observer1;
  TestObserver observer2;

  std::string                        filename(TEST_IMAGE_FILE_NAME);
  std::string                        maskname(TEST_MASK_FILE_NAME);
  TextureManager::MaskingDataPointer maskInfo = nullptr;
  maskInfo.reset(new TextureManager::MaskingData());
  maskInfo->mAlphaMaskUrl       = maskname;
  maskInfo->mAlphaMaskId        = TextureManager::INVALID_TEXTURE_ID;
  maskInfo->mCropToMask         = true;
  maskInfo->mContentScaleFactor = 1.0f;

  auto textureId1(TextureManager::INVALID_TEXTURE_ID);
  bool synchronousLoading(false);
  bool loadingStatus(false);
  auto preMultiply = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;

  textureManager.LoadTexture(
    filename,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    maskInfo,
    synchronousLoading,
    textureId1,
    loadingStatus,
    &observer1,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  DALI_TEST_EQUALS(observer1.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mObserverCalled, false, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  // Load image and mask image.
  // Now, LoadState become MASK_APPLYING
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(2), true, TEST_LOCATION);

  tet_printf("Current textureId1:%d's state become MASK_APPLYING\n", static_cast<int>(textureId1));

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(observer1.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mObserverCalled, false, TEST_LOCATION);

  // Remove current textureId1. and request new texture again.
  textureManager.RequestRemove(textureId1, &observer1);
  auto textureId2 = textureManager.RequestLoad(
    filename,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    &observer2,
    true, ///< orientationCorrection
    TextureManager::ReloadPolicy::CACHED,
    preMultiply,
    synchronousLoading);

  DALI_TEST_EQUALS(observer1.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mObserverCalled, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mObserverCalled, false, TEST_LOCATION);

  tet_printf("textureId1:%d removed and textureId2:%d requested\n", static_cast<int>(textureId1), static_cast<int>(textureId2));

  // CAPTION : HARD-CODING.
  {
    std::vector<PixelBuffer> pixelBuffers;
    textureManager.AsyncLoadComplete(textureId2, pixelBuffers);
    textureManager.RequestRemove(textureId2, &observer2);
  }

  DALI_TEST_EQUALS(observer2.mLoaded, false, TEST_LOCATION); ///< Note that we call AsyncLoadComplete hardly with empty pixelbuffer.
  DALI_TEST_EQUALS(observer2.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mCompleteType, TestObserver::CompleteType::UPLOAD_COMPLETE, TEST_LOCATION);

  END_TEST;
}

int UtcTextureManagerMaskCacheTest(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcTextureManagerMaskCacheTest");

  TextureManager textureManager; // Create new texture manager

  TestObserver observer1;
  TestObserver observer2;

  std::string                        filename(TEST_IMAGE_FILE_NAME);
  std::string                        filename2(TEST_IMAGE_2_FILE_NAME);
  std::string                        maskname(TEST_MASK_FILE_NAME);
  TextureManager::MaskingDataPointer maskInfo = nullptr;
  maskInfo.reset(new TextureManager::MaskingData());
  maskInfo->mAlphaMaskUrl       = maskname;
  maskInfo->mAlphaMaskId        = TextureManager::INVALID_TEXTURE_ID;
  maskInfo->mCropToMask         = true;
  maskInfo->mContentScaleFactor = 1.0f;

  TextureManager::MaskingDataPointer maskInfo2 = nullptr;
  maskInfo2.reset(new TextureManager::MaskingData());
  maskInfo2->mAlphaMaskUrl       = maskname;
  maskInfo2->mAlphaMaskId        = TextureManager::INVALID_TEXTURE_ID;
  maskInfo2->mCropToMask         = true;
  maskInfo2->mContentScaleFactor = 1.0f;

  auto textureId1(TextureManager::INVALID_TEXTURE_ID);
  auto textureId2(TextureManager::INVALID_TEXTURE_ID);
  bool synchronousLoading(false);
  bool loadingStatus(false);
  auto preMultiply = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;

  textureManager.LoadTexture(
    filename,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    maskInfo,
    synchronousLoading,
    textureId1,
    loadingStatus,
    &observer1,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  DALI_TEST_EQUALS(observer1.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mObserverCalled, false, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  // Load image and mask image.
  // Now, LoadState become MASK_APPLYING
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(2), true, TEST_LOCATION);

  tet_printf("Current textureId1:%d's state become MASK_APPLYING\n", static_cast<int>(textureId1));

  textureManager.LoadTexture(
    filename2,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    maskInfo2,
    synchronousLoading,
    textureId2,
    loadingStatus,
    &observer2,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  application.SendNotification();
  application.Render();

  // Load image2 + image1 apply mask + image2 apply mask = total 3 event trigger required.
  // Note that we use cached mask image.
  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(3), true, TEST_LOCATION);

  DALI_TEST_EQUALS(observer1.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mObserverCalled, true, TEST_LOCATION);

  try
  {
    // Remove textureId1 first, and then remove textureId2. Check whether segfault occured.
    textureManager.RequestRemove(textureId1, &observer1);

    application.SendNotification();
    application.Render();

    textureManager.RequestRemove(textureId2, &observer2);

    application.SendNotification();
    application.Render();

    TestObserver observer3;
    maskInfo.reset(new TextureManager::MaskingData());
    maskInfo->mAlphaMaskUrl       = maskname;
    maskInfo->mAlphaMaskId        = TextureManager::INVALID_TEXTURE_ID;
    maskInfo->mCropToMask         = true;
    maskInfo->mContentScaleFactor = 1.0f;

    textureManager.LoadTexture(
      filename,
      ImageDimensions(),
      SamplingMode::BOX_THEN_LINEAR,
      maskInfo,
      synchronousLoading,
      textureId1,
      loadingStatus,
      &observer3,
      true,
      TextureManager::ReloadPolicy::CACHED,
      preMultiply);

    DALI_TEST_EQUALS(observer3.mLoaded, false, TEST_LOCATION);
    DALI_TEST_EQUALS(observer3.mObserverCalled, false, TEST_LOCATION);

    application.SendNotification();
    application.Render();

    // Load image and mask image.
    DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);
    DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

    DALI_TEST_EQUALS(observer3.mLoaded, false, TEST_LOCATION);
    DALI_TEST_EQUALS(observer3.mObserverCalled, false, TEST_LOCATION);

    // Apply mask.
    DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

    DALI_TEST_EQUALS(observer3.mLoaded, true, TEST_LOCATION);
    DALI_TEST_EQUALS(observer3.mObserverCalled, true, TEST_LOCATION);
  }
  catch(...)
  {
    DALI_TEST_CHECK(false);
  }

  END_TEST;
}

int UtcTextureManagerRemoveDuringGPUMasking(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcTextureManagerRemoveDuringGPUMasking");
  tet_infoline("Request 3 different GPU masking image.");
  tet_infoline("Control to mask image load last. and then, check execute result.");

  TextureManager textureManager; // Create new texture manager

  TestObserverWithCustomFunction  observer1;
  TestObserverWithCustomFunction  observer2;
  TestObserverWithCustomFunction* observer3 = new TestObserverWithCustomFunction(); // Deleted in observer1 loaded signal
  TestObserver                    observer4;

  std::string filename1(TEST_IMAGE_FILE_NAME);
  std::string filename2(TEST_IMAGE_2_FILE_NAME);
  std::string filename3(TEST_IMAGE_3_FILE_NAME);
  std::string filename4(TEST_IMAGE_4_FILE_NAME);

  auto textureId1(TextureManager::INVALID_TEXTURE_ID);
  auto textureId2(TextureManager::INVALID_TEXTURE_ID);
  auto textureId3(TextureManager::INVALID_TEXTURE_ID);
  auto textureId4(TextureManager::INVALID_TEXTURE_ID);

  std::string                        maskname(TEST_MASK_FILE_NAME);
  TextureManager::MaskingDataPointer maskInfo[3] = {nullptr, nullptr, nullptr};
  for(int i = 0; i < 3; i++)
  {
    maskInfo[i].reset(new TextureManager::MaskingData());
    maskInfo[i]->mAlphaMaskUrl       = maskname;
    maskInfo[i]->mAlphaMaskId        = TextureManager::INVALID_TEXTURE_ID;
    maskInfo[i]->mCropToMask         = true;
    maskInfo[i]->mPreappliedMasking  = false; // To make GPU masking
    maskInfo[i]->mContentScaleFactor = 1.0f;
  }
  bool synchronousLoading(false);
  bool loadingStatus(false);
  auto preMultiply = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;

  // Request image 1, 2, 3 with GPU masking
  textureManager.LoadTexture(
    filename1,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    maskInfo[0],
    synchronousLoading,
    textureId1,
    loadingStatus,
    &observer1,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  textureManager.LoadTexture(
    filename2,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    maskInfo[1],
    synchronousLoading,
    textureId2,
    loadingStatus,
    &observer2,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  textureManager.LoadTexture(
    filename3,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    maskInfo[2],
    synchronousLoading,
    textureId3,
    loadingStatus,
    observer3,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  DALI_TEST_EQUALS(observer1.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mObserverCalled, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mObserverCalled, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer3->mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer3->mObserverCalled, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer4.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer4.mObserverCalled, false, TEST_LOCATION);

  // Check we use cached mask image
  DALI_TEST_CHECK(maskInfo[0]->mAlphaMaskId != TextureManager::INVALID_TEXTURE_ID);
  DALI_TEST_EQUALS(maskInfo[0]->mAlphaMaskId, maskInfo[1]->mAlphaMaskId, TEST_LOCATION);
  DALI_TEST_EQUALS(maskInfo[0]->mAlphaMaskId, maskInfo[2]->mAlphaMaskId, TEST_LOCATION);

  // Connect observer1 custom function
  struct CustomData1
  {
    TextureManager*           textureManagerPtr{nullptr};
    TextureManager::TextureId removeTextureId{TextureManager::INVALID_TEXTURE_ID};
    TestObserver*             removeTextureObserver{nullptr};
  };
  CustomData1 data1;
  data1.textureManagerPtr     = &textureManager;
  data1.removeTextureId       = textureId3;
  data1.removeTextureObserver = observer3;

  observer1.mData = &data1;
  observer1.ConnectFunction(
    [](void* data)
  {
    DALI_TEST_CHECK(data);
    CustomData1 data1 = *(CustomData1*)data;

    DALI_TEST_CHECK(data1.textureManagerPtr);
    DALI_TEST_CHECK(data1.removeTextureId != TextureManager::INVALID_TEXTURE_ID);
    DALI_TEST_CHECK(data1.removeTextureObserver);

    // Remove textureId3.
    data1.textureManagerPtr->RequestRemove(data1.removeTextureId, data1.removeTextureObserver);

    // Destroy observer3
    delete data1.removeTextureObserver;
  });

  // Connect observer2 custom function
  struct CustomData2
  {
    TextureManager*            textureManagerPtr{nullptr};
    std::string                addTextureUrl{};
    TextureManager::TextureId* addTextureIdPtr{nullptr};
    TestObserver*              addTextureObserver{nullptr};
  };
  CustomData2 data2;
  data2.textureManagerPtr  = &textureManager;
  data2.addTextureUrl      = filename4;
  data2.addTextureIdPtr    = &textureId4;
  data2.addTextureObserver = &observer4;

  observer2.mData = &data2;
  observer2.ConnectFunction(
    [](void* data)
  {
    DALI_TEST_CHECK(data);
    CustomData2 data2 = *(CustomData2*)data;

    DALI_TEST_CHECK(data2.textureManagerPtr);
    DALI_TEST_CHECK(!data2.addTextureUrl.empty());
    DALI_TEST_CHECK(data2.addTextureIdPtr);
    DALI_TEST_CHECK(data2.addTextureObserver);

    auto preMultiply = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;

    // Load textureId4
    (*data2.addTextureIdPtr) = data2.textureManagerPtr->RequestLoad(
      data2.addTextureUrl,
      ImageDimensions(),
      SamplingMode::BOX_THEN_LINEAR,
      data2.addTextureObserver,
      true,
      TextureManager::ReloadPolicy::CACHED,
      preMultiply);
  });

  // Connect observer3 custom function
  struct CustomData3
  {
    TestObserver* self{nullptr};
    bool*         observerLoadedPtr{nullptr};
    bool*         observerCalleddPtr{nullptr};
  };
  CustomData3 data3;
  bool        observer3Loaded = false;
  bool        observer3Called = false;
  data3.self                  = observer3;
  data3.observerLoadedPtr     = &observer3Loaded;
  data3.observerCalleddPtr    = &observer3Called;

  observer3->mData = &data3;
  observer3->ConnectFunction(
    [](void* data)
  {
    DALI_TEST_CHECK(data);
    CustomData3 data3 = *(CustomData3*)data;

    DALI_TEST_CHECK(data3.self);
    DALI_TEST_CHECK(data3.observerLoadedPtr);
    DALI_TEST_CHECK(data3.observerCalleddPtr);

    *data3.observerLoadedPtr  = data3.self->mLoaded;
    *data3.observerCalleddPtr = data3.self->mObserverCalled;
  });

  tet_printf("Id info - mask : {%d}, 1 : {%d}, 2 : {%d}, 3 : {%d}, 4 : {%d}\n", static_cast<int>(maskInfo[0]->mAlphaMaskId), static_cast<int>(textureId1), static_cast<int>(textureId2), static_cast<int>(textureId3), static_cast<int>(textureId4));

  // CAPTION : HARD-CODING.
  {
    // Complete async load 1, 2, 3.
    std::vector<PixelBuffer> pixelBuffers;

    pixelBuffers.clear();
    pixelBuffers.push_back(PixelBuffer::New(1, 1, Pixel::Format::RGB888));
    textureManager.AsyncLoadComplete(textureId1, pixelBuffers);
    pixelBuffers.clear();
    pixelBuffers.push_back(PixelBuffer::New(1, 1, Pixel::Format::RGB888));
    textureManager.AsyncLoadComplete(textureId2, pixelBuffers);
    pixelBuffers.clear();
    pixelBuffers.push_back(PixelBuffer::New(1, 1, Pixel::Format::RGB888));
    textureManager.AsyncLoadComplete(textureId3, pixelBuffers);

    // Ensure textureId3 remove request processed.

    DALI_TEST_EQUALS(observer1.mLoaded, false, TEST_LOCATION);
    DALI_TEST_EQUALS(observer1.mObserverCalled, false, TEST_LOCATION);
    DALI_TEST_EQUALS(observer2.mLoaded, false, TEST_LOCATION);
    DALI_TEST_EQUALS(observer2.mObserverCalled, false, TEST_LOCATION);
    DALI_TEST_EQUALS(observer3Loaded, false, TEST_LOCATION);
    DALI_TEST_EQUALS(observer3Called, false, TEST_LOCATION);
    DALI_TEST_EQUALS(observer4.mLoaded, false, TEST_LOCATION);
    DALI_TEST_EQUALS(observer4.mObserverCalled, false, TEST_LOCATION);

    // Complete mask load.
    pixelBuffers.clear();
    pixelBuffers.push_back(PixelBuffer::New(1, 1, Pixel::Format::L8));
    textureManager.AsyncLoadComplete(maskInfo[0]->mAlphaMaskId, pixelBuffers);

    tet_printf("Id info after observer notify - mask : {%d}, 1 : {%d}, 2 : {%d}, 3 : {%d}, 4 : {%d}\n", static_cast<int>(maskInfo[0]->mAlphaMaskId), static_cast<int>(textureId1), static_cast<int>(textureId2), static_cast<int>(textureId3), static_cast<int>(textureId4));

    // Check observer 1 and 2 called, but 3 and 4 not called.
    DALI_TEST_EQUALS(observer1.mLoaded, true, TEST_LOCATION);
    DALI_TEST_EQUALS(observer1.mObserverCalled, true, TEST_LOCATION);
    DALI_TEST_EQUALS(observer2.mLoaded, true, TEST_LOCATION);
    DALI_TEST_EQUALS(observer2.mObserverCalled, true, TEST_LOCATION);
    DALI_TEST_EQUALS(observer3Loaded, false, TEST_LOCATION);
    DALI_TEST_EQUALS(observer3Called, false, TEST_LOCATION);
    DALI_TEST_EQUALS(observer4.mLoaded, false, TEST_LOCATION);
    DALI_TEST_EQUALS(observer4.mObserverCalled, false, TEST_LOCATION);

    // Check textureId4
    DALI_TEST_CHECK(textureId4 != TextureManager::INVALID_TEXTURE_ID);

    // Complete 4.
    pixelBuffers.clear();
    pixelBuffers.push_back(PixelBuffer::New(1, 1, Pixel::Format::RGB888));
    textureManager.AsyncLoadComplete(textureId4, pixelBuffers);

    DALI_TEST_EQUALS(observer1.mLoaded, true, TEST_LOCATION);
    DALI_TEST_EQUALS(observer1.mObserverCalled, true, TEST_LOCATION);
    DALI_TEST_EQUALS(observer2.mLoaded, true, TEST_LOCATION);
    DALI_TEST_EQUALS(observer2.mObserverCalled, true, TEST_LOCATION);
    DALI_TEST_EQUALS(observer3Loaded, false, TEST_LOCATION);
    DALI_TEST_EQUALS(observer3Called, false, TEST_LOCATION);
    DALI_TEST_EQUALS(observer4.mLoaded, true, TEST_LOCATION);
    DALI_TEST_EQUALS(observer4.mObserverCalled, true, TEST_LOCATION);
  }

  END_TEST;
}

int UtcTextureManagerDestroyObserverDuringObserve(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcTextureManagerDestroyObserverDuringObserve");
  tet_infoline("Request 3 different image.");
  tet_infoline("Complete textureId1. After observer1 loaded done,");
  tet_infoline(" - Remove and destroy observer2");
  tet_infoline(" - Re-generate observer2 which has same address pointer with before.");
  tet_infoline(" - Remove and Reqeust third file by observer3");
  tet_infoline("Complete textureId2. and check old observer2 not emmited, and newly observer2 works.");
  tet_infoline("Complete textureId3. and check observer3 comes");

  TextureManager textureManager; // Create new texture manager

  TestObserverWithCustomFunction  observer1;
  TestObserverWithCustomFunction* observer2 = new TestObserverWithCustomFunction(); // Deleted in observer1 loaded signal.
  TestObserver                    observer3;

  std::string filename1(TEST_IMAGE_FILE_NAME);
  std::string filename2(TEST_IMAGE_2_FILE_NAME);
  std::string filename3(TEST_IMAGE_3_FILE_NAME);
  std::string filename4(TEST_IMAGE_4_FILE_NAME);

  auto textureId1(TextureManager::INVALID_TEXTURE_ID);
  auto textureId2(TextureManager::INVALID_TEXTURE_ID);
  auto textureId3(TextureManager::INVALID_TEXTURE_ID);
  auto textureId4(TextureManager::INVALID_TEXTURE_ID);

  // Dummy reference value
  auto preMultiply = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;

  // Request image 1, 2, 3.
  textureId1 = textureManager.RequestLoad(
    filename1,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    &observer1,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  textureId2 = textureManager.RequestLoad(
    filename2,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    observer2,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  textureId3 = textureManager.RequestLoad(
    filename3,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    &observer3,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  struct CustomData1
  {
    TextureManager*                  textureManagerPtr{nullptr};
    TextureManager::TextureId        removeTextureId{TextureManager::INVALID_TEXTURE_ID};
    TestObserverWithCustomFunction** removeTextureObserver{nullptr};
    std::string                      resendFilename{};
    TextureManager::TextureId        resendTextureId{TextureManager::INVALID_TEXTURE_ID};
    TestObserver*                    resendTextureObserver{nullptr};
    std::string                      newlyFilename{};
    TextureManager::TextureId*       newlyTextureIdPtr{nullptr};
  };
  struct CustomData2
  {
    TextureManager* textureManagerPtr{nullptr};
    TestObserver*   self{nullptr};
    bool*           observerLoadedPtr{nullptr};
    bool*           observerCalledPtr{nullptr};
  };

  bool        observer2Loaded    = false;
  bool        observer2Called    = false;
  bool        newObserver2Loaded = false;
  bool        newObserver2Called = false;
  CustomData2 newData2; // Used on observer1 function

  // Connect observer1 custom function
  CustomData1 data1;
  data1.textureManagerPtr     = &textureManager;
  data1.removeTextureId       = textureId2;
  data1.removeTextureObserver = &observer2;
  data1.resendFilename        = filename3;
  data1.resendTextureId       = textureId3;
  data1.resendTextureObserver = &observer3;
  data1.newlyFilename         = filename2; // Same as observer2 filename
  data1.newlyTextureIdPtr     = &textureId4;

  bool forciblyExit = false;

  observer1.mData = &data1;
  observer1.ConnectFunction(
    [&](void* data)
  {
    DALI_TEST_CHECK(data);
    CustomData1 data1 = *(CustomData1*)data;

    DALI_TEST_CHECK(data1.textureManagerPtr);
    DALI_TEST_CHECK(data1.removeTextureId != TextureManager::INVALID_TEXTURE_ID);
    DALI_TEST_CHECK(data1.removeTextureObserver);
    DALI_TEST_CHECK(*data1.removeTextureObserver);
    DALI_TEST_CHECK(!data1.resendFilename.empty());
    DALI_TEST_CHECK(data1.resendTextureId != TextureManager::INVALID_TEXTURE_ID);
    DALI_TEST_CHECK(data1.resendTextureObserver);
    DALI_TEST_CHECK(!data1.newlyFilename.empty());
    DALI_TEST_CHECK(data1.newlyTextureIdPtr);
    DALI_TEST_CHECK(*data1.newlyTextureIdPtr == TextureManager::INVALID_TEXTURE_ID);

    // Remove textureId2.
    data1.textureManagerPtr->RequestRemove(data1.removeTextureId, *data1.removeTextureObserver);

    auto removedObserver = *data1.removeTextureObserver;

    // Destroy observer2.
    delete removedObserver;

    // Create new observer. Make we use same pointer if we can.
    uint32_t maxTryCount = 100u;
    uint32_t tryCount    = 0u;

    while(tryCount < maxTryCount)
    {
      *data1.removeTextureObserver = new TestObserverWithCustomFunction();
      if(removedObserver == *data1.removeTextureObserver) break;
      ++tryCount;
      delete *data1.removeTextureObserver;
    }

    tet_printf("TryCount[%u] / Old observer2 : %p, newly observer2 : %p\n", tryCount, removedObserver, *data1.removeTextureObserver);

    if(tryCount == maxTryCount)
    {
      forciblyExit = true;
      tet_printf("Unlucky case. I think we cannot test this UTC for now. Just force-exit as success.");
      return;
    }

    // Connect new observer2 custom function
    newData2.textureManagerPtr = &textureManager;
    newData2.self              = (*data1.removeTextureObserver);
    newData2.observerLoadedPtr = &newObserver2Loaded;
    newData2.observerCalledPtr = &newObserver2Called;

    (*data1.removeTextureObserver)->mData = &newData2;
    (*data1.removeTextureObserver)->ConnectFunction([](void* data)
    {
        DALI_TEST_CHECK(data);
        CustomData2 data2 = *(CustomData2*)data;

        tet_printf("New created observer running\n");

        DALI_TEST_CHECK(data2.self);
        DALI_TEST_CHECK(data2.observerLoadedPtr);
        DALI_TEST_CHECK(data2.observerCalledPtr);

        *data2.observerLoadedPtr = data2.self->mLoaded;
        *data2.observerCalledPtr = data2.self->mObserverCalled; });

    // Dummy reference value
    auto preMultiply = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;

    // Resend textureId3
    data1.textureManagerPtr->RequestRemove(data1.resendTextureId, data1.resendTextureObserver);

    TextureManager::TextureId tempId;
    tempId = data1.textureManagerPtr->RequestLoad(
      data1.resendFilename,
      ImageDimensions(),
      SamplingMode::BOX_THEN_LINEAR,
      data1.resendTextureObserver,
      true,
      TextureManager::ReloadPolicy::CACHED,
      preMultiply);

    DALI_TEST_CHECK(tempId == data1.resendTextureId);

    // Request new task

    tempId = data1.textureManagerPtr->RequestLoad(
      data1.newlyFilename,
      ImageDimensions(),
      SamplingMode::BOX_THEN_LINEAR,
      *data1.removeTextureObserver,
      true,
      TextureManager::ReloadPolicy::CACHED,
      preMultiply);

    DALI_TEST_CHECK(tempId != TextureManager::INVALID_TEXTURE_ID);
    *data1.newlyTextureIdPtr = tempId;
  });

  // Connect observer2 custom function
  CustomData2 data2;
  data2.textureManagerPtr = &textureManager;
  data2.self              = observer2;
  data2.observerLoadedPtr = &observer2Loaded;
  data2.observerCalledPtr = &observer2Called;

  observer2->mData = &data2;
  observer2->ConnectFunction(
    [](void* data)
  {
    DALI_TEST_CHECK(data);
    CustomData2 data2 = *(CustomData2*)data;

    tet_printf("Old created observer running. Something error occured!\n");

    DALI_TEST_CHECK(data2.self);
    DALI_TEST_CHECK(data2.observerLoadedPtr);
    DALI_TEST_CHECK(data2.observerCalledPtr);

    *data2.observerLoadedPtr = data2.self->mLoaded;
    *data2.observerCalledPtr = data2.self->mObserverCalled;
  });

  tet_printf("Id info - 1 : {%d}, 2 : {%d}, 3 : {%d}, 4 : {%d}\n", static_cast<int>(textureId1), static_cast<int>(textureId2), static_cast<int>(textureId3), static_cast<int>(textureId4));

  DALI_TEST_EQUALS(observer1.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mObserverCalled, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2Loaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2Called, false, TEST_LOCATION);
  DALI_TEST_EQUALS(newObserver2Loaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(newObserver2Called, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer3.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer3.mObserverCalled, false, TEST_LOCATION);

  DALI_TEST_CHECK(textureId4 == TextureManager::INVALID_TEXTURE_ID);

  // CAPTION : HARD-CODING.
  // Run codes without exception.
  try
  {
    do
    {
      tet_printf("Complete async load 1 first.\n");
      std::vector<PixelBuffer> pixelBuffers;

      pixelBuffers.clear();
      pixelBuffers.push_back(PixelBuffer::New(1, 1, Pixel::Format::RGB888));
      textureManager.AsyncLoadComplete(textureId1, pixelBuffers);

      if(forciblyExit)
      {
        tet_printf("Jackpot! force exit\n");
        DALI_TEST_CHECK(true);
        break;
      }

      tet_printf("Now observer2 deleted, observer3 resended, observer2 re-created.\n");
      DALI_TEST_EQUALS(observer1.mLoaded, true, TEST_LOCATION);
      DALI_TEST_EQUALS(observer1.mObserverCalled, true, TEST_LOCATION);
      DALI_TEST_EQUALS(observer2Loaded, false, TEST_LOCATION);
      DALI_TEST_EQUALS(observer2Called, false, TEST_LOCATION);
      DALI_TEST_EQUALS(newObserver2Loaded, false, TEST_LOCATION);
      DALI_TEST_EQUALS(newObserver2Called, false, TEST_LOCATION);
      DALI_TEST_EQUALS(observer3.mLoaded, false, TEST_LOCATION);
      DALI_TEST_EQUALS(observer3.mObserverCalled, false, TEST_LOCATION);

      tet_printf("Id info - 1 : {%d}, 2 : {%d}, 3 : {%d}, 4 : {%d}\n", static_cast<int>(textureId1), static_cast<int>(textureId2), static_cast<int>(textureId3), static_cast<int>(textureId4));

      DALI_TEST_CHECK(textureId4 == textureId2);

      // Remove processor excute.
      application.SendNotification();
      application.Render();

      tet_printf("Complete async load 2. Let we check old version observer2 ignored and newly observer2 loaded.\n");
      pixelBuffers.clear();
      pixelBuffers.push_back(PixelBuffer::New(1, 1, Pixel::Format::RGB888));
      textureManager.AsyncLoadComplete(textureId2, pixelBuffers);

      DALI_TEST_EQUALS(observer1.mLoaded, true, TEST_LOCATION);
      DALI_TEST_EQUALS(observer1.mObserverCalled, true, TEST_LOCATION);
      DALI_TEST_EQUALS(observer2Loaded, false, TEST_LOCATION);
      DALI_TEST_EQUALS(observer2Called, false, TEST_LOCATION);
      DALI_TEST_EQUALS(newObserver2Loaded, true, TEST_LOCATION);
      DALI_TEST_EQUALS(newObserver2Called, true, TEST_LOCATION);
      // We don't check observer3 not loaded case because SendNotification can process AsyncTask.
      // DALI_TEST_EQUALS(observer3.mLoaded, false, TEST_LOCATION);
      // DALI_TEST_EQUALS(observer3.mObserverCalled, false, TEST_LOCATION);

      tet_printf("Complete async load 3.\n");
      pixelBuffers.clear();
      pixelBuffers.push_back(PixelBuffer::New(1, 1, Pixel::Format::RGB888));
      textureManager.AsyncLoadComplete(textureId3, pixelBuffers);

      DALI_TEST_EQUALS(observer1.mLoaded, true, TEST_LOCATION);
      DALI_TEST_EQUALS(observer1.mObserverCalled, true, TEST_LOCATION);
      DALI_TEST_EQUALS(observer2Loaded, false, TEST_LOCATION);
      DALI_TEST_EQUALS(observer2Called, false, TEST_LOCATION);
      DALI_TEST_EQUALS(newObserver2Loaded, true, TEST_LOCATION);
      DALI_TEST_EQUALS(newObserver2Called, true, TEST_LOCATION);
      DALI_TEST_EQUALS(observer3.mLoaded, true, TEST_LOCATION);
      DALI_TEST_EQUALS(observer3.mObserverCalled, true, TEST_LOCATION);
    } while(0);
  }
  catch(...)
  {
    DALI_TEST_CHECK(false);
  }

  END_TEST;
}

int UtcTextureManagerCachingForDifferentMultiplyOnLoad(void)
{
  /// To insture the order of callback, Make we don't use mutiple thread loading for this UTC.
  EnvironmentVariable::SetTestEnvironmentVariable("DALI_ASYNC_MANAGER_THREAD_POOL_SIZE", "1");
  EnvironmentVariable::SetTestEnvironmentVariable("DALI_ASYNC_MANAGER_LOW_PRIORITY_THREAD_POOL_SIZE", "1");

  ToolkitTestApplication application;
  tet_infoline("UtcTextureManagerCachingForDifferentMultiplyOnLoad");
  tet_infoline("Observe1 multiply on load, and Observer2, 3 don't multiply on load.");
  tet_infoline("We will use compressed image with alpha channel, with will not premultiply alpha even if we try to load without multiply.");

  tet_infoline("Let we request Observer1 and Observer2 sequencely.");
  tet_infoline("After Observer1 complete, we will cache -premultiplyOnLoad = true, premultiplied = false;");
  tet_infoline("Before Observer2 complete, let we request Observer3. It will cache-hit with Observer1 item (since image is not premultiplied.)");
  tet_infoline("At this time, Observer1 and Observer3 loaded, but Observer2 still not.");

  TextureManager textureManager; // Create new texture manager

  TestObserver observer1;
  TestObserver observer2;
  TestObserver observer3;
  std::string  filename(TEST_COMPRESSED_ALPHA_IMAGE_FILE_NAME);
  auto         preMultiply = TextureManager::MultiplyOnLoad::MULTIPLY_ON_LOAD;
  textureManager.RequestLoad(
    filename,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    &observer1,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  DALI_TEST_EQUALS(observer1.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mObserverCalled, false, TEST_LOCATION);

  preMultiply = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;
  textureManager.RequestLoad(
    filename,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    &observer2,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  DALI_TEST_EQUALS(observer2.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mObserverCalled, false, TEST_LOCATION);

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  tet_printf("We can ensure that observer1 loaded first. (since the number of thread pool is 1)\n");
  DALI_TEST_EQUALS(observer1.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mObserverCalled, false, TEST_LOCATION);

  preMultiply = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;
  textureManager.RequestLoad(
    filename,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    &observer3,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  tet_printf("Request Observer3. It will cache-hit with Observer1.\n");
  DALI_TEST_EQUALS(observer1.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mCompleteType, TestObserver::CompleteType::UPLOAD_COMPLETE, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mObserverCalled, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer3.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer3.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer3.mCompleteType, TestObserver::CompleteType::UPLOAD_COMPLETE, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mCompleteType, TestObserver::CompleteType::UPLOAD_COMPLETE, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mCompleteType, TestObserver::CompleteType::UPLOAD_COMPLETE, TEST_LOCATION);
  DALI_TEST_EQUALS(observer3.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer3.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer3.mCompleteType, TestObserver::CompleteType::UPLOAD_COMPLETE, TEST_LOCATION);

  END_TEST;
}

int UtcTextureManagerMaskByExternalTexture01(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcTextureManagerMaskByExternalTexture01 check TextureManager masking by external texture works well");

  auto  visualFactory  = Toolkit::VisualFactory::Get();
  auto& textureManager = GetImplementation(visualFactory).GetTextureManager(); // Use VisualFactory's texture manager

  uint32_t width(64);
  uint32_t height(64);
  uint32_t bufferSize = width * height * Pixel::GetBytesPerPixel(Pixel::RGBA8888);

  uint8_t*                buffer    = reinterpret_cast<uint8_t*>(malloc(bufferSize));
  PixelData               pixelData = PixelData::New(buffer, bufferSize, width, height, Pixel::RGBA8888, PixelData::FREE);
  Dali::Toolkit::ImageUrl imageUrl  = Dali::Toolkit::ImageUrlUtils::GenerateUrl(pixelData, true);

  TestObserver observer1;
  TestObserver observer2;

  auto                               textureId1(TextureManager::INVALID_TEXTURE_ID);
  auto                               textureId2(TextureManager::INVALID_TEXTURE_ID);
  TextureManager::MaskingDataPointer maskInfo = nullptr;

  maskInfo.reset(new TextureManager::MaskingData());
  maskInfo->mAlphaMaskUrl       = ToStdString(imageUrl.GetUrl());
  maskInfo->mAlphaMaskId        = TextureManager::INVALID_TEXTURE_ID;
  maskInfo->mCropToMask         = true;
  maskInfo->mContentScaleFactor = 1.0f;
  maskInfo->mPreappliedMasking  = false;

  bool synchronousLoading(false);
  bool loadingStatus(false);
  auto preMultiply = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;

  DALI_TEST_CHECK(pixelData);

  std::string url = TEST_IMAGE_FILE_NAME;

  TextureSet texture1 = textureManager.LoadTexture(
    url,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    maskInfo,
    synchronousLoading,
    textureId1,
    loadingStatus,
    &observer1,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  TextureSet texture2 = textureManager.LoadTexture(
    url,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    maskInfo,
    synchronousLoading,
    textureId2,
    loadingStatus,
    &observer2,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  DALI_TEST_EQUALS(observer1.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mObserverCalled, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mLoaded, false, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mObserverCalled, false, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(Test::WaitForEventThreadTrigger(1), true, TEST_LOCATION);

  DALI_TEST_EQUALS(observer1.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mCompleteType, TestObserver::CompleteType::UPLOAD_COMPLETE, TEST_LOCATION);

  DALI_TEST_EQUALS(observer2.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mCompleteType, TestObserver::CompleteType::UPLOAD_COMPLETE, TEST_LOCATION);

  DALI_TEST_EQUALS(textureId1 == textureId2, true, TEST_LOCATION);

  texture1 = textureManager.LoadTexture(
    url,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    maskInfo,
    synchronousLoading,
    textureId1,
    loadingStatus,
    &observer1,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  texture2 = textureManager.LoadTexture(
    url,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    maskInfo,
    synchronousLoading,
    textureId2,
    loadingStatus,
    &observer2,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(textureId1 == textureId2, true, TEST_LOCATION);
  DALI_TEST_EQUALS(texture1 != texture2, true, TEST_LOCATION);

  END_TEST;
}

int UtcTextureManagerMaskedImageHonoursPreMultiplyRequest(void)
{
  ToolkitTestApplication application;
  tet_infoline("An image loaded asynchronously with a mask is multiplied as requested, whatever the kind or the fate of the mask");

  // A pre-applied mask is applied to the pixels, the other kind is sampled at rendering.
  for(bool preapplied : {false, true})
  {
    for(bool validMask : {false, true})
    {
      for(auto request : {TextureManager::MultiplyOnLoad::MULTIPLY_ON_LOAD, TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY})
      {
        TextureManager textureManager; // Create new texture manager

        TextureManager::MaskingDataPointer maskInfo = nullptr;
        maskInfo.reset(new TextureManager::MaskingData());
        maskInfo->mAlphaMaskUrl       = std::string(validMask ? TEST_MASK_FILE_NAME : TEST_RESOURCE_DIR "/missing-mask.png");
        maskInfo->mAlphaMaskId        = TextureManager::INVALID_TEXTURE_ID;
        maskInfo->mCropToMask         = true;
        maskInfo->mContentScaleFactor = 1.0f;
        maskInfo->mPreappliedMasking  = preapplied;

        TestObserver observer;
        auto         textureId(TextureManager::INVALID_TEXTURE_ID);
        bool         loadingStatus(false);
        auto         preMultiply = request;

        TextureSet immediate = textureManager.LoadTexture(
          std::string(TEST_IMAGE_FILE_NAME),
          ImageDimensions(),
          SamplingMode::BOX_THEN_LINEAR,
          maskInfo,
          false,
          textureId,
          loadingStatus,
          &observer,
          true,
          TextureManager::ReloadPolicy::CACHED,
          preMultiply);
        DALI_TEST_CHECK(!immediate);

        for(uint32_t attempt = 0u; attempt < 6u && !observer.mObserverCalled; ++attempt)
        {
          DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1, 5));
        }
        tet_printf("preapplied:%d validMask:%d multiply:%d\n", preapplied, validMask, request == TextureManager::MultiplyOnLoad::MULTIPLY_ON_LOAD);
        DALI_TEST_CHECK(observer.mObserverCalled);
        DALI_TEST_CHECK(observer.mLoaded);
        DALI_TEST_CHECK(observer.mTextureSet);
        DALI_TEST_EQUALS(TextureManager::IsAlphaPreMultiplied(observer.mTextureSet), request == TextureManager::MultiplyOnLoad::MULTIPLY_ON_LOAD, TEST_LOCATION);

        textureManager.RequestRemove(textureId, &observer);
        textureManager.RequestRemove(maskInfo->mAlphaMaskId, nullptr);
        application.SendNotification();
      }
    }
  }

  END_TEST;
}

int UtcTextureManagerAnimatedFrameReloadAfterFailure(void)
{
  ToolkitTestApplication application;
  tet_infoline("An animated frame that failed to load is loaded as an animated frame again when it is reloaded");

  class FrameObserver : public Dali::Toolkit::TextureUploadObserver
  {
  public:
    void LoadComplete(bool loadSuccess, TextureInformation textureInformation) override
    {
      called     = true;
      loaded     = loadSuccess;
      returnType = textureInformation.returnType;
      frameCount = textureInformation.frameCount;
    }

    bool       called{false};
    bool       loaded{false};
    ReturnType returnType{ReturnType::PIXEL_BUFFER};
    uint32_t   frameCount{0u};
  };

  // A file that does not exist yet.
  const std::filesystem::path path = std::filesystem::temp_directory_path() / "dali-toolkit-animated-frame-reload-after-failure.gif";
  std::filesystem::remove(path);

  TextureManager                     textureManager; // Create new texture manager
  TextureManager::MaskingDataPointer maskInfo = nullptr;
  auto                               textureId(TextureManager::INVALID_TEXTURE_ID);

  FrameObserver first;
  auto          missing = Dali::AnimatedImageLoading::New(path.string(), true);
  textureManager.LoadAnimatedImageTexture(path.string(), missing, 0u, textureId, maskInfo, ImageDimensions(), SamplingMode::BOX_THEN_LINEAR, false, &first, TextureManager::MultiplyOnLoad::MULTIPLY_ON_LOAD, TextureManager::ReloadPolicy::CACHED);
  for(uint32_t attempt = 0u; attempt < 6u && !first.called; ++attempt)
  {
    DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1, 5));
  }
  DALI_TEST_CHECK(first.called);
  DALI_TEST_CHECK(!first.loaded);

  // The file appears. The reload comes with a new loader, and the failed entry is still cached.
  std::filesystem::copy_file(TEST_RESOURCE_DIR "/anim.gif", path);
  FrameObserver second;
  auto          animation = Dali::AnimatedImageLoading::New(path.string(), true);
  textureManager.LoadAnimatedImageTexture(path.string(), animation, 0u, textureId, maskInfo, ImageDimensions(), SamplingMode::BOX_THEN_LINEAR, false, &second, TextureManager::MultiplyOnLoad::MULTIPLY_ON_LOAD, TextureManager::ReloadPolicy::FORCED);
  for(uint32_t attempt = 0u; attempt < 6u && !second.called; ++attempt)
  {
    DALI_TEST_CHECK(Test::WaitForEventThreadTrigger(1, 5));
  }
  std::filesystem::remove(path);
  DALI_TEST_CHECK(second.called);
  DALI_TEST_CHECK(second.loaded);
  DALI_TEST_CHECK(second.returnType == Dali::Toolkit::TextureUploadObserver::ReturnType::ANIMATED_IMAGE_TEXTURE);
  DALI_TEST_CHECK(second.frameCount > 1u);
  DALI_TEST_EQUALS(second.frameCount, animation.GetImageCount(), TEST_LOCATION);

  textureManager.RequestRemove(textureId, &second);
  application.SendNotification();

  END_TEST;
}

int UtcTextureManagerMaskByExternalTexture02(void)
{
  ToolkitTestApplication application;
  tet_infoline("UtcTextureManagerMaskByExternalTexture02 check TextureManager masking external texture by external texture works well");

  auto  visualFactory  = Toolkit::VisualFactory::Get();
  auto& textureManager = GetImplementation(visualFactory).GetTextureManager(); // Use VisualFactory's texture manager

  uint32_t width(64);
  uint32_t height(64);
  uint32_t bufferSize = width * height * Pixel::GetBytesPerPixel(Pixel::RGBA8888);

  uint8_t*                buffer    = reinterpret_cast<uint8_t*>(malloc(bufferSize));
  PixelData               pixelData = PixelData::New(buffer, bufferSize, width, height, Pixel::RGBA8888, PixelData::FREE);
  Dali::Toolkit::ImageUrl imageUrl  = Dali::Toolkit::ImageUrlUtils::GenerateUrl(pixelData, true);
  Dali::Toolkit::ImageUrl imageUrl2 = Dali::Toolkit::ImageUrlUtils::GenerateUrl(pixelData, true);

  TestObserver observer1;
  TestObserver observer2;

  auto                               textureId1(TextureManager::INVALID_TEXTURE_ID);
  auto                               textureId2(TextureManager::INVALID_TEXTURE_ID);
  TextureManager::MaskingDataPointer maskInfo = nullptr;

  maskInfo.reset(new TextureManager::MaskingData());
  maskInfo->mAlphaMaskUrl       = ToStdString(imageUrl.GetUrl());
  maskInfo->mAlphaMaskId        = TextureManager::INVALID_TEXTURE_ID;
  maskInfo->mCropToMask         = true;
  maskInfo->mContentScaleFactor = 1.0f;
  maskInfo->mPreappliedMasking  = false;

  bool synchronousLoading(false);
  bool loadingStatus(false);
  auto preMultiply = TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;

  DALI_TEST_CHECK(pixelData);

  std::string url = ToStdString(imageUrl2.GetUrl());

  TextureSet texture1 = textureManager.LoadTexture(
    url,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    maskInfo,
    synchronousLoading,
    textureId1,
    loadingStatus,
    &observer1,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  TextureSet texture2 = textureManager.LoadTexture(
    url,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    maskInfo,
    synchronousLoading,
    textureId2,
    loadingStatus,
    &observer2,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  tet_printf("url : %s, mask url : %s, textureid : %d %d\n", url.c_str(), maskInfo->mAlphaMaskUrl.GetUrl().c_str(), textureId1, textureId2);

  // observer called synchronously. (Since external textures are already uploaded)
  DALI_TEST_EQUALS(observer1.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer1.mCompleteType, TestObserver::CompleteType::UPLOAD_COMPLETE, TEST_LOCATION);

  DALI_TEST_EQUALS(observer2.mLoaded, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mObserverCalled, true, TEST_LOCATION);
  DALI_TEST_EQUALS(observer2.mCompleteType, TestObserver::CompleteType::UPLOAD_COMPLETE, TEST_LOCATION);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(textureId1 == textureId2, true, TEST_LOCATION);

  texture1 = textureManager.LoadTexture(
    url,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    maskInfo,
    synchronousLoading,
    textureId1,
    loadingStatus,
    &observer1,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  texture2 = textureManager.LoadTexture(
    url,
    ImageDimensions(),
    SamplingMode::BOX_THEN_LINEAR,
    maskInfo,
    synchronousLoading,
    textureId2,
    loadingStatus,
    &observer2,
    true,
    TextureManager::ReloadPolicy::CACHED,
    preMultiply);

  application.SendNotification();
  application.Render();

  DALI_TEST_EQUALS(textureId1 == textureId2, true, TEST_LOCATION);
  DALI_TEST_EQUALS(texture1 != texture2, true, TEST_LOCATION);

  END_TEST;
}
