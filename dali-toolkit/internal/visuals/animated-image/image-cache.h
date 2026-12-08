#ifndef DALI_TOOLKIT_INTERNAL_IMAGE_CACHE_H
#define DALI_TOOLKIT_INTERNAL_IMAGE_CACHE_H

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
#include <memory>

// INTERNAL INCLUDES
#include <dali-toolkit/internal/texture-manager/texture-manager-impl.h>
#include <dali-toolkit/internal/texture-manager/texture-upload-observer.h>

namespace DALI_NAMESPACE
{
namespace Toolkit
{
namespace Internal
{
class ImageCache : public std::enable_shared_from_this<ImageCache>
{
public:
  class LoadRequestObserver;

  /**
   * @brief Receives the result of a texture load request.
   */
  class LoadResultObserver
  {
  public:
    virtual ~LoadResultObserver() = default;

    /**
     * @brief Informs the cache that one texture load request has completed.
     * @param[in] requestObserver The observer for the completed request.
     * @param[in] frameIndex The requested frame index.
     * @param[in] loadSuccess Whether the texture loaded successfully.
     * @param[in] textureInformation The loaded texture information.
     */
    virtual void OnLoadResult(LoadRequestObserver& requestObserver, uint32_t frameIndex, bool loadSuccess, TextureUploadObserver::TextureInformation textureInformation) = 0;
  };

  /**
   * @brief Observes one texture load request and forwards its result to the cache.
   */
  class LoadRequestObserver : public TextureUploadObserver, public std::enable_shared_from_this<LoadRequestObserver>
  {
  public:
    /**
     * @brief Constructor.
     * @param[in] resultObserver The cache that receives the load result.
     * @param[in] cache The cache to keep alive while forwarding the result.
     * @param[in] frameIndex The requested frame index.
     */
    LoadRequestObserver(LoadResultObserver& resultObserver, std::weak_ptr<ImageCache> cache, uint32_t frameIndex);

    /**
     * @brief Forwards the load result while keeping this observer alive until the callback returns.
     * @param[in] loadSuccess Whether the texture loaded successfully.
     * @param[in] textureInformation The loaded texture information.
     */
    void LoadComplete(bool loadSuccess, TextureInformation textureInformation) override;

  private:
    LoadResultObserver&       mResultObserver;
    std::weak_ptr<ImageCache> mCache;
    uint32_t                  mFrameIndex;
  };

  /**
   * Observer class to inform when the next image is ready
   */
  class FrameReadyObserver
  {
  public:
    /**
     * @brief Informs observer when the next texture set is ready to display
     * @param[in] textureSet The ready texture set
     * @param[in] interval interval(ms) for the frame
     * @param[in] preMultiplied whether the texture is premultied alpha or not.
     */
    virtual void FrameReady(TextureSet textureSet, uint32_t interval, bool preMultiplied) = 0;

  protected:
    ~FrameReadyObserver() = default; // deliberately non-virtual these are transient objects and we don't want to pay for the vtable.
  };

  /**
   * List of URLs
   */
  typedef std::vector<VisualUrl> UrlList;

public:
  /**
   * @brief Constructor.
   * @param[in] textureManager    The texture manager
   * @param[in] size              The width and height to fit the loaded image to.
   * @param[in] samplingMode      The SamplingMode of the resource to load
   * @param[in] maskingData       Masking data whose ownership is transferred to this cache.
   * @param[in] observer          FrameReady observer
   * @param[in] batchSize         The size of a batch to load
   * @param[in] interval          Time interval(ms) between each frame
   * @param[in] preMultiplyOnLoad The flag if image's color should be multiplied by it's alpha
   *
   * This will start loading textures immediately, according to the
   * batch and cache sizes. The cache is as large as the number of urls.
   */
  ImageCache(TextureManager&                    textureManager,
             ImageDimensions                    size,
             Dali::SamplingMode::Type           samplingMode,
             TextureManager::MaskingDataPointer maskingData,
             ImageCache::FrameReadyObserver&    observer,
             uint32_t                           batchSize,
             uint32_t                           interval,
             bool                               preMultiplyOnLoad);

  virtual ~ImageCache();

  /**
   * @brief Get the first frame. If it's not ready, this will trigger the
   * sending of FrameReady() when the image becomes ready.
   *
   * @return TextureSet of the first frame.
   */
  virtual TextureSet FirstFrame() = 0;

  /**
   * @brief Get the Nth frame. If it's not ready, this will trigger the
   * sending of FrameReady() when the image becomes ready.
   *
   * @param[in] frameIndex required frame index to be returned.
   * @return TextureSet of the frame index.
   */
  virtual TextureSet Frame(uint32_t frameIndex) = 0;

  /**
   * @brief Get the interval(ms) of Nth frame.
   *
   * @param[in] frameIndex frame index to get frame interval.
   * @return Time interval in millisecond between frames of frameIndex and frameIndex + 1.
   */
  virtual uint32_t GetFrameInterval(uint32_t frameIndex) const = 0;

  /**
   * @brief Get the current rendered frame index.
   * If there isn't any loaded frame, returns -1.
   *
   * @return Frame index of currently showing frame.
   */
  virtual int32_t GetCurrentFrameIndex() const = 0;

  /**
   * @brief Get total frame count of the animated image file.
   *
   * @return Total frame count of the animated image file.
   */
  virtual int32_t GetTotalFrameCount() const = 0;

  /**
   * @brief Clears animated image cache and remove loaded textures.
   */
  virtual void ClearCache() = 0;

  /**
   * @brief Set default interval(ms) between each frame.
   *
   * @param[in] interval time interval in millisecond to be used as default interval.
   */
  virtual void SetInterval(uint32_t interval);

  /**
   * @brief Update desired size.
   *
   * @param[in] desiredSize size of desired image to be requested.
   */
  virtual void SetDesiredSize(Dali::ImageDimensions desiredSize);

public:
  /**
   * @brief Releases the mask URL external-resource reference and clears the owner.
   * let we make it as static so animated-image-visual could call this helper function too.
   */
  static void ReleaseMaskingData(TextureManager& textureManager, TextureManager::MaskingDataPointer& maskingData);

  /**
   * @brief Get l-value of masking data.
   */
  TextureManager::MaskingDataPointer& GetMaskingData();

  /**
   * @brief Get const l-value of masking data.
   */
  const TextureManager::MaskingDataPointer& GetMaskingData() const;

  /**
   * @brief Transfers masking-data ownership from this cache.
   */
  TextureManager::MaskingDataPointer ReleaseMaskingDataOwnership();

  /**
   * @brief Transfers masking-data ownership to this cache.
   */
  void TakeMaskingDataOwnership(TextureManager::MaskingDataPointer maskingData);

protected:
  TextureManager&                    mTextureManager;
  FrameReadyObserver&                mObserver;
  TextureManager::MaskingDataPointer mMaskingData;
  Dali::ImageDimensions              mDesiredSize;
  uint32_t                           mBatchSize;
  uint32_t                           mInterval;
  TextureManager::LoadState          mLoadState;
  Dali::SamplingMode::Type           mSamplingMode : 5;
  bool                               mPreMultiplyOnLoad : 1;
};

} // namespace Internal
} // namespace Toolkit
} //namespace DALI_NAMESPACE

#endif // DALI_TOOLKIT_INTERNAL_IMAGE_CACHE_H
