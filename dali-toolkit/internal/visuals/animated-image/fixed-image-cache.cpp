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

// CLASS HEADER
#include <dali-toolkit/internal/visuals/animated-image/fixed-image-cache.h>

// EXTERNAL HEADERS
#include <dali/integration-api/adaptor-framework/adaptor.h>
#include <dali/integration-api/debug.h>

#include <locale>

namespace DALI_NAMESPACE
{
namespace Toolkit
{
namespace Internal
{
namespace
{
#if defined(DEBUG_ENABLED)
Debug::Filter* gAnimImgLogFilter = Debug::Filter::New(Debug::NoLogging, false, "LOG_ANIMATED_IMAGE");

#define LOG_CACHE                                                                               \
  if(gAnimImgLogFilter->IsEnabledFor(Debug::Concise))                                           \
  {                                                                                             \
    std::ostringstream oss;                                                                     \
    oss.imbue(std::locale::classic());                                                          \
    oss << "Size:" << mImageUrls.size() << " / Batch: " << mReadyFlags.size() << " [ ";         \
    for(std::size_t _i = 0; _i < mImageUrls.size(); ++_i)                                       \
    {                                                                                           \
      oss << _i << "={ tex:" << mImageUrls[_i].mTextureId;                                      \
      oss << " observer:" << (_i < mLoadObservers.size() ? mLoadObservers[_i].get() : nullptr); \
      oss << " rdy:" << ((_i < mReadyFlags.size() && mReadyFlags[_i]) ? "T" : "F") << "}, ";    \
    }                                                                                           \
    oss << " ]" << std::endl;                                                                   \
    DALI_LOG_INFO(gAnimImgLogFilter, Debug::Concise, "%s", oss.str().c_str());                  \
  }

#else
#define LOG_CACHE
#endif

constexpr bool     ENABLE_ORIENTATION_CORRECTION(true);
constexpr uint32_t FIRST_FRAME_INDEX = 0u;
} // namespace

FixedImageCache::FixedImageCache(TextureManager&                     textureManager,
                                 ImageDimensions                     size,
                                 Dali::SamplingMode::Type            samplingMode,
                                 UrlList&                            urlList,
                                 TextureManager::MaskingDataPointer& maskingData,
                                 ImageCache::FrameReadyObserver&     observer,
                                 uint32_t                            batchSize,
                                 uint32_t                            interval,
                                 bool                                preMultiplyOnLoad)
: ImageCache(textureManager, size, samplingMode, maskingData, observer, batchSize, interval, preMultiplyOnLoad),
  mImageUrls(urlList),
  mCurrentFrameIndex(FIRST_FRAME_INDEX)
{
  mReadyFlags.reserve(mImageUrls.size());
  mLoadObservers.reserve(mImageUrls.size());
}

FixedImageCache::~FixedImageCache()
{
  ClearCache();
}

TextureSet FixedImageCache::Frame(uint32_t frameIndex)
{
  TextureSet textureSet;
  if(frameIndex >= mImageUrls.size())
  {
    DALI_LOG_ERROR("Wrong frameIndex requested.\n");
    return textureSet;
  }

  mCurrentFrameIndex = frameIndex;

  bool batchRequested = false;

  // Make ensure that current frameIndex load requested.
  while(mReadyFlags.size() <= frameIndex)
  {
    batchRequested = true;
    LoadBatch();
  }

  // Request batch only 1 times for this function.
  if(!batchRequested && mReadyFlags.size() < mImageUrls.size())
  {
    LoadBatch();
  }

  if(IsFrameReady(mCurrentFrameIndex) && mLoadState != TextureManager::LoadState::LOAD_FAILED)
  {
    textureSet = GetTextureSet(mCurrentFrameIndex);
  }

  return textureSet;
}

TextureSet FixedImageCache::FirstFrame()
{
  TextureSet textureSet = Frame(FIRST_FRAME_INDEX);

  return textureSet;
}

uint32_t FixedImageCache::GetFrameInterval(uint32_t frameIndex) const
{
  return mInterval;
}

int32_t FixedImageCache::GetCurrentFrameIndex() const
{
  return static_cast<int32_t>(mCurrentFrameIndex);
}

int32_t FixedImageCache::GetTotalFrameCount() const
{
  return mImageUrls.size();
}

bool FixedImageCache::IsFrameReady(uint32_t frameIndex) const
{
  return ((mReadyFlags.size() > 0) && (mReadyFlags[frameIndex] == true));
}

void FixedImageCache::LoadBatch()
{
  // Try and load up to mBatchSize images, until the cache is filled.
  // Once the cache is filled, no more images are loaded.
  for(unsigned int i = 0; i < mBatchSize && mReadyFlags.size() < mImageUrls.size(); ++i)
  {
    uint32_t   frameIndex = mReadyFlags.size();
    VisualUrl& url        = mImageUrls[frameIndex].mUrl;

    mReadyFlags.push_back(false);
    auto requestObserver = std::make_shared<LoadRequestObserver>(*this, frameIndex);
    mLoadObservers.push_back(requestObserver);
    mLoadState = TextureManager::LoadState::LOADING;

    bool synchronousLoading = false;
    bool loadingStatus      = false;

    auto preMultiplyOnLoading = mPreMultiplyOnLoad ? TextureManager::MultiplyOnLoad::MULTIPLY_ON_LOAD
                                                   : TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;

    TextureManager::TextureId loadTextureId = TextureManager::INVALID_TEXTURE_ID;
    mTextureManager.LoadTexture(url, mDesiredSize, mSamplingMode, mMaskingData, synchronousLoading, loadTextureId, loadingStatus, requestObserver.get(), ENABLE_ORIENTATION_CORRECTION, TextureManager::ReloadPolicy::CACHED, preMultiplyOnLoading);
    mImageUrls[frameIndex].mTextureId = loadTextureId;
  }

  LOG_CACHE;
}

TextureSet FixedImageCache::GetTextureSet(uint32_t frameIndex) const
{
  TextureSet textureSet = mTextureManager.GetTextureSet(mImageUrls[frameIndex].mTextureId);
  return textureSet;
}

void FixedImageCache::MakeReady(bool wasReady, uint32_t frameIndex, bool preMultiplied)
{
  if(wasReady == false && IsFrameReady(frameIndex))
  {
    mObserver.FrameReady(GetTextureSet(frameIndex), mInterval, preMultiplied);
  }
}

void FixedImageCache::ClearCache()
{
  if(DALI_LIKELY(Dali::Adaptor::IsAvailable()))
  {
    for(std::size_t i = 0u; i < mImageUrls.size(); ++i)
    {
      mTextureManager.RequestRemove(mImageUrls[i].mTextureId, i < mLoadObservers.size() ? mLoadObservers[i].get() : nullptr);
      mImageUrls[i].mTextureId = TextureManager::INVALID_TEXTURE_ID;
    }
  }
  mReadyFlags.clear();
  mLoadObservers.clear();
  mLoadState = TextureManager::LoadState::NOT_STARTED;
  if(mMaskingData)
  {
    mMaskingData->mAlphaMaskId = TextureManager::INVALID_TEXTURE_ID;
  }
}

void FixedImageCache::OnLoadResult(LoadRequestObserver& requestObserver, uint32_t frameIndex, bool loadSuccess, TextureUploadObserver::TextureInformation textureInformation)
{
  DALI_LOG_INFO(gAnimImgLogFilter, Debug::Concise, "FixedImageCache::OnLoadResult(textureId:%d) start\n", textureInformation.textureId);
  LOG_CACHE;

  DALI_ASSERT_ALWAYS(frameIndex < mLoadObservers.size() && "Invalid frameIndex received in OnLoadResult");

  if(mLoadObservers[frameIndex].get() != &requestObserver)
  {
    return;
  }
  mLoadObservers[frameIndex].reset();

  if(loadSuccess)
  {
    mLoadState                        = TextureManager::LoadState::LOAD_FINISHED;
    bool wasCurrentFrameReady         = IsFrameReady(mCurrentFrameIndex);
    mImageUrls[frameIndex].mTextureId = textureInformation.textureId;
    mReadyFlags[frameIndex]           = true;
    MakeReady(wasCurrentFrameReady, mCurrentFrameIndex, TextureManager::IsAlphaPreMultiplied(textureInformation.textureSet));
  }
  else
  {
    mLoadState = TextureManager::LoadState::LOAD_FAILED;
    // preMultiplied should be false because broken image don't premultiply alpha on load
    mObserver.FrameReady(TextureSet(), 0, false);
  }
}

} //namespace Internal
} //namespace Toolkit
} //namespace DALI_NAMESPACE
