#ifndef DALI_TOOLKIT_INTERNAL_ROLLING_ANIMATED_IMAGE_CACHE_H
#define DALI_TOOLKIT_INTERNAL_ROLLING_ANIMATED_IMAGE_CACHE_H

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

// EXTERNAL INCLUDES
#include <dali-toolkit/internal/texture-manager/texture-manager-impl.h>
#include <dali-toolkit/internal/visuals/animated-image/image-cache.h>
#include <dali/devel-api/adaptor-framework/animated-image-loading.h>
#include <dali/devel-api/common/circular-queue.h>

namespace DALI_NAMESPACE
{
namespace Toolkit
{
namespace Internal
{
/**
 * Class to manage a rolling cache of Animated images, where the cache size
 * is smaller than the total number of images.
 *
 * Frames are always ready, so the observer.FrameReady callback is never triggered;
 * the FirstFrame and NextFrame APIs will always return a texture.
 */
class RollingAnimatedImageCache : public ImageCache, public ImageCache::LoadResultObserver
{
public:
  /**
   * @brief Constructor.
   * @param[in] textureManager       The texture manager
   * @param[in] size                 The width and height to fit the loaded image to.
   * @param[in] samplingMode         The SamplingMode of the resource to load
   * @param[in] animatedImageLoading The loaded animated image
   * @param[in] maskingData          Masking data to be applied.
   * @param[in] observer             FrameReady observer
   * @param[in] cacheSize            The size of the cache
   * @param[in] batchSize            The size of a batch to load
   * @param[in] wrapModeU            Horizontal Wrap mode
   * @param[in] wrapModeV            Vertical Wrap mode
   * @param[in] isSynchronousLoading The flag to define whether to load first frame synchronously
   * @param[in] preMultiplyOnLoad    The flag if image's color should be multiplied by it's alpha
   * @param[in] reloadPolicy         Whether the first frame load should reuse cache or force reload.
   *
   * This will start loading textures immediately, according to the
   * batch and cache sizes.
   */
  RollingAnimatedImageCache(TextureManager&                    textureManager,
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
                            TextureManager::ReloadPolicy       reloadPolicy = TextureManager::ReloadPolicy::CACHED);

  /**
   * @brief Destructor
   */
  ~RollingAnimatedImageCache() override;

  /**
   * @copydoc Internal::ImageCache::Frame()
   */
  TextureSet Frame(uint32_t frameIndex) override;

  /**
   * @copydoc Internal::ImageCache::FirstFrame()
   */
  TextureSet FirstFrame() override;

  /**
   * @copydoc Internal::ImageCache::GetFrameInterval()
   */
  uint32_t GetFrameInterval(uint32_t frameIndex) const override;

  /**
   * @copydoc Internal::ImageCache::GetCurrentFrameIndex()
   */
  int32_t GetCurrentFrameIndex() const override;

  /**
   * @copydoc Internal::ImageCache::GetTotalFrameCount()
   */
  int32_t GetTotalFrameCount() const override;

  /**
   * @copydoc Internal::ImageCache::ClearCache()
   */
  void ClearCache() override;

private:
  /**
   * @brief Check whether the front frame is ready or not.
   *
   * @return true if the front frame is ready
   */
  bool IsFrontReady() const;

  /**
   * @brief Request to Load a frame asynchronously
   *
   * @param[in] frameIndex index of frame to be loaded.
   *
   * @return the texture set currently loaded.
   */
  TextureSet RequestFrameLoading(uint32_t frameIndex);

  /**
   * @brief Request to Load a frame
   *
   * @param[in] frameIndex             Index of frame to be loaded.
   * @param[in] synchronousLoading     True if the frame should be loaded synchronously
   * @param[in] preMultiplyOnLoading   True if the image color should be multiplied by it's alpha.
   *
   * @return the texture set currently loaded.
   */
  TextureSet RequestFrameLoading(uint32_t frameIndex, bool synchronousLoading, TextureManager::MultiplyOnLoad preMultiplyOnLoading);

  /**
   * @brief Load the next batch of images
   *
   * @param[in] frameIndex starting frame index of batch to be loaded.
   */
  void LoadBatch(uint32_t frameIndex);

  /**
   * @brief Get the texture set of the front frame.
   *
   * @return the texture set of the front of Cache.
   */
  TextureSet GetFrontTextureSet() const;

  /**
   * @brief Get the texture id of the given index
   *
   * @param[in] index index of the queue.
   */
  TextureManager::TextureId GetCachedTextureId(int index) const;

  /**
   * @brief Make the loaded frame ready and notify it to the texture upload observer
   *
   * @param[in] loadSuccess whether the loading is succeded or not.
   * @param[in] textureSet textureSet for this frame.
   * @param[in] frameCount Total frame count for this image.
   * @param[in] interval interval between this frame and next frame.
   * @param[in] preMultiplied whether the texture is premultied alpha or not.
   */
  void MakeFrameReady(bool loadSuccess, TextureSet textureSet, uint32_t frameCount, uint32_t interval, bool preMultiplied);

  /**
   * @brief Pop front entity of Cache.
   */
  void PopFrontCache();

  /**
   * @brief Get the texture id of the given frame index
   *
   * @param[in] frameIndex index of the frame.
   * @return reference to the texture id.
   */
  TextureManager::TextureId& GetTextureIdReference(uint32_t frameIndex)
  {
    if(frameIndex == 0u)
    {
      return mFirstFrameTextureId;
    }
    else
    {
      DALI_ASSERT_DEBUG(static_cast<std::size_t>(frameIndex) <= mTextureIds.size() && "Frame index is out of range");
      return mTextureIds[frameIndex - 1u];
    }
  }

  /**
   * @brief Get the texture id of the given frame index
   *
   * @param[in] frameIndex index of the frame.
   * @return texture id.
   */
  const TextureManager::TextureId GetTextureIdFromFrameIndex(uint32_t frameIndex) const
  {
    if(frameIndex == 0u)
    {
      return mFirstFrameTextureId;
    }
    else if(DALI_LIKELY(static_cast<std::size_t>(frameIndex) <= mTextureIds.size()))
    {
      return mTextureIds[frameIndex - 1u];
    }
    else
    {
      return TextureManager::INVALID_TEXTURE_ID;
    }
  }

protected:
  /**
   * @copydoc ImageCache::LoadResultObserver::OnLoadResult()
   */
  void OnLoadResult(LoadRequestObserver& requestObserver, uint32_t frameIndex, bool loadSuccess, TextureUploadObserver::TextureInformation textureInformation) override;

private:
  /**
   * Secondary class to hold readiness and index into url
   */
  struct ImageFrame
  {
    std::shared_ptr<LoadRequestObserver> mLoadObserver;
    uint32_t                             mFrameNumber = 0u;
    bool                                 mReady       = false;
  };

  TextureManager::TextureId              mFirstFrameTextureId;
  std::vector<TextureManager::TextureId> mTextureIds; ///< Texture Ids for each frame of the animated image except the first frame, which is stored in mFirstFrameTextureId

  VisualUrl                    mImageUrl;
  Dali::AnimatedImageLoading   mAnimatedImageLoading;
  uint32_t                     mFrameCount;
  uint32_t                     mCacheSize;
  std::vector<int32_t>         mIntervals;
  std::vector<uint32_t>        mLoadWaitingQueue;
  CircularQueue<ImageFrame>    mQueue;
  TextureManager::ReloadPolicy mReloadPolicy;
  Dali::WrapMode::Type         mWrapModeU : 3;
  Dali::WrapMode::Type         mWrapModeV : 3;
  bool                         mBatchCancelled : 1;
  bool                         mIsSynchronousLoading;
};

} // namespace Internal

} // namespace Toolkit

} //namespace DALI_NAMESPACE

#endif //DALI_TOOLKIT_INTERNAL_ROLLING_ANIMATED_IMAGE_CACHE_H
