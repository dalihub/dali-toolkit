#ifndef DALI_TOOLKIT_INTERNAL_FIXED_IMAGE_CACHE_H
#define DALI_TOOLKIT_INTERNAL_FIXED_IMAGE_CACHE_H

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
#include <memory>

namespace DALI_NAMESPACE
{
namespace Toolkit
{
namespace Internal
{
class FixedImageCache : public ImageCache, public ImageCache::LoadResultObserver
{
public:
  /**
   * Constructor.
   * @param[in] textureManager    The texture manager
   * @param[in] size              The width and height to fit the loaded image to.
   * @param[in] samplingMode      The SamplingMode of the resource to load
   * @param[in] urlList           List of urls to cache
   * @param[in] maskingData       Masking data to be applied.
   * @param[in] observer          FrameReady observer
   * @param[in] batchSize         The size of a batch to load
   * @param[in] interval          Time interval between each frame
   * @param[in] preMultiplyOnLoad The flag if image's color should be multiplied by it's alpha
   * @param[in] reloadPolicy      Whether the first time of each frame load should reuse cache or force reload.
   *
   * This will start loading textures immediately, according to the
   * batch and cache sizes. The cache is as large as the number of urls.
   */
  FixedImageCache(TextureManager&                    textureManager,
                  ImageDimensions                    size,
                  Dali::SamplingMode::Type           samplingMode,
                  const ImageCache::UrlList&         urlList,
                  TextureManager::MaskingDataPointer maskingData,
                  ImageCache::FrameReadyObserver&    observer,
                  uint32_t                           batchSize,
                  uint32_t                           interval,
                  bool                               preMultiplyOnLoad,
                  TextureManager::ReloadPolicy       reloadPolicy = TextureManager::ReloadPolicy::CACHED);

  ~FixedImageCache() override;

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
   * @brief Check whether the frame is ready or not.
   * @param[in] frameIndex The frame index to check the frame is ready or not.
   *
   * @return true if the frame is ready
   */
  bool IsFrameReady(uint32_t frameIndex) const;

  /**
   * @brief Load the next batch of images
   */
  void LoadBatch();

  /**
   * @brief Get the texture set at the input frame index
   * @param[in] frameIndex The frame index to retrieve texture set.
   *
   * @return the texture set of the front of Cache.
   */
  TextureSet GetTextureSet(uint32_t frameIndex) const;

  /**
   * @brief Check if the front frame has become ready - if so, inform observer
   *
   * @param[in] wasReady Readiness before call.
   * @param[in] frameIndex The frame index for this frame
   * @param[in] preMultiplied whether the texture is premultied alpha or not.
   */
  void MakeReady(bool wasReady, uint32_t frameIndex, bool preMultiplied);

protected:
  /**
   * @copydoc ImageCache::LoadResultObserver::OnLoadResult()
   */
  void OnLoadResult(LoadRequestObserver& requestObserver, uint32_t frameIndex, bool loadSuccess, TextureUploadObserver::TextureInformation textureInformation) override;

private:
  const ImageCache::UrlList&                        mImageUrls;
  std::vector<TextureManager::TextureId>            mTextureIds;
  std::vector<bool>                                 mReadyFlags;
  std::vector<std::shared_ptr<LoadRequestObserver>> mLoadObservers;
  std::vector<TextureManager::LoadState>            mLoadStates;
  uint32_t                                          mCurrentFrameIndex;
  bool                                              mBatchCancelled : 1;

  std::unique_ptr<std::vector<TextureManager::ReloadPolicy>> mReloadPolicies; // allocate only if mReloadPolicy is not CACHED
};

} //namespace Internal
} //namespace Toolkit
} //namespace DALI_NAMESPACE

#endif // DALI_TOOLKIT_INTERNAL_FIXED_IMAGE_CACHE_H
