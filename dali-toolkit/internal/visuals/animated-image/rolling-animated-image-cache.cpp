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
#include <dali-toolkit/internal/visuals/animated-image/rolling-animated-image-cache.h>

// EXTERNAL HEADERS
#include <dali/public-api/common/dali-utility.h>

// INTERNAL HEADERS
#include <dali-toolkit/devel-api/image-loader/texture-manager.h>
#include <dali/integration-api/adaptor-framework/adaptor.h>
#include <dali/integration-api/debug.h>

#include <locale>
#include <utility>

namespace
{
#if defined(DEBUG_ENABLED)
Debug::Filter* gAnimImgLogFilter = Debug::Filter::New(Debug::NoLogging, false, "LOG_ANIMATED_IMAGE");

#define LOG_CACHE                                                              \
  if(gAnimImgLogFilter->IsEnabledFor(Debug::Concise))                          \
  {                                                                            \
    std::ostringstream oss;                                                    \
    oss.imbue(std::locale::classic());                                         \
    if(DALI_UNLIKELY(mBatchCancelled))                                         \
    {                                                                          \
      oss << "Batch cancelled." << std::endl;                                  \
    }                                                                          \
    else                                                                       \
    {                                                                          \
      oss << "Size:" << mQueue.Count() << " [ ";                               \
      for(std::size_t _i = 0; _i < mQueue.Count(); ++_i)                       \
      {                                                                        \
        oss << _i << "={ frm#: " << mQueue[_i].mFrameNumber << " tex: ";       \
        oss << GetTextureIdFromFrameIndex(mQueue[_i].mFrameNumber);            \
        oss << " observer:" << mQueue[_i].mLoadObserver.get() << "}, ";        \
      }                                                                        \
      oss << " ]" << std::endl;                                                \
    }                                                                          \
    DALI_LOG_INFO(gAnimImgLogFilter, Debug::Concise, "%s", oss.str().c_str()); \
  }
#else
#define LOG_CACHE
#endif

} // namespace

namespace DALI_NAMESPACE
{
namespace Toolkit
{
namespace Internal
{
namespace
{
static constexpr uint32_t SINGLE_IMAGE_COUNT = 1u;
static constexpr uint32_t FIRST_FRAME_INDEX  = 0u;
} // namespace

RollingAnimatedImageCache::RollingAnimatedImageCache(TextureManager&                    textureManager,
                                                     ImageDimensions                    size,
                                                     Dali::SamplingMode::Type           samplingMode,
                                                     AnimatedImageLoading&              animatedImageLoading,
                                                     TextureManager::MaskingDataPointer maskingData,
                                                     ImageCache::FrameReadyObserver&    observer,
                                                     uint16_t                           cacheSize,
                                                     uint16_t                           batchSize,
                                                     const Dali::WrapMode::Type&        wrapModeU,
                                                     const Dali::WrapMode::Type&        wrapModeV,
                                                     bool                               isSynchronousLoading,
                                                     bool                               preMultiplyOnLoad,
                                                     TextureManager::ReloadPolicy       reloadPolicy)
: ImageCache(textureManager, size, samplingMode, std::move(maskingData), observer, batchSize, 0u, preMultiplyOnLoad),
  mFirstFrameTextureId(TextureManager::INVALID_TEXTURE_ID),
  mTextureIds(),
  mImageUrl(animatedImageLoading.GetUrl()),
  mAnimatedImageLoading(animatedImageLoading),
  mFrameCount(SINGLE_IMAGE_COUNT),
  mCacheSize(cacheSize),
  mQueue(cacheSize),
  mReloadPolicy(reloadPolicy),
  mWrapModeU(wrapModeU),
  mWrapModeV(wrapModeV),
  mBatchCancelled(false),
  mIsSynchronousLoading(isSynchronousLoading)
{
  mIntervals.assign(mFrameCount, 0);
}

RollingAnimatedImageCache::~RollingAnimatedImageCache()
{
  ClearCache();
  mAnimatedImageLoading.Reset();
}

TextureSet RollingAnimatedImageCache::Frame(uint32_t frameIndex)
{
  bool popExist = false;
  while(!mQueue.IsEmpty() && mQueue.Front().mFrameNumber != frameIndex)
  {
    PopFrontCache();
    popExist = true;
  }

  mBatchCancelled = false;

  TextureSet textureSet;
  uint32_t   batchFrameIndex = frameIndex;
  // If we need to load new frame that are not stored in queue.
  // Load the frame synchronously.
  bool synchronouslyLoaded = false;
  if(mIsSynchronousLoading && mQueue.IsEmpty())
  {
    auto preMultiplyOnLoading = mPreMultiplyOnLoad ? TextureManager::MultiplyOnLoad::MULTIPLY_ON_LOAD
                                                   : TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;

    textureSet        = RequestFrameLoading(frameIndex, true, preMultiplyOnLoading);
    batchFrameIndex   = (frameIndex + 1) % mFrameCount;
    uint32_t interval = 0u;
    if(textureSet)
    {
      synchronouslyLoaded = true;
      interval            = mAnimatedImageLoading.GetFrameInterval(mQueue.Back().mFrameNumber);
    }
    MakeFrameReady(synchronouslyLoaded, textureSet, mAnimatedImageLoading.GetImageCount(), interval, TextureManager::IsAlphaPreMultiplied(textureSet));
  }

  if(popExist || mQueue.IsEmpty() || synchronouslyLoaded)
  {
    // If the frame of frameIndex was already loaded, load batch from the last frame of queue
    if(!mQueue.IsEmpty())
    {
      if(!mLoadWaitingQueue.empty())
      {
        batchFrameIndex = (mLoadWaitingQueue.back() + 1) % mFrameCount;
      }
      else
      {
        batchFrameIndex = (mQueue.Back().mFrameNumber + 1) % mFrameCount;
      }
    }
    else
    {
      // If the request is for the first frame or a jumped frame(JUMP_TO) remove current waiting queue.
      mLoadWaitingQueue.clear();
      // If the queue is empty, and the frame of frameIndex is not loaded synchronously. load batch from the frame of frameIndex
      if(!textureSet)
      {
        batchFrameIndex = frameIndex;
      }
    }
    LoadBatch(batchFrameIndex);
  }

  if(!textureSet && mLoadState != TextureManager::LoadState::LOAD_FAILED && IsFrontReady() == true)
  {
    textureSet = GetFrontTextureSet();
  }

  return textureSet;
}

TextureSet RollingAnimatedImageCache::FirstFrame()
{
  TextureSet textureSet = Frame(FIRST_FRAME_INDEX);
  return textureSet;
}

uint32_t RollingAnimatedImageCache::GetFrameInterval(uint32_t frameIndex) const
{
  if(static_cast<std::size_t>(frameIndex) >= mIntervals.size())
  {
    return 0u;
  }
  return mIntervals[frameIndex];
}

int32_t RollingAnimatedImageCache::GetCurrentFrameIndex() const
{
  if(mQueue.IsEmpty())
  {
    return -1;
  }
  return mQueue.Front().mFrameNumber;
}

int32_t RollingAnimatedImageCache::GetTotalFrameCount() const
{
  return mFrameCount;
}

bool RollingAnimatedImageCache::IsFrontReady() const
{
  return (!mQueue.IsEmpty() && mQueue.Front().mReady);
}

TextureSet RollingAnimatedImageCache::RequestFrameLoading(uint32_t frameIndex)
{
  auto preMultiplyOnLoading = mPreMultiplyOnLoad ? TextureManager::MultiplyOnLoad::MULTIPLY_ON_LOAD
                                                 : TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;

  return RequestFrameLoading(frameIndex, false, preMultiplyOnLoading);
}

TextureSet RollingAnimatedImageCache::RequestFrameLoading(uint32_t frameIndex, bool synchronousLoading, TextureManager::MultiplyOnLoad preMultiplyOnLoading)
{
  ImageFrame imageFrame;
  imageFrame.mFrameNumber  = frameIndex;
  imageFrame.mReady        = false;
  imageFrame.mLoadObserver = std::make_shared<LoadRequestObserver>(*this, weak_from_this(), frameIndex);

  mQueue.PushBack(imageFrame);

  mLoadState = TextureManager::LoadState::LOADING;

  TextureSet textureSet = mTextureManager.LoadAnimatedImageTexture(mImageUrl,
                                                                   mAnimatedImageLoading,
                                                                   frameIndex,
                                                                   GetTextureIdReference(frameIndex),
                                                                   mMaskingData,
                                                                   mDesiredSize,
                                                                   mSamplingMode,
                                                                   synchronousLoading,
                                                                   imageFrame.mLoadObserver.get(),
                                                                   preMultiplyOnLoading,
                                                                   mReloadPolicy);
  mReloadPolicy         = TextureManager::ReloadPolicy::CACHED;
  if(textureSet && (mWrapModeU != Dali::WrapMode::DEFAULT || mWrapModeV != Dali::WrapMode::DEFAULT))
  {
    Sampler sampler = Sampler::New();
    sampler.SetWrapMode(mWrapModeU, mWrapModeV);
    textureSet.SetSampler(0u, sampler);
  }

  return textureSet;
}

void RollingAnimatedImageCache::LoadBatch(uint32_t frameIndex)
{
  // Try and load up to mBatchSize images, until the cache is filled.
  // Once the cache is filled, as frames progress, the old frame is
  // removed, and another frame is loaded
  uint32_t minimumSize = Min(mCacheSize, mFrameCount);
  for(uint32_t i = 0; i < mBatchSize && DALI_LIKELY(!mBatchCancelled) && (mQueue.Count() + mLoadWaitingQueue.size()) < static_cast<std::size_t>(minimumSize); ++i)
  {
    if(mLoadState != TextureManager::LoadState::LOADING)
    {
      RequestFrameLoading(frameIndex);
    }
    else
    {
      mLoadWaitingQueue.push_back(frameIndex);
    }

    frameIndex++;
    frameIndex %= mFrameCount;
  }

  LOG_CACHE;
}

TextureSet RollingAnimatedImageCache::GetFrontTextureSet() const
{
  DALI_LOG_INFO(gAnimImgLogFilter, Debug::Concise, "RollingAnimatedImageCache::GetFrontTextureSet() FrameNumber:%d\n", mQueue[0].mFrameNumber);

  TextureManager::TextureId textureId  = GetCachedTextureId(0);
  TextureSet                textureSet = mTextureManager.GetTextureSet(textureId);
  if(textureSet && (mWrapModeU != Dali::WrapMode::DEFAULT || mWrapModeV != Dali::WrapMode::DEFAULT))
  {
    Sampler sampler = Sampler::New();
    sampler.SetWrapMode(mWrapModeU, mWrapModeV);
    textureSet.SetSampler(0u, sampler);
  }
  return textureSet;
}

TextureManager::TextureId RollingAnimatedImageCache::GetCachedTextureId(int index) const
{
  return GetTextureIdFromFrameIndex(mQueue[index].mFrameNumber);
}

void RollingAnimatedImageCache::PopFrontCache()
{
  auto requestObserver = mQueue.Front().mLoadObserver;
  mQueue.Front().mLoadObserver.reset(); ///< PopFront() did not call destructor of ImageFrame. LoadRequestObserver manually.
  ImageFrame imageFrame = mQueue.PopFront();

  mTextureManager.RequestRemove(GetTextureIdReference(imageFrame.mFrameNumber), requestObserver.get());
  GetTextureIdReference(imageFrame.mFrameNumber) = TextureManager::INVALID_TEXTURE_ID;

  if(mMaskingData && mMaskingData->mAlphaMaskId != TextureManager::INVALID_TEXTURE_ID)
  {
    if(mQueue.IsEmpty())
    {
      mMaskingData->mAlphaMaskId = TextureManager::INVALID_TEXTURE_ID;
    }
  }
}

void RollingAnimatedImageCache::ClearCache()
{
  mBatchCancelled = true;
  if(DALI_LIKELY(Dali::Adaptor::IsAvailable()))
  {
    while(!mQueue.IsEmpty())
    {
      PopFrontCache();
    }
  }
  mLoadWaitingQueue.clear();
  mLoadState = TextureManager::LoadState::NOT_STARTED;
}

void RollingAnimatedImageCache::MakeFrameReady(bool loadSuccess, TextureSet textureSet, uint32_t frameCount, uint32_t interval, bool preMultiplied)
{
  if(!loadSuccess || DALI_UNLIKELY(frameCount == 0u))
  {
    mLoadState = TextureManager::LoadState::LOAD_FAILED;
    // preMultiplied should be false because broken image don't premultiply alpha on load
    mObserver.FrameReady(TextureSet(), 0, false);
  }
  else
  {
    mLoadState = TextureManager::LoadState::LOAD_FINISHED;

    // Reset size of Queue according to the real frame count.
    if(mFrameCount != frameCount)
    {
      mFrameCount = frameCount;
      DALI_ASSERT_DEBUG(mFrameCount > 0u && "Frame count must be greater than 0");
      mTextureIds.resize(mFrameCount - 1u, TextureManager::INVALID_TEXTURE_ID);
      mIntervals.assign(mFrameCount, 0u);
    }

    bool frontFrameReady = IsFrontReady();
    // Because only one frame is on loading and the others are in mLoadWaitingQueue,
    // mQueue.Back() is always the frame currently loaded.
    mQueue.Back().mReady                   = true;
    mIntervals[mQueue.Back().mFrameNumber] = interval;
    // Check whether currently loaded frame is front of queue or not.
    // If it is, notify frame ready to observer.
    if(frontFrameReady == false && IsFrontReady())
    {
      mObserver.FrameReady(textureSet, interval, preMultiplied);
    }
  }
}

void RollingAnimatedImageCache::OnLoadResult(LoadRequestObserver& requestObserver, uint32_t frameIndex, bool loadSuccess, TextureUploadObserver::TextureInformation textureInformation)
{
  DALI_LOG_INFO(gAnimImgLogFilter, Debug::Concise, "RollingAnimatedImageCache::OnLoadResult(textureId:%d, observer:%p, frameIndex:%d, loadSuccess:%d) start\n", textureInformation.textureId, &requestObserver, frameIndex, loadSuccess);
  LOG_CACHE;

  if(DALI_UNLIKELY(mBatchCancelled))
  {
    DALI_LOG_INFO(gAnimImgLogFilter, Debug::Concise, "RollingAnimatedImageCache::OnLoadResult() batch cancelled\n");
    return;
  }

  bool requestFound = false;
  for(std::size_t i = 0; i < mQueue.Count(); ++i)
  {
    if(mQueue[i].mFrameNumber == frameIndex)
    {
      if(DALI_LIKELY(mQueue[i].mLoadObserver.get() == &requestObserver))
      {
        mQueue[i].mLoadObserver.reset();
        requestFound = true;
        break;
      }
      else
      {
        DALI_LOG_INFO(gAnimImgLogFilter, Debug::Concise, "RollingAnimatedImageCache::OnLoadResult() Observer mismatched (has : %p but caller : %p)\n", mQueue[i].mLoadObserver.get(), &requestObserver);
      }
    }
  }
  if(!requestFound)
  {
    DALI_LOG_INFO(gAnimImgLogFilter, Debug::Concise, "RollingAnimatedImageCache::OnLoadResult() Observer mismatched\n");
    return;
  }

  if(textureInformation.textureSet && (mWrapModeU != Dali::WrapMode::DEFAULT || mWrapModeV != Dali::WrapMode::DEFAULT))
  {
    Sampler sampler = Sampler::New();
    sampler.SetWrapMode(mWrapModeU, mWrapModeV);
    textureInformation.textureSet.SetSampler(0u, sampler);
  }

  MakeFrameReady(loadSuccess, textureInformation.textureSet, textureInformation.frameCount, textureInformation.interval, TextureManager::IsAlphaPreMultiplied(textureInformation.textureSet));

  // TODO : We need to remove some below logics, since user can remove Visual during ResourceReady callback.

  if(loadSuccess && DALI_LIKELY(!mBatchCancelled))
  {
    // The frames of a single animated image can not be loaded parallelly.
    // Therefore, a frame is now loading, other orders are waiting.
    // And, after the frame is loaded, requests load of next order.
    if(!mLoadWaitingQueue.empty())
    {
      uint32_t loadingIndex = mLoadWaitingQueue.front();
      mLoadWaitingQueue.erase(mLoadWaitingQueue.begin());
      RequestFrameLoading(loadingIndex);
    }
    else if(mQueue.Count() == 1u && textureInformation.frameCount > SINGLE_IMAGE_COUNT)
    {
      // There is only an image in queue and no waiting queue.
      // Request to load batch once again.
      uint32_t batchFrameIndex = 0u;
      if(!mLoadWaitingQueue.empty())
      {
        batchFrameIndex = (mLoadWaitingQueue.back() + 1) % mFrameCount;
      }
      else
      {
        batchFrameIndex = (mQueue.Back().mFrameNumber + 1) % mFrameCount;
      }
      LoadBatch(batchFrameIndex);
    }
  }

  LOG_CACHE;
}

} //namespace Internal
} //namespace Toolkit
} //namespace DALI_NAMESPACE
