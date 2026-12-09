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
#include <dali-toolkit/internal/visuals/animated-image/animated-image-visual.h>

// EXTERNAL INCLUDES
#include <dali/devel-api/adaptor-framework/image-loading-devel.h>
#include <dali/integration-api/adaptor-framework/adaptor.h>
#include <dali/integration-api/debug.h>
#include <dali/integration-api/rendering/decorated-visual-renderer.h>
#include <dali/integration-api/string-utils.h>
#include <dali/public-api/common/dali-utility.h>
#include <memory>
#include <utility>

using Dali::Integration::ToDaliStringView;

// INTERNAL INCLUDES
#include <dali-toolkit/devel-api/image-loader/texture-manager.h>
#include <dali-toolkit/devel-api/visuals/animated-image-visual-signals-devel.h>
#include <dali-toolkit/devel-api/visuals/image-visual-properties-devel.h>
#include <dali-toolkit/internal/visuals/animated-image/fixed-image-cache.h>
#include <dali-toolkit/internal/visuals/animated-image/rolling-animated-image-cache.h>
#include <dali-toolkit/internal/visuals/animated-image/rolling-image-cache.h>
#include <dali-toolkit/internal/visuals/image/image-visual-shader-factory.h>
#include <dali-toolkit/internal/visuals/image/image-visual-shader-feature-builder.h>
#include <dali-toolkit/internal/visuals/visual-base-data-impl.h>
#include <dali-toolkit/internal/visuals/visual-factory-cache.h>
#include <dali-toolkit/internal/visuals/visual-factory-impl.h>
#include <dali-toolkit/internal/visuals/visual-string-constants.h>
#include <dali-toolkit/public-api/visuals/image-visual-properties.h>
#include <dali-toolkit/public-api/visuals/visual-properties.h>

namespace DALI_NAMESPACE
{
namespace Toolkit
{
namespace Internal
{
namespace
{
// sampling modes
DALI_ENUM_TO_STRING_TABLE_BEGIN(SAMPLING_MODE)
  DALI_ENUM_TO_STRING_WITH_SCOPE(Dali::SamplingMode, BOX)
  DALI_ENUM_TO_STRING_WITH_SCOPE(Dali::SamplingMode, NEAREST)
  DALI_ENUM_TO_STRING_WITH_SCOPE(Dali::SamplingMode, LINEAR)
  DALI_ENUM_TO_STRING_WITH_SCOPE(Dali::SamplingMode, BOX_THEN_NEAREST)
  DALI_ENUM_TO_STRING_WITH_SCOPE(Dali::SamplingMode, BOX_THEN_LINEAR)
  DALI_ENUM_TO_STRING_WITH_SCOPE(Dali::SamplingMode, NO_FILTER)
  DALI_ENUM_TO_STRING_WITH_SCOPE(Dali::SamplingMode, DONT_CARE)
  DALI_ENUM_TO_STRING_WITH_SCOPE(Dali::SamplingMode, LANCZOS)
  DALI_ENUM_TO_STRING_WITH_SCOPE(Dali::SamplingMode, BOX_THEN_LANCZOS)
  DALI_ENUM_TO_STRING_WITH_SCOPE(Dali::SamplingMode, DEFAULT)
DALI_ENUM_TO_STRING_TABLE_END(SAMPLING_MODE)

// stop behavior
DALI_ENUM_TO_STRING_TABLE_BEGIN(STOP_BEHAVIOR)
  DALI_ENUM_TO_STRING_WITH_SCOPE(Dali::Toolkit::DevelImageVisual::StopBehavior, CURRENT_FRAME)
  DALI_ENUM_TO_STRING_WITH_SCOPE(Dali::Toolkit::DevelImageVisual::StopBehavior, FIRST_FRAME)
  DALI_ENUM_TO_STRING_WITH_SCOPE(Dali::Toolkit::DevelImageVisual::StopBehavior, LAST_FRAME)
DALI_ENUM_TO_STRING_TABLE_END(STOP_BEHAVIOR)

// wrap modes
DALI_ENUM_TO_STRING_TABLE_BEGIN(WRAP_MODE)
  DALI_ENUM_TO_STRING_WITH_SCOPE(Dali::WrapMode, DEFAULT)
  DALI_ENUM_TO_STRING_WITH_SCOPE(Dali::WrapMode, CLAMP_TO_EDGE)
  DALI_ENUM_TO_STRING_WITH_SCOPE(Dali::WrapMode, REPEAT)
  DALI_ENUM_TO_STRING_WITH_SCOPE(Dali::WrapMode, MIRRORED_REPEAT)
DALI_ENUM_TO_STRING_TABLE_END(WRAP_MODE)

// load policies
DALI_ENUM_TO_STRING_TABLE_BEGIN(LOAD_POLICY)
  DALI_ENUM_TO_STRING_WITH_SCOPE(Dali::Toolkit::ImageVisual::LoadPolicy, IMMEDIATE)
  DALI_ENUM_TO_STRING_WITH_SCOPE(Dali::Toolkit::ImageVisual::LoadPolicy, ATTACHED)
DALI_ENUM_TO_STRING_TABLE_END(LOAD_POLICY)

// release policies
DALI_ENUM_TO_STRING_TABLE_BEGIN(RELEASE_POLICY)
  DALI_ENUM_TO_STRING_WITH_SCOPE(Dali::Toolkit::ImageVisual::ReleasePolicy, DETACHED)
  DALI_ENUM_TO_STRING_WITH_SCOPE(Dali::Toolkit::ImageVisual::ReleasePolicy, DESTROYED)
  DALI_ENUM_TO_STRING_WITH_SCOPE(Dali::Toolkit::ImageVisual::ReleasePolicy, NEVER)
DALI_ENUM_TO_STRING_TABLE_END(RELEASE_POLICY)

static constexpr uint32_t SINGLE_IMAGE_COUNT = 1u;
static constexpr uint32_t FIRST_FRAME_INDEX  = 0u;
static constexpr uint16_t MINIMUM_CACHESIZE  = 1;
static constexpr Vector4  FULL_TEXTURE_RECT(0.f, 0.f, 1.f, 1.f);
static constexpr auto     LOOP_FOREVER = -1;
static constexpr auto     FIRST_LOOP   = 0u;

constexpr float MINIMUM_FRAME_SPEED_FACTOR(0.01f);
constexpr float MAXIMUM_FRAME_SPEED_FACTOR(100.0f);

constexpr float ALPHA_VALUE_PREMULTIPLIED(1.0f);

constexpr uint32_t TEXTURE_COUNT_FOR_GPU_ALPHA_MASK = 2u;
constexpr uint32_t TEXTURE_COUNT_FOR_GPU_YUV_TO_RGB = 3u;

struct NameIndexMatch
{
  const char* const name;
  Property::Index   index;
};

const NameIndexMatch NAME_INDEX_MATCH_TABLE[] =
  {
    {IMAGE_FITTING_MODE, Toolkit::ImageVisual::Property::FITTING_MODE},
    {IMAGE_SAMPLING_MODE, Toolkit::ImageVisual::Property::SAMPLING_MODE},
    {IMAGE_DESIRED_WIDTH, Toolkit::ImageVisual::Property::DESIRED_WIDTH},
    {IMAGE_DESIRED_HEIGHT, Toolkit::ImageVisual::Property::DESIRED_HEIGHT},
    {PIXEL_AREA_UNIFORM_NAME, Toolkit::ImageVisual::Property::PIXEL_AREA},
    {IMAGE_WRAP_MODE_U, Toolkit::ImageVisual::Property::WRAP_MODE_U},
    {IMAGE_WRAP_MODE_V, Toolkit::ImageVisual::Property::WRAP_MODE_V},
    {SYNCHRONOUS_LOADING, Toolkit::ImageVisual::Property::SYNCHRONOUS_LOADING},
    {BATCH_SIZE_NAME, Toolkit::ImageVisual::Property::BATCH_SIZE},
    {CACHE_SIZE_NAME, Toolkit::ImageVisual::Property::CACHE_SIZE},
    {FRAME_DELAY_NAME, Toolkit::ImageVisual::Property::FRAME_DELAY},
    {ALPHA_MASK_URL, Toolkit::ImageVisual::Property::ALPHA_MASK_URL},
    {MASK_CONTENT_SCALE_NAME, Toolkit::ImageVisual::Property::MASK_CONTENT_SCALE},
    {CROP_TO_MASK_NAME, Toolkit::ImageVisual::Property::CROP_TO_MASK},
    {MASKING_TYPE_NAME, Toolkit::DevelImageVisual::Property::MASKING_TYPE},
    {ENABLE_BROKEN_IMAGE, Toolkit::DevelImageVisual::Property::ENABLE_BROKEN_IMAGE},
    {LOAD_POLICY_NAME, Toolkit::ImageVisual::Property::LOAD_POLICY},
    {RELEASE_POLICY_NAME, Toolkit::ImageVisual::Property::RELEASE_POLICY},
    {LOOP_COUNT_NAME, Toolkit::DevelImageVisual::Property::LOOP_COUNT},
    {STOP_BEHAVIOR_NAME, Toolkit::DevelImageVisual::Property::STOP_BEHAVIOR},
    {FRAME_SPEED_FACTOR, Toolkit::DevelImageVisual::Property::FRAME_SPEED_FACTOR},
    {SYNCHRONOUS_SIZING, Toolkit::DevelImageVisual::Property::SYNCHRONOUS_SIZING},
};
const int NAME_INDEX_MATCH_TABLE_SIZE = sizeof(NAME_INDEX_MATCH_TABLE) / sizeof(NAME_INDEX_MATCH_TABLE[0]);

#if defined(DEBUG_ENABLED)
Debug::Filter* gAnimImgLogFilter = Debug::Filter::New(Debug::NoLogging, false, "LOG_ANIMATED_IMAGE");
#endif

/**
 * @brief Safety method to calculate interval with speed factor.
 */
template<typename T>
inline uint32_t CalculateInterval(const T interval, const float frameSpeedFactor)
{
  return DALI_LIKELY(Dali::Equals(frameSpeedFactor, 1.0f)) ? static_cast<uint32_t>(interval) : static_cast<uint32_t>(static_cast<float>(interval) / (frameSpeedFactor));
}
} // namespace

/**
 * Multi-image  Flow of execution
 *
 *   | New
 *   |   DoSetProperties()
 *   |   OnInitialize()
 *   |     CreateImageCache()
 *   |
 *   | DoSetOnScene()
 *   |   PrepareTextureSet()
 *   |     cache->FirstFrame()
 *   |
 *   | FrameReady(textureSet)
 *   |   StartFirstFrame:
 *   |     actor.AddRenderer
 *   |     start timer
 *   |   mRenderer.SetTextures(textureSet)
 *   |
 *   | Timer ticks
 *   |   DisplayNextFrame()
 *   |     if front frame is ready,
 *   |       mRenderer.SetTextures( front frame's texture )
 *   |     else
 *   |       Waiting for frame ready.
 *   |
 *   | FrameReady(textureSet)
 *   |   mRenderer.SetTextures(textureSet)
 *   V
 *  Time
 */

AnimatedImageVisualPtr AnimatedImageVisual::New(VisualFactoryCache& factoryCache, ImageVisualShaderFactory& shaderFactory, const VisualUrl& imageUrl, const Property::Map& properties)
{
  AnimatedImageVisualPtr visual(new AnimatedImageVisual(factoryCache, shaderFactory, ImageDimensions()));
  visual->InitializeAnimatedImage(imageUrl);
  visual->SetProperties(properties);

  visual->Initialize();

  return visual;
}

AnimatedImageVisualPtr AnimatedImageVisual::New(VisualFactoryCache& factoryCache, ImageVisualShaderFactory& shaderFactory, const Property::Array& imageUrls, const Property::Map& properties)
{
  AnimatedImageVisualPtr visual(new AnimatedImageVisual(factoryCache, shaderFactory, ImageDimensions()));
  visual->mImageUrls = new ImageCache::UrlList();
  visual->mImageUrls->reserve(imageUrls.Count());

  for(unsigned int i = 0; i < imageUrls.Count(); ++i)
  {
    VisualUrl url = Dali::Integration::ToStdString(imageUrls[i]);
    if(DALI_LIKELY(Dali::Adaptor::IsAvailable()))
    {
      // Increase reference count of External Resources :
      // EncodedImageBuffer or ExternalTextures.
      // Reference count will be decreased at destructor of the visual.
      url.IncreaseExternalResourceReference(factoryCache.GetTextureManager());
    }
    visual->mImageUrls->push_back(std::move(url));
  }
  visual->mFrameCount = imageUrls.Count();
  visual->SetProperties(properties);

  visual->Initialize();

  return visual;
}

AnimatedImageVisualPtr AnimatedImageVisual::New(VisualFactoryCache& factoryCache, ImageVisualShaderFactory& shaderFactory, const VisualUrl& imageUrl, ImageDimensions size)
{
  AnimatedImageVisualPtr visual(new AnimatedImageVisual(factoryCache, shaderFactory, size));
  visual->InitializeAnimatedImage(imageUrl);

  visual->Initialize();

  return visual;
}

void AnimatedImageVisual::InitializeAnimatedImage(const VisualUrl& imageUrl)
{
  mImageUrl             = imageUrl;
  mAnimatedImageLoading = AnimatedImageLoading::New(imageUrl.GetUrl(), imageUrl.IsLocalResource());

  // If we fail to load the animated image, we will try to load as a normal image.
  if(!mAnimatedImageLoading)
  {
    mImageUrls = new ImageCache::UrlList();
    mImageUrls->reserve(SINGLE_IMAGE_COUNT);

    for(unsigned int i = 0; i < SINGLE_IMAGE_COUNT; ++i)
    {
      VisualUrl url = imageUrl;
      if(DALI_LIKELY(Dali::Adaptor::IsAvailable()))
      {
        // Increase reference count of External Resources :
        // EncodedImageBuffer or ExternalTextures.
        // Reference count will be decreased at destructor of the visual.
        url.IncreaseExternalResourceReference(mFactoryCache.GetTextureManager());
      }
      mImageUrls->push_back(std::move(url));
    }
    mFrameCount = SINGLE_IMAGE_COUNT;
  }
}

void AnimatedImageVisual::CreateImageCache(TextureManager::ReloadPolicy reloadPolicy)
{
  DALI_LOG_INFO(gAnimImgLogFilter, Debug::Concise, "AnimatedImageVisual::CreateImageCache()  batchSize:%d  cacheSize:%d\n", mBatchSize, mCacheSize);

  TextureManager& textureManager = mFactoryCache.GetTextureManager();

  const auto& desiredSize  = (mUseSynchronousSizing && reloadPolicy == TextureManager::ReloadPolicy::FORCED) ? mLastRequiredSize : mDesiredSize;
  const auto  samplingMode = static_cast<Dali::SamplingMode::Type>(mSamplingMode);

  if(mAnimatedImageLoading)
  {
    const auto wrapModeU = static_cast<Dali::WrapMode::Type>(mWrapModeU);
    const auto wrapModeV = static_cast<Dali::WrapMode::Type>(mWrapModeV);
    mImageCache          = std::make_shared<RollingAnimatedImageCache>(textureManager, desiredSize, samplingMode, mAnimatedImageLoading, std::move(GetMaskingDataOwner()), *this, mCacheSize, mBatchSize, wrapModeU, wrapModeV, IsSynchronousLoadingRequired(), IsPreMultipliedAlphaEnabled(), reloadPolicy);
  }
  else if(mImageUrls)
  {
    // Ensure the batch size and cache size are no bigger than the number of URLs,
    // and that the cache is at least as big as the batch size.
    uint16_t numUrls   = static_cast<uint16_t>(mImageUrls->size());
    uint16_t batchSize = Max(Min(mBatchSize, numUrls), MINIMUM_CACHESIZE);
    uint16_t cacheSize = Max(Min(Max(batchSize, mCacheSize), numUrls), MINIMUM_CACHESIZE);

    if(cacheSize < numUrls)
    {
      mImageCache = std::make_shared<RollingImageCache>(textureManager, desiredSize, samplingMode, *mImageUrls, std::move(GetMaskingDataOwner()), *this, cacheSize, batchSize, mFrameDelay, IsPreMultipliedAlphaEnabled(), reloadPolicy);
    }
    else
    {
      mImageCache = std::make_shared<FixedImageCache>(textureManager, desiredSize, samplingMode, *mImageUrls, std::move(GetMaskingDataOwner()), *this, batchSize, mFrameDelay, IsPreMultipliedAlphaEnabled(), reloadPolicy);
    }
  }

  if(DALI_UNLIKELY(!mImageCache))
  {
    DALI_LOG_ERROR("mImageCache is null\n");
  }
  else
  {
    mLastRequiredSize = desiredSize;
  }
}

AnimatedImageVisual::AnimatedImageVisual(VisualFactoryCache& factoryCache, ImageVisualShaderFactory& shaderFactory, ImageDimensions desiredSize)
: Visual::Base(factoryCache, Visual::FittingMode::DONT_CARE, Toolkit::Visual::ANIMATED_IMAGE, Visual::DECORATION_CORNER_RADIUS | Visual::DECORATION_BORDERLINE),
  mFrameDelayTimer(),
  mPlacementActor(),
  mImageVisualShaderFactory(shaderFactory),
  mNativeTexture(),
  mPixelArea(FULL_TEXTURE_RECT),
  mPixelAreaIndex(Property::INVALID_INDEX),
  mPreMultipliedAlphaIndex(Property::INVALID_INDEX),
  mImageUrl(),
  mAnimatedImageLoading(),
  mFrameIndexForJumpTo(0),
  mCurrentFrameIndex(FIRST_FRAME_INDEX),
  mImageUrls(nullptr),
  mImageCache(),
  mCacheSize(2),
  mBatchSize(2),
  mFrameDelay(100),
  mLoopCount(LOOP_FOREVER),
  mCurrentLoopIndex(FIRST_LOOP),
  mLoadPolicy(Toolkit::ImageVisual::LoadPolicy::ATTACHED),
  mReleasePolicy(Toolkit::ImageVisual::ReleasePolicy::DETACHED),
  mPendingMaskingData(),
  mDesiredSize(desiredSize),
  mFrameSpeedFactor(1.0f),
  mFrameCount(0),
  mImageSize(),
  mActionStatus(DevelAnimatedImageVisual::Action::PLAY),
  mWrapModeU(WrapMode::DEFAULT),
  mWrapModeV(WrapMode::DEFAULT),
  mStopBehavior(DevelImageVisual::StopBehavior::CURRENT_FRAME),
  mSamplingMode(SamplingMode::BOX_THEN_LINEAR),
  mStartFirstFrame(false),
  mIsJumpTo(false),
  mPreMultiplyAlphaOnLoad(mFactoryCache.GetPreMultiplyOnLoad()),
  mNeedYuvToRgb(false),
  mNeedYuva(false),
  mEnableBrokenImage(true),
  mRendererAdded(false),
  mUseBrokenImageRenderer(false),
  mUseSynchronousSizing(false)
{
  SetTexturePreMultiplied(mPreMultiplyAlphaOnLoad);
}

AnimatedImageVisual::~AnimatedImageVisual()
{
  if(DALI_LIKELY(mImageCache))
  {
    // AnimatedImageVisual destroyed so remove texture unless ReleasePolicy is set to never release
    // If this is animated image, clear cache always.
    // Else if this is single frame image, this is affected be release policy.
    if(mFrameCount > SINGLE_IMAGE_COUNT || mReleasePolicy != Toolkit::ImageVisual::ReleasePolicy::NEVER)
    {
      mImageCache->ClearCache();
    }
  }

  if(DALI_LIKELY(Dali::Adaptor::IsAvailable()))
  {
    TextureManager& textureManager = mFactoryCache.GetTextureManager();

    if(mImageUrls != nullptr && !mImageUrls->empty())
    {
      for(const auto& imageUrl : *mImageUrls)
      {
        imageUrl.DecreaseExternalResourceReference(textureManager);
      }
    }

    ImageCache::ReleaseMaskingData(textureManager, mPendingMaskingData);
  }
  mImageCache.reset();
  delete mImageUrls;
}

void AnimatedImageVisual::GetNaturalSize(Vector2& naturalSize)
{
  if(mUseSynchronousSizing && (mLastRequiredSize.GetWidth() > 0 && mLastRequiredSize.GetHeight() > 0))
  {
    if(mImpl->mRenderer)
    {
      auto textureSet = mImpl->mRenderer.GetTextures();
      if(textureSet && textureSet.GetTextureCount())
      {
        auto texture = textureSet.GetTexture(0);
        if(texture)
        {
          if(mImageSize != ImageDimensions(0, 0))
          {
            naturalSize.x = mImageSize.GetWidth();
            naturalSize.y = mImageSize.GetHeight();
            return;
          }
        }
      }
    }

    naturalSize.x = mLastRequiredSize.GetWidth();
    naturalSize.y = mLastRequiredSize.GetHeight();
    return;
  }
  else if(mDesiredSize.GetWidth() > 0 && mDesiredSize.GetHeight() > 0)
  {
    if(mImpl->mRenderer)
    {
      auto textureSet = mImpl->mRenderer.GetTextures();
      if(textureSet && textureSet.GetTextureCount())
      {
        auto texture = textureSet.GetTexture(0);
        if(texture)
        {
          Dali::Vector2 textureSize;
          textureSize.x = texture.GetWidth();
          textureSize.y = texture.GetHeight();
          if(textureSize != Vector2::ZERO)
          {
            naturalSize = textureSize;
            return;
          }
        }
      }
    }

    naturalSize.x = mDesiredSize.GetWidth();
    naturalSize.y = mDesiredSize.GetHeight();
    return;
  }

  naturalSize = Vector2::ZERO;
  if(mImageSize.GetWidth() == 0 && mImageSize.GetHeight() == 0)
  {
    const auto& maskingData = GetMaskingDataOwner();
    if(maskingData && maskingData->mAlphaMaskUrl.IsValid() &&
       maskingData->mCropToMask)
    {
      ImageDimensions dimensions = Dali::GetClosestImageSize(maskingData->mAlphaMaskUrl.GetUrl());
      if(dimensions != ImageDimensions(0, 0))
      {
        mImageSize    = dimensions;
        naturalSize.x = dimensions.GetWidth();
        naturalSize.y = dimensions.GetHeight();
        return;
      }
    }

    if(mImageUrl.IsValid() && mAnimatedImageLoading)
    {
      mImageSize = mAnimatedImageLoading.GetImageSize();
    }
    else if(mImageUrls && mImageUrls->size() > 0)
    {
      mImageSize = Dali::GetClosestImageSize((*mImageUrls)[0].GetUrl());
    }
  }

  naturalSize.width  = mImageSize.GetWidth();
  naturalSize.height = mImageSize.GetHeight();
}

void AnimatedImageVisual::DoCreatePropertyMap(Property::Map& map) const
{
  map.Clear();
  const auto& maskingData = GetMaskingDataOwner();

  bool sync = IsSynchronousLoadingRequired();
  map.Insert(Toolkit::ImageVisual::Property::SYNCHRONOUS_LOADING, sync);

  map.Insert(Toolkit::Visual::Property::TYPE, Toolkit::Visual::ANIMATED_IMAGE);

  if(mImageUrl.IsValid())
  {
    map.Insert(Toolkit::ImageVisual::Property::URL, Property::Value(Dali::Integration::ToDaliStringView(mImageUrl.GetUrl())));
  }
  if(mImageUrls != nullptr && !mImageUrls->empty())
  {
    Property::Array urls;
    for(std::size_t i = 0u; i < mImageUrls->size(); ++i)
    {
      urls.Add(Property::Value(Dali::Integration::ToDaliStringView((*mImageUrls)[i].GetUrl())));
    }
    Property::Value value(const_cast<Property::Array&>(urls));
    map.Insert(Toolkit::ImageVisual::Property::URL, value);
  }

  if(mImpl->mRenderer && mPixelAreaIndex != Property::INVALID_INDEX)
  {
    // Update values from Renderer
    Vector4 pixelArea = mImpl->mRenderer.GetProperty<Vector4>(mPixelAreaIndex);
    map.Insert(Toolkit::ImageVisual::Property::PIXEL_AREA, pixelArea);
  }
  else
  {
    map.Insert(Toolkit::ImageVisual::Property::PIXEL_AREA, mPixelArea);
  }

  map.Insert(Toolkit::ImageVisual::Property::WRAP_MODE_U, mWrapModeU);
  map.Insert(Toolkit::ImageVisual::Property::WRAP_MODE_V, mWrapModeV);

  map.Insert(Toolkit::ImageVisual::Property::BATCH_SIZE, static_cast<int>(mBatchSize));
  map.Insert(Toolkit::ImageVisual::Property::CACHE_SIZE, static_cast<int>(mCacheSize));
  map.Insert(Toolkit::ImageVisual::Property::FRAME_DELAY, static_cast<int>(mFrameDelay));
  map.Insert(Toolkit::DevelImageVisual::Property::LOOP_COUNT, static_cast<int>(mLoopCount));
  map.Insert(Toolkit::DevelImageVisual::Property::CURRENT_FRAME_NUMBER, (mImageCache) ? static_cast<int32_t>(mImageCache->GetCurrentFrameIndex()) : -1);

  // This returns -1 until the loading is finished.
  auto frameCount = int32_t(mFrameCount);
  if(mImageCache && frameCount == 0)
  {
    frameCount = mImageCache->GetTotalFrameCount();

    if(frameCount <= int32_t(SINGLE_IMAGE_COUNT) && mAnimatedImageLoading && mAnimatedImageLoading.HasLoadingSucceeded())
    {
      frameCount = int32_t(mAnimatedImageLoading.GetImageCount());
    }
    else
    {
      frameCount = -1;
    }
  }

  map.Insert(Toolkit::DevelImageVisual::Property::TOTAL_FRAME_NUMBER, static_cast<int>(frameCount));

  map.Insert(Toolkit::DevelImageVisual::Property::STOP_BEHAVIOR, mStopBehavior);

  if(maskingData != nullptr)
  {
    map.Insert(Toolkit::ImageVisual::Property::ALPHA_MASK_URL, Property::Value(Dali::Integration::ToDaliStringView(maskingData->mAlphaMaskUrl.GetUrl())));
    map.Insert(Toolkit::ImageVisual::Property::MASK_CONTENT_SCALE, maskingData->mContentScaleFactor);
    map.Insert(Toolkit::ImageVisual::Property::CROP_TO_MASK, maskingData->mCropToMask);
    map.Insert(Toolkit::DevelImageVisual::Property::MASKING_TYPE, maskingData->mPreappliedMasking ? DevelImageVisual::MaskingType::MASKING_ON_LOADING : DevelImageVisual::MaskingType::MASKING_ON_RENDERING);
  }

  map.Insert(Toolkit::ImageVisual::Property::LOAD_POLICY, mLoadPolicy);
  map.Insert(Toolkit::ImageVisual::Property::RELEASE_POLICY, mReleasePolicy);
  map.Insert(Toolkit::ImageVisual::Property::SAMPLING_MODE, mSamplingMode);

  Dali::ImageDimensions size = mUseSynchronousSizing ? mLastRequiredSize : mDesiredSize;

  map.Insert(Toolkit::ImageVisual::Property::DESIRED_WIDTH, size.GetWidth());
  map.Insert(Toolkit::ImageVisual::Property::DESIRED_HEIGHT, size.GetHeight());

  map.Insert(Toolkit::DevelImageVisual::Property::FRAME_SPEED_FACTOR, mFrameSpeedFactor);
  map.Insert(Toolkit::DevelImageVisual::Property::SYNCHRONOUS_SIZING, mUseSynchronousSizing);
}

void AnimatedImageVisual::DoCreateInstancePropertyMap(Property::Map& map) const
{
  map.Clear();
  map.Insert(Toolkit::Visual::Property::TYPE, Toolkit::Visual::ANIMATED_IMAGE);

  Dali::ImageDimensions size = mUseSynchronousSizing ? mLastRequiredSize : mDesiredSize;

  map.Insert(Toolkit::ImageVisual::Property::DESIRED_WIDTH, size.GetWidth());
  map.Insert(Toolkit::ImageVisual::Property::DESIRED_HEIGHT, size.GetHeight());
}

void AnimatedImageVisual::EnablePreMultipliedAlpha(bool preMultiplied)
{
  // This is what the application asks for, so it is what the next load is requested with too.
  mPreMultiplyAlphaOnLoad = preMultiplied;
  SetTexturePreMultiplied(preMultiplied);
}

void AnimatedImageVisual::SetTexturePreMultiplied(bool preMultiplied)
{
  if(mImpl->mRenderer)
  {
    if(mPreMultipliedAlphaIndex != Property::INVALID_INDEX)
    {
      mImpl->mRenderer.SetProperty(mPreMultipliedAlphaIndex, preMultiplied ? 1.0f : 0.0f);
    }
    else if(!preMultiplied)
    {
      // Register PREMULTIPLIED_ALPHA only if it become false.
      // Default PREMULTIPLIED_ALPHA value is 1.0f, at image-visual-shader-factory.cpp
      mPreMultipliedAlphaIndex = mImpl->mRenderer.RegisterProperty(Toolkit::Visual::Property::PREMULTIPLIED_ALPHA, PREMULTIPLIED_ALPHA, 0.0f);
    }
  }

  ApplyPreMultipliedAlpha(preMultiplied);
}

void AnimatedImageVisual::OnDoAction(const Dali::Property::Index actionId, const Dali::Property::Value& attributes)
{
  // Make not set any action when the resource status is already failed.
  if(mImpl->mResourceStatus == Toolkit::Visual::ResourceStatus::FAILED && actionId != DevelImageVisual::Action::RELOAD)
  {
    return;
  }

  // Check if action is valid for this visual type and perform action if possible
  switch(actionId)
  {
    case DevelImageVisual::Action::RELOAD:
    {
      DALI_LOG_INFO(gAnimImgLogFilter, Debug::Concise, "RELOAD\n");

      if(mFrameDelayTimer)
      {
        mFrameDelayTimer.Stop();
        mFrameDelayTimer.Reset();
      }

      auto imageCache = std::move(mImageCache);
      if(imageCache)
      {
        imageCache->ClearCache();
        mPendingMaskingData = imageCache->ReleaseMaskingDataOwnership();
      }

      if(mImageUrl.IsValid())
      {
        mAnimatedImageLoading = AnimatedImageLoading::New(mImageUrl.GetUrl(), mImageUrl.IsLocalResource());
      }

      // The frames are reloaded the way the application asked for, whatever the texture in use holds now.
      SetTexturePreMultiplied(mPreMultiplyAlphaOnLoad);
      CreateImageCache(TextureManager::ReloadPolicy::FORCED);

      ResourceReady(Toolkit::Visual::ResourceStatus::PREPARING);
      mStartFirstFrame   = true;
      mCurrentFrameIndex = FIRST_FRAME_INDEX;
      mCurrentLoopIndex  = FIRST_LOOP;
      mIsJumpTo          = false;

      PrepareTextureSet();
      break;
    }
    case DevelAnimatedImageVisual::Action::PAUSE:
    {
      DALI_LOG_INFO(gAnimImgLogFilter, Debug::Concise, "PAUSE\n");
      // Pause will be executed on next timer tick
      mActionStatus = DevelAnimatedImageVisual::Action::PAUSE;
      break;
    }
    case DevelAnimatedImageVisual::Action::PLAY:
    {
      DALI_LOG_INFO(gAnimImgLogFilter, Debug::Concise, "PLAY\n");
      if(mFrameDelayTimer && IsOnScene() && mActionStatus != DevelAnimatedImageVisual::Action::PLAY)
      {
        mFrameDelayTimer.Start();
      }
      mActionStatus = DevelAnimatedImageVisual::Action::PLAY;
      break;
    }
    case DevelAnimatedImageVisual::Action::STOP:
    {
      // STOP reset functionality will actually be done in a future change
      // Stop will be executed on next timer tick
      mActionStatus     = DevelAnimatedImageVisual::Action::STOP;
      mCurrentLoopIndex = FIRST_LOOP;
      DALI_LOG_INFO(gAnimImgLogFilter, Debug::Concise, "STOP\n");
      if(IsOnScene())
      {
        DisplayNextFrame();
      }
      break;
    }
    case DevelAnimatedImageVisual::Action::JUMP_TO:
    {
      int32_t frameNumber;
      if(attributes.Get(frameNumber))
      {
        if(frameNumber < 0 || frameNumber >= static_cast<int32_t>(mFrameCount))
        {
          DALI_LOG_ERROR("Invalid frame index used.\n");
        }
        else
        {
          mIsJumpTo            = true;
          mFrameIndexForJumpTo = frameNumber;
          DALI_LOG_INFO(gAnimImgLogFilter, Debug::Concise, "JUMP_TO : %u\n", mFrameIndexForJumpTo);
          if(IsOnScene())
          {
            DisplayNextFrame();
          }
        }
      }
      break;
    }
  }
}

void AnimatedImageVisual::DoSetProperties(const Property::Map& propertyMap)
{
  // url[s] already passed in from constructor
  for(Property::Map::SizeType iter = 0; iter < propertyMap.Count(); ++iter)
  {
    KeyValuePair keyValue = propertyMap.GetKeyValue(iter);
    if(keyValue.first.type == Property::Key::Type::INDEX)
    {
      DoSetProperty(keyValue.first.indexKey, keyValue.second);
    }
    else
    {
      for(int i = 0; i < NAME_INDEX_MATCH_TABLE_SIZE; ++i)
      {
        if(keyValue.first == NAME_INDEX_MATCH_TABLE[i].name)
        {
          DoSetProperty(NAME_INDEX_MATCH_TABLE[i].index, keyValue.second);
          break;
        }
      }
    }
  }

  // Load image immediately if LOAD_POLICY requires it
  if(mLoadPolicy == Toolkit::ImageVisual::LoadPolicy::IMMEDIATE)
  {
    PrepareTextureSet();
  }
}

void AnimatedImageVisual::DoSetProperty(Property::Index        index,
                                        const Property::Value& value)
{
  switch(index)
  {
    case Toolkit::ImageVisual::Property::PIXEL_AREA:
    {
      value.Get(mPixelArea);

      if(DALI_UNLIKELY(mImpl->mRenderer))
      {
        // Unusual case. SetProperty called after OnInitialize().
        // Assume that DoAction call UPDATE_PROPERTY.
        if(mPixelAreaIndex != Property::INVALID_INDEX)
        {
          mImpl->mRenderer.SetProperty(mPixelAreaIndex, mPixelArea);
        }
        else if(mPixelArea != FULL_TEXTURE_RECT)
        {
          mPixelAreaIndex = mImpl->mRenderer.RegisterProperty(Toolkit::ImageVisual::Property::PIXEL_AREA, PIXEL_AREA_UNIFORM_NAME, mPixelArea);
        }
      }
      break;
    }
    case Toolkit::ImageVisual::Property::WRAP_MODE_U:
    {
      int wrapMode = 0;
      if(Scripting::GetEnumerationProperty(value, WRAP_MODE_TABLE, WRAP_MODE_TABLE_COUNT, wrapMode))
      {
        mWrapModeU = Dali::WrapMode::Type(wrapMode);
      }
      else
      {
        mWrapModeU = Dali::WrapMode::Type::DEFAULT;
      }
      break;
    }
    case Toolkit::ImageVisual::Property::WRAP_MODE_V:
    {
      int wrapMode = 0;
      if(Scripting::GetEnumerationProperty(value, WRAP_MODE_TABLE, WRAP_MODE_TABLE_COUNT, wrapMode))
      {
        mWrapModeV = Dali::WrapMode::Type(wrapMode);
      }
      else
      {
        mWrapModeV = Dali::WrapMode::Type::DEFAULT;
      }
      break;
    }

    case Toolkit::ImageVisual::Property::BATCH_SIZE:
    {
      int batchSize;
      if(value.Get(batchSize))
      {
        if(batchSize < 2)
        {
          DALI_LOG_ERROR("The minimum value of batch size is 2.");
        }
        else
        {
          mBatchSize = batchSize;
        }
      }
      break;
    }

    case Toolkit::ImageVisual::Property::CACHE_SIZE:
    {
      int cacheSize;
      if(value.Get(cacheSize))
      {
        if(cacheSize < 2)
        {
          DALI_LOG_ERROR("The minimum value of cache size is 2.");
        }
        else
        {
          mCacheSize = cacheSize;
        }
      }
      break;
    }

    case Toolkit::ImageVisual::Property::FRAME_DELAY:
    {
      int frameDelay;
      if(value.Get(frameDelay))
      {
        mFrameDelay = frameDelay;
        if(DALI_LIKELY(mImageCache))
        {
          mImageCache->SetInterval(CalculateInterval(mFrameDelay, mFrameSpeedFactor));
        }
      }
      break;
    }

    case Toolkit::DevelImageVisual::Property::LOOP_COUNT:
    {
      int loopCount;
      if(value.Get(loopCount))
      {
        mLoopCount = loopCount;
      }
      break;
    }

    case Toolkit::DevelImageVisual::Property::STOP_BEHAVIOR:
    {
      int32_t stopBehavior = mStopBehavior;
      if(Scripting::GetEnumerationProperty(value, STOP_BEHAVIOR_TABLE, STOP_BEHAVIOR_TABLE_COUNT, stopBehavior))
      {
        mStopBehavior = DevelImageVisual::StopBehavior::Type(stopBehavior);
      }
      break;
    }

    case Toolkit::ImageVisual::Property::SYNCHRONOUS_LOADING:
    {
      bool sync = false;
      value.Get(sync);
      if(sync)
      {
        mImpl->mFlags |= Visual::Base::Impl::IS_SYNCHRONOUS_RESOURCE_LOADING;
      }
      else
      {
        mImpl->mFlags &= ~Visual::Base::Impl::IS_SYNCHRONOUS_RESOURCE_LOADING;
      }
      break;
    }

    case Toolkit::ImageVisual::Property::ALPHA_MASK_URL:
    {
      Dali::String alphaUrl;
      if(value.Get(alphaUrl))
      {
        AllocateMaskData();
        auto& maskingData          = GetMaskingDataOwner();
        maskingData->mAlphaMaskUrl = Dali::Integration::ToStdString(alphaUrl);
        if(maskingData->mAlphaMaskUrl.IsValid())
        {
          if(DALI_LIKELY(Dali::Adaptor::IsAvailable()))
          {
            // Increase reference count of External Resources :
            // EncodedImageBuffer or ExternalTextures.
            // Reference count will be decreased at destructor of the image cache.
            maskingData->mAlphaMaskUrl.IncreaseExternalResourceReference(mFactoryCache.GetTextureManager());
          }
          if(maskingData->mAlphaMaskUrl.GetProtocolType() == VisualUrl::TEXTURE)
          {
            maskingData->mPreappliedMasking = false;
          }
        }
      }
      break;
    }

    case Toolkit::ImageVisual::Property::MASK_CONTENT_SCALE:
    {
      float scale = 1.0f;
      if(value.Get(scale))
      {
        AllocateMaskData();
        auto& maskingData                = GetMaskingDataOwner();
        maskingData->mContentScaleFactor = scale;
      }
      break;
    }

    case Toolkit::ImageVisual::Property::CROP_TO_MASK:
    {
      bool crop = false;
      if(value.Get(crop))
      {
        AllocateMaskData();
        auto& maskingData        = GetMaskingDataOwner();
        maskingData->mCropToMask = crop;
      }
      break;
    }

    case Toolkit::DevelImageVisual::Property::MASKING_TYPE:
    {
      int maskingType = 0;
      if(value.Get(maskingType))
      {
        AllocateMaskData();
        auto& maskingData = GetMaskingDataOwner();

        bool externalTextureUsed = false;
        if(maskingData->mAlphaMaskUrl.IsValid() && maskingData->mAlphaMaskUrl.GetProtocolType() == VisualUrl::TEXTURE)
        {
          externalTextureUsed = true;
        }
        else if(mImageUrls != nullptr && !mImageUrls->empty())
        {
          for(const auto& imageUrl : *mImageUrls)
          {
            if(imageUrl.IsValid() && imageUrl.GetProtocolType() == VisualUrl::TEXTURE)
            {
              externalTextureUsed = true;
              break;
            }
          }
        }

        if(externalTextureUsed)
        {
          // For external textures, only gpu masking is available.
          // Therefore, MASKING_TYPE is set to MASKING_ON_RENDERING forcelly.
          maskingData->mPreappliedMasking = false;
        }
        else
        {
          maskingData->mPreappliedMasking = (Toolkit::DevelImageVisual::MaskingType::Type(maskingType) == Toolkit::DevelImageVisual::MaskingType::MASKING_ON_LOADING);
        }
      }
      break;
    }

    case Toolkit::DevelImageVisual::Property::ENABLE_BROKEN_IMAGE:
    {
      bool enableBrokenImage = true;
      if(value.Get(enableBrokenImage))
      {
        mEnableBrokenImage = enableBrokenImage;
      }
      break;
    }

    case Toolkit::ImageVisual::Property::RELEASE_POLICY:
    {
      int releasePolicy = 0;
      Scripting::GetEnumerationProperty(value, RELEASE_POLICY_TABLE, RELEASE_POLICY_TABLE_COUNT, releasePolicy);
      mReleasePolicy = Toolkit::ImageVisual::ReleasePolicy::Type(releasePolicy);
      break;
    }

    case Toolkit::ImageVisual::Property::LOAD_POLICY:
    {
      int loadPolicy = 0;
      Scripting::GetEnumerationProperty(value, LOAD_POLICY_TABLE, LOAD_POLICY_TABLE_COUNT, loadPolicy);
      mLoadPolicy = Toolkit::ImageVisual::LoadPolicy::Type(loadPolicy);
      break;
    }

    case Toolkit::ImageVisual::Property::FITTING_MODE:
    {
      // FittingMode is no longer a loader-side concept; the property is kept for ABI compatibility
      // but the value is ignored. Layout-side fitting is handled by the visual fitting mode.
      break;
    }

    case Toolkit::ImageVisual::Property::SAMPLING_MODE:
    {
      int samplingMode = 0;
      Scripting::GetEnumerationProperty(value, SAMPLING_MODE_TABLE, SAMPLING_MODE_TABLE_COUNT, samplingMode);
      mSamplingMode = Dali::SamplingMode::Type(samplingMode);
      break;
    }

    case Toolkit::ImageVisual::Property::DESIRED_WIDTH:
    {
      float desiredWidth = 0.0f;
      if(value.Get(desiredWidth))
      {
        mDesiredSize.SetWidth(desiredWidth);
      }
      else
      {
        DALI_LOG_ERROR("AnimatedImageVisual: desiredWidth property has incorrect type\n");
      }
      break;
    }

    case Toolkit::ImageVisual::Property::DESIRED_HEIGHT:
    {
      float desiredHeight = 0.0f;
      if(value.Get(desiredHeight))
      {
        mDesiredSize.SetHeight(desiredHeight);
      }
      else
      {
        DALI_LOG_ERROR("AnimatedImageVisual: desiredHeight property has incorrect type\n");
      }
      break;
    }

    case Toolkit::DevelImageVisual::Property::FRAME_SPEED_FACTOR:
    {
      float frameSpeedFactor = 1.0f;
      if(value.Get(frameSpeedFactor))
      {
        // TODO : Could we remove this limitation?
        Dali::ClampInPlace(frameSpeedFactor, MINIMUM_FRAME_SPEED_FACTOR, MAXIMUM_FRAME_SPEED_FACTOR);

        if(!Dali::Equals(mFrameSpeedFactor, frameSpeedFactor))
        {
          mFrameSpeedFactor = frameSpeedFactor;
        }
      }
      break;
    }

    case Toolkit::DevelImageVisual::Property::SYNCHRONOUS_SIZING:
    {
      bool useSynchronousSizing = false;
      if(value.Get(useSynchronousSizing))
      {
        mUseSynchronousSizing = useSynchronousSizing;
      }
      break;
    }
  }
}

void AnimatedImageVisual::DoSetOnScene(Actor& actor)
{
  mStartFirstFrame = true;
  mPlacementActor  = actor;
  actor.OnSceneVisibilityChangedSignal().Connect(this, &AnimatedImageVisual::OnControlEffectiveVisibilityChanged);

  // We should clear cached informations before mImageCache->FirstFrame();
  // TODO : Could we remove this cache clearing code?
  if(mReleasePolicy != Toolkit::ImageVisual::ReleasePolicy::DETACHED)
  {
    auto imageCache = mImageCache;
    if(DALI_LIKELY(imageCache))
    {
      imageCache->ClearCache();
    }
    mImpl->mResourceStatus = Toolkit::Visual::ResourceStatus::PREPARING;

    mImpl->mRenderer.RemoveTextures();
  }

  PrepareTextureSet();
}

void AnimatedImageVisual::DoSetOffScene(Actor& actor)
{
  DALI_ASSERT_DEBUG((bool)mImpl->mRenderer && "There should always be a renderer whilst on stage");

  if(mFrameDelayTimer)
  {
    mFrameDelayTimer.Stop();
    mFrameDelayTimer.Reset();
  }

  actor.RemoveRenderer(mImpl->mRenderer);
  mRendererAdded = false;

  if(mReleasePolicy == Toolkit::ImageVisual::ReleasePolicy::DETACHED)
  {
    auto imageCache = mImageCache;
    if(DALI_LIKELY(imageCache))
    {
      imageCache->ClearCache();
    }
    mImpl->mResourceStatus = Toolkit::Visual::ResourceStatus::PREPARING;

    // Remove textureset now.
    mImpl->mRenderer.RemoveTextures();
  }

  mPlacementActor.Reset();
  mStartFirstFrame   = false;
  mCurrentFrameIndex = FIRST_FRAME_INDEX;
  mCurrentLoopIndex  = FIRST_LOOP;

  actor.OnSceneVisibilityChangedSignal().Disconnect(this, &AnimatedImageVisual::OnControlEffectiveVisibilityChanged);
}

void AnimatedImageVisual::OnSetTransform()
{
  if(mImpl->mRenderer && mImpl->mTransformMapChanged)
  {
    mImpl->SetTransformUniforms(mImpl->mRenderer, Direction::LEFT_TO_RIGHT);
  }

  if(mUseSynchronousSizing)
  {
    // Get current visual size
    Vector2  size                    = mImpl->GetTransformVisualSize(mImpl->mControlSize);
    uint32_t maximumNumber           = std::numeric_limits<uint16_t>::max();
    uint32_t sizeWidth               = static_cast<uint32_t>(roundf(size.width));
    sizeWidth                        = Min(sizeWidth, maximumNumber);
    uint32_t sizeHeight              = static_cast<uint32_t>(roundf(size.height));
    sizeHeight                       = Min(sizeHeight, maximumNumber);
    Dali::ImageDimensions visualSize = Dali::ImageDimensions(sizeWidth, sizeHeight);

    // Reload if visual size is updated
    if(mLastRequiredSize != visualSize)
    {
      mLastRequiredSize = visualSize;

      auto imageCache = mImageCache;
      if(DALI_LIKELY(imageCache))
      {
        DALI_LOG_INFO(gAnimImgLogFilter, Debug::Concise, "mLastRequiredSize : %hux%hu\n", mLastRequiredSize.GetWidth(), mLastRequiredSize.GetHeight());
        imageCache->SetDesiredSize(mLastRequiredSize);

        if(imageCache != mImageCache)
        {
          return;
        }

        // TODO : Is their more good way to request current frame again??
        if(mStartFirstFrame)
        {
          PrepareTextureSet();
        }
        else
        {
          OnDoAction(DevelAnimatedImageVisual::Action::JUMP_TO, static_cast<int32_t>(mCurrentFrameIndex));
        }
      }
    }
  }
}

void AnimatedImageVisual::UpdateShader()
{
  if(mImpl->mRenderer)
  {
    Shader shader = GenerateShader();
    mImpl->mRenderer.SetShader(shader);
  }
}

Shader AnimatedImageVisual::GenerateShader() const
{
  Shader shader;
  if(IsUsingCustomShader())
  {
    shader = Shader::New(Dali::Integration::ToDaliStringView(mImpl->GetCustomShaderAt(0)->mVertexShader.empty() ? mImageVisualShaderFactory.GetVertexShaderSource() : std::string_view(mImpl->GetCustomShaderAt(0)->mVertexShader)),
                         Dali::Integration::ToDaliStringView(mImpl->GetCustomShaderAt(0)->mFragmentShader.empty() ? mImageVisualShaderFactory.GetFragmentShaderSource() : std::string_view(mImpl->GetCustomShaderAt(0)->mFragmentShader)),
                         mImpl->GetCustomShaderAt(0)->mHints);

    shader.RegisterProperty(PIXEL_AREA_UNIFORM_NAME, FULL_TEXTURE_RECT);

    // Most of image visual shader user (like svg, animated vector image visual) use pre-multiplied alpha.
    // If the visual dont want to using pre-multiplied alpha, it should be set as 0.0f as renderer side.
    shader.RegisterProperty(PREMULTIPLIED_ALPHA, ALPHA_VALUE_PREMULTIPLIED);
  }
  else
  {
    bool        defaultWrapMode                 = mWrapModeU <= WrapMode::CLAMP_TO_EDGE && mWrapModeV <= WrapMode::CLAMP_TO_EDGE;
    const auto& maskingData                     = GetMaskingDataOwner();
    bool        requiredAlphaMaskingOnRendering = (maskingData && !maskingData->mMaskImageLoadingFailed) ? !maskingData->mPreappliedMasking : false;

    shader = mImageVisualShaderFactory.GetShader(
      mFactoryCache,
      ImageVisualShaderFeature::FeatureBuilder()
        .ApplyDefaultTextureWrapMode(defaultWrapMode)
        .EnableRoundedCorner(IsRoundedCornerRequired(), IsSquircleCornerRequired())
        .EnableBorderline(IsBorderlineRequired())
        .SetTextureForFragmentShaderCheck(mNativeTexture)
        .EnableAlphaMaskingOnRendering(requiredAlphaMaskingOnRendering)
        .EnableYuvToRgb(mNeedYuvToRgb, mNeedYuva, false));
  }
  return shader;
}

Dali::Property AnimatedImageVisual::OnGetPropertyObject(Dali::Property::Key key, bool changeProperties)
{
  if((key.type == Property::Key::Type::INDEX && key.indexKey == Toolkit::ImageVisual::Property::PIXEL_AREA) ||
     (key.type == Property::Key::Type::STRING && key.stringKey == PIXEL_AREA_UNIFORM_NAME))
  {
    if(DALI_LIKELY(mImpl->mRenderer))
    {
      if(mPixelAreaIndex == Property::INVALID_INDEX)
      {
        mPixelAreaIndex = mImpl->mRenderer.RegisterProperty(Toolkit::ImageVisual::Property::PIXEL_AREA, PIXEL_AREA_UNIFORM_NAME, mPixelArea);
      }
      return Dali::Property(mImpl->mRenderer, mPixelAreaIndex);
    }
  }

  Handle handle;
  return Dali::Property(handle, Property::INVALID_INDEX);
}

void AnimatedImageVisual::OnInitialize()
{
  CreateImageCache();

  bool   defaultWrapMode = mWrapModeU <= WrapMode::CLAMP_TO_EDGE && mWrapModeV <= WrapMode::CLAMP_TO_EDGE;
  Shader shader          = GenerateShader();

  Geometry geometry = mFactoryCache.GetGeometry(VisualFactoryCache::QUAD_GEOMETRY);

  mImpl->mRenderer = DecoratedVisualRenderer::New(geometry, shader);

  // Register transform properties
  mImpl->SetTransformUniforms(mImpl->mRenderer, Direction::LEFT_TO_RIGHT);

  if(!defaultWrapMode) // custom wrap mode
  {
    Vector2 wrapMode(mWrapModeU - WrapMode::CLAMP_TO_EDGE, mWrapModeV - WrapMode::CLAMP_TO_EDGE);
    wrapMode.Clamp(Vector2::ZERO, Vector2(2.f, 2.f));
    mImpl->mRenderer.RegisterUniqueProperty(WRAP_MODE_UNIFORM_NAME, wrapMode);
  }

  if(mPixelArea != FULL_TEXTURE_RECT)
  {
    mPixelAreaIndex = mImpl->mRenderer.RegisterUniqueProperty(Toolkit::ImageVisual::Property::PIXEL_AREA, PIXEL_AREA_UNIFORM_NAME, mPixelArea);
  }

  // Enable PreMultipliedAlpha if it need.
  auto preMultiplyOnLoad = mPreMultiplyAlphaOnLoad && !IsUsingCustomShader()
                             ? TextureManager::MultiplyOnLoad::MULTIPLY_ON_LOAD
                             : TextureManager::MultiplyOnLoad::LOAD_WITHOUT_MULTIPLY;
  SetTexturePreMultiplied(preMultiplyOnLoad == TextureManager::MultiplyOnLoad::MULTIPLY_ON_LOAD);

  const auto& maskingData = GetMaskingDataOwner();
  if(maskingData)
  {
    mImpl->mRenderer.RegisterUniqueProperty(Toolkit::ImageVisual::Property::CROP_TO_MASK, CROP_TO_MASK_NAME, static_cast<float>(maskingData->mCropToMask));
  }
}

void AnimatedImageVisual::StartFirstFrame(TextureSet& textureSet, uint32_t firstInterval)
{
  DALI_LOG_INFO(gAnimImgLogFilter, Debug::Concise, "AnimatedImageVisual::StartFirstFrame()\n");

  mStartFirstFrame = false;
  if(mImpl->mRenderer && DALI_LIKELY(textureSet))
  {
    SetTexturesToRenderer(textureSet);

    if(!mRendererAdded)
    {
      Actor actor = mPlacementActor.GetHandle();
      if(actor)
      {
        mRendererAdded = true;
        actor.AddRenderer(mImpl->mRenderer);
        mPlacementActor.Reset();
      }
    }
  }

  mCurrentFrameIndex = FIRST_FRAME_INDEX;
  if(mImpl->mResourceStatus != Toolkit::Visual::ResourceStatus::FAILED)
  {
    if(mFrameCount > SINGLE_IMAGE_COUNT)
    {
      mFrameDelayTimer = Timer::New(CalculateInterval(firstInterval, mFrameSpeedFactor));
      mFrameDelayTimer.TickSignal().Connect(this, &AnimatedImageVisual::DisplayNextFrame);
      mFrameDelayTimer.Start();
    }

    DALI_LOG_INFO(gAnimImgLogFilter, Debug::Concise, "ResourceReady(ResourceStatus::READY)\n");
    ResourceReady(Toolkit::Visual::ResourceStatus::READY);
  }
}

void AnimatedImageVisual::PrepareTextureSet()
{
  auto       imageCache = mImageCache;
  TextureSet textureSet;
  if(DALI_LIKELY(imageCache))
  {
    textureSet = imageCache->FirstFrame();
  }
  else
  {
    // preMultiplied should be false because broken image don't premultiply alpha on load
    FrameReady(TextureSet(), 0, false);
  }

  // Check whether synchronous loading is true or false for the first frame.
  if(textureSet && imageCache == mImageCache)
  {
    SetImageSize(textureSet);
  }
}

void AnimatedImageVisual::SetImageSize(TextureSet& textureSet)
{
  if(DALI_LIKELY(textureSet && textureSet.GetTextureCount() > 0u))
  {
    Texture texture = textureSet.GetTexture(0);
    if(texture)
    {
      mImageSize.SetWidth(texture.GetWidth());
      mImageSize.SetHeight(texture.GetHeight());
    }

    const auto& maskingData = GetMaskingDataOwner();
    if(textureSet.GetTextureCount() >= TEXTURE_COUNT_FOR_GPU_ALPHA_MASK && maskingData && maskingData->mCropToMask)
    {
      Texture maskTexture = textureSet.GetTexture(1);
      if(maskTexture)
      {
        mImageSize.SetWidth(Min(static_cast<uint32_t>(mImageSize.GetWidth() * maskingData->mContentScaleFactor), maskTexture.GetWidth()));
        mImageSize.SetHeight(Min(static_cast<uint32_t>(mImageSize.GetHeight() * maskingData->mContentScaleFactor), maskTexture.GetHeight()));

        float   textureWidth  = Max(static_cast<float>(texture.GetWidth() * maskingData->mContentScaleFactor), Dali::Math::MACHINE_EPSILON_1);
        float   textureHeight = Max(static_cast<float>(texture.GetHeight() * maskingData->mContentScaleFactor), Dali::Math::MACHINE_EPSILON_1);
        Vector2 textureRatio(Min(static_cast<float>(maskTexture.GetWidth()), textureWidth) / textureWidth,
                             Min(static_cast<float>(maskTexture.GetHeight()), textureHeight) / textureHeight);
        mImpl->mRenderer.RegisterProperty(MASK_TEXTURE_RATIO_NAME, textureRatio);
      }
    }
  }

  DALI_LOG_INFO(gAnimImgLogFilter, Debug::Concise, "mImageSize : %hux%hu\n", mImageSize.GetWidth(), mImageSize.GetHeight());
}

void AnimatedImageVisual::FrameReady(TextureSet textureSet, uint32_t interval, bool preMultiplied)
{
  auto imageCache = mImageCache;

  // When image visual requested to load new frame to mImageCache and it is failed.
  if(!imageCache || !textureSet)
  {
    SetLoadingFailed();
    return;
  }
  if(mImpl->mResourceStatus == Toolkit::Visual::ResourceStatus::FAILED)
  {
    // When loading is failed, FrameReady can be called with valid textureSet because of the asynchronous loading.
    // In this case, just ignore it because ResourceReady with FAILED status is already sent.
    return;
  }

  // Blend the way the frame holds its pixels.
  SetTexturePreMultiplied(preMultiplied);
  SetImageSize(textureSet);

  if(mStartFirstFrame)
  {
    if(DALI_LIKELY(imageCache))
    {
      mFrameCount = imageCache->GetTotalFrameCount();
    }
    StartFirstFrame(textureSet, interval);
  }
  else
  {
    if(mImpl->mRenderer)
    {
      SetTexturesToRenderer(textureSet);

      if(mFrameDelayTimer && interval > 0u)
      {
        mFrameDelayTimer.SetInterval(CalculateInterval(interval, mFrameSpeedFactor));
      }
    }
  }
}

bool AnimatedImageVisual::DisplayNextFrame()
{
  auto       imageCache = mImageCache;
  TextureSet textureSet;
  bool       continueTimer = false;

  if(DALI_LIKELY(imageCache))
  {
    uint32_t frameIndex = imageCache->GetCurrentFrameIndex();

    if(mIsJumpTo)
    {
      mIsJumpTo  = false;
      frameIndex = mFrameIndexForJumpTo;
    }
    else if(mActionStatus == DevelAnimatedImageVisual::Action::PAUSE)
    {
      return false;
    }
    else if(mActionStatus == DevelAnimatedImageVisual::Action::STOP)
    {
      mCurrentLoopIndex = FIRST_LOOP;
      if(mStopBehavior == DevelImageVisual::StopBehavior::FIRST_FRAME)
      {
        frameIndex = FIRST_FRAME_INDEX;
      }
      else if(mStopBehavior == DevelImageVisual::StopBehavior::LAST_FRAME)
      {
        frameIndex = mFrameCount - 1;
      }
      else
      {
        return false; // Do not draw already rendered scene twice.
      }
    }
    else
    {
      if(mFrameCount > SINGLE_IMAGE_COUNT)
      {
        frameIndex++;
        if(frameIndex >= mFrameCount)
        {
          frameIndex = FIRST_FRAME_INDEX;
          ++mCurrentLoopIndex;
        }

        if(mLoopCount >= 0 && mCurrentLoopIndex >= mLoopCount)
        {
          // This will stop timer
          mActionStatus          = DevelAnimatedImageVisual::Action::STOP;
          bool continueNextTimer = DisplayNextFrame();

          // Naturally stopped animation. Send signal.
          if(mImpl->mEventObserver)
          {
            mImpl->mEventObserver->NotifyVisualEvent(*this, DevelAnimatedImageVisual::Signal::ANIMATION_FINISHED);
          }

          return continueNextTimer;
        }
      }
    }

    DALI_LOG_INFO(gAnimImgLogFilter, Debug::Concise, "AnimatedImageVisual::DisplayNextFrame(this:%p) CurrentFrameIndex:%d\n", this, frameIndex);

    textureSet = imageCache->Frame(frameIndex);

    if(imageCache != mImageCache)
    {
      return false;
    }

    if(textureSet)
    {
      SetImageSize(textureSet);

      SetTexturesToRenderer(textureSet);

      if(mFrameDelayTimer)
      {
        mFrameDelayTimer.SetInterval(CalculateInterval(imageCache->GetFrameInterval(frameIndex), mFrameSpeedFactor));
      }
    }

    mCurrentFrameIndex = frameIndex;
    continueTimer      = (mActionStatus == DevelAnimatedImageVisual::Action::PLAY && textureSet) ? true : false;
  }

  return continueTimer;
}

void AnimatedImageVisual::SetLoadingFailed()
{
  Actor   actor     = mPlacementActor.GetHandle();
  Vector2 imageSize = Vector2::ZERO;
  if(actor)
  {
    imageSize = actor.GetProperty(Actor::Property::SIZE).Get<Vector2>();
  }

  if(mEnableBrokenImage)
  {
    if(DALI_LIKELY(mImpl->mRenderer))
    {
      mUseBrokenImageRenderer = true;
      mFactoryCache.UpdateBrokenImageRenderer(mImpl->mRenderer, imageSize);
      TextureSet textureSet = mImpl->mRenderer.GetTextures();

      // The broken image is pre-multiplied only when its own loading made it so, so follow the texture.
      SetTexturePreMultiplied(TextureManager::IsAlphaPreMultiplied(textureSet));
      SetImageSize(textureSet);

      if(!mRendererAdded)
      {
        if(actor)
        {
          mRendererAdded = true;
          actor.AddRenderer(mImpl->mRenderer);
          mPlacementActor.Reset();
        }
      }
    }
  }
  else
  {
    if(mRendererAdded)
    {
      if(actor)
      {
        actor.RemoveRenderer(mImpl->mRenderer);
        mRendererAdded = false;
      }
    }
  }

  if(mFrameDelayTimer)
  {
    mFrameDelayTimer.Stop();
    mFrameDelayTimer.Reset();
  }

  DALI_LOG_INFO(gAnimImgLogFilter, Debug::Concise, "ResourceReady(ResourceStatus::FAILED)\n");
  ResourceReady(Toolkit::Visual::ResourceStatus::FAILED);
}

TextureManager::MaskingDataPointer& AnimatedImageVisual::GetMaskingDataOwner()
{
  return DALI_LIKELY(mImageCache && mImageCache->GetMaskingData()) ? mImageCache->GetMaskingData() : mPendingMaskingData;
}

const TextureManager::MaskingDataPointer& AnimatedImageVisual::GetMaskingDataOwner() const
{
  return DALI_LIKELY(mImageCache && mImageCache->GetMaskingData()) ? mImageCache->GetMaskingData() : mPendingMaskingData;
}

void AnimatedImageVisual::AllocateMaskData()
{
  auto& maskingData = GetMaskingDataOwner();
  if(!maskingData)
  {
    maskingData.reset(new TextureManager::MaskingData());

    // Note : If input url was TEXTURE protocol, it will fail to create AnimatedImageLoading.
    // So it should be added at mImageUrls.
    if(mImageUrls != nullptr && !mImageUrls->empty())
    {
      for(const auto& imageUrl : *mImageUrls)
      {
        if(imageUrl.IsValid() && imageUrl.GetProtocolType() == VisualUrl::TEXTURE)
        {
          maskingData->mPreappliedMasking = false;
          break;
        }
      }
    }

    // Move allocated ownership of masking data to ImageCache.
    if(DALI_LIKELY(mImageCache && mPendingMaskingData.get() == maskingData.get()))
    {
      mImageCache->TakeMaskingDataOwnership(std::move(mPendingMaskingData));
    }
  }
}

bool AnimatedImageVisual::CheckMaskTexture()
{
  bool  needShaderUpdate = false;
  auto& maskingData      = GetMaskingDataOwner();
  if(maskingData && !maskingData->mPreappliedMasking)
  {
    bool       maskLoadFailed = true;
    TextureSet textures       = mImpl->mRenderer.GetTextures();
    if(textures && textures.GetTextureCount() >= TEXTURE_COUNT_FOR_GPU_ALPHA_MASK)
    {
      maskLoadFailed = false;
    }
    if(maskingData->mMaskImageLoadingFailed != maskLoadFailed)
    {
      maskingData->mMaskImageLoadingFailed = maskLoadFailed;
      needShaderUpdate                     = true;
    }
  }
  return needShaderUpdate;
}

bool AnimatedImageVisual::UpdateNativeTextureInfomation(TextureSet& textureSet)
{
  const bool wasNativeTexture = !!mNativeTexture;

  // Reset previous flags and infomations.
  mNativeTexture.Reset();

  if(textureSet && textureSet.GetTextureCount() > 0u)
  {
    Texture texture = textureSet.GetTexture(0u);
    if(DevelTexture::IsNative(texture))
    {
      // Keep native texture handle.
      mNativeTexture = texture;
    }
  }

  return (wasNativeTexture != (!!mNativeTexture));
}

bool AnimatedImageVisual::UpdateYuvInformation(TextureSet& textureSet)
{
  const bool wasYuv  = mNeedYuvToRgb;
  const bool wasYuva = mNeedYuva;

  mNeedYuvToRgb = false;
  mNeedYuva     = false;

  if(DALI_LIKELY(textureSet) && textureSet.GetTextureCount() >= TEXTURE_COUNT_FOR_GPU_YUV_TO_RGB)
  {
    if(textureSet.GetTexture(0).GetPixelFormat() == Pixel::L8 &&
       textureSet.GetTexture(1).GetPixelFormat() == Pixel::CHROMINANCE_U &&
       textureSet.GetTexture(2).GetPixelFormat() == Pixel::CHROMINANCE_V)
    {
      mNeedYuvToRgb = true;
    }
    mNeedYuva = (textureSet.GetTextureCount() > TEXTURE_COUNT_FOR_GPU_YUV_TO_RGB) ? true : false;
  }

  return (wasYuv != mNeedYuvToRgb || wasYuva != mNeedYuva);
}

void AnimatedImageVisual::SetTexturesToRenderer(TextureSet& textureSet)
{
  if(mImpl->mRenderer && DALI_LIKELY(textureSet))
  {
    mImpl->mRenderer.SetTextures(textureSet);

    bool needToUpdateShader = mUseBrokenImageRenderer;

    // TODO : Change shader whenever information changes for image sequence cases, might be heavy operation.
    if(!IsUsingCustomShader() || needToUpdateShader)
    {
      needToUpdateShader |= UpdateNativeTextureInfomation(textureSet);
      needToUpdateShader |= UpdateYuvInformation(textureSet);
      needToUpdateShader |= CheckMaskTexture();
      if(needToUpdateShader)
      {
        UpdateShader();
      }
    }

    if(DALI_UNLIKELY(mUseBrokenImageRenderer))
    {
      // We need to re-generate geometry only if it was broken image before, and result changed after Reload.
      auto geometry = mFactoryCache.GetGeometry(VisualFactoryCache::QUAD_GEOMETRY);

      // Update geometry only if we need.
      if(geometry)
      {
        mImpl->mRenderer.SetGeometry(geometry);
      }
    }

    // We don't use broken image anymore.
    mUseBrokenImageRenderer = false;
  }
}

void AnimatedImageVisual::OnControlEffectiveVisibilityChanged(Actor actor, bool visible)
{
  if(!visible && mActionStatus != DevelAnimatedImageVisual::Action::STOP)
  {
    mActionStatus = DevelAnimatedImageVisual::Action::STOP;
    DisplayNextFrame();
    DALI_LOG_INFO(gAnimImgLogFilter, Debug::Verbose, "AnimatedImageVisual::OnControlEffectiveVisibilityChanged: invisibile. Pause animation [%p]\n", this);
  }
}

} // namespace Internal

} // namespace Toolkit

} //namespace DALI_NAMESPACE
