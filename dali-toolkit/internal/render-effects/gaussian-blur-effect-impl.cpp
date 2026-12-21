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
#include <dali-toolkit/internal/render-effects/gaussian-blur-effect-impl.h>

// EXTERNAL INCLUDES
#include <dali/devel-api/actors/actor-devel.h>
#include <dali/integration-api/debug.h>
#include <dali/integration-api/string-utils.h>
#include <dali/integration-api/texture-integ.h>
#include <dali/public-api/actors/custom-actor-impl.h>
#include <dali/public-api/animation/key-frames.h>
#include <dali/public-api/common/dali-utility.h>
#include <dali/public-api/math/math-utils.h>
#include <dali/public-api/render-tasks/render-task-list.h>
#include <dali/public-api/rendering/sampler.h>
#include <dali/public-api/rendering/sampling.h>

#include <locale>

// INTERNAL INCLUDES
#include <dali-toolkit/devel-api/controls/control-depth-index-ranges.h>
#include <dali-toolkit/internal/controls/control/control-renderers.h>
#include <dali-toolkit/public-api/controls/control-impl.h>

using Dali::Integration::ToDaliString;

namespace
{
// Default values
static constexpr float    BLUR_EFFECT_DOWNSCALE_FACTOR = 0.25f;
static constexpr uint32_t BLUR_EFFECT_BLUR_RADIUS      = 40u;

static constexpr float MINIMUM_BLUR_DOWNSCALE_FACTOR   = 0.25f;
static constexpr float MAXIMUM_BLUR_DOWNSCALE_FACTOR   = 1.0f;
static constexpr float MINIMUM_SOURCE_DOWNSCALE_FACTOR = 0.5f;

static constexpr uint32_t MINIMUM_GPU_ARRAY_SIZE = 2u; // GPU cannot handle array size smaller than 2.

static constexpr std::string_view UNIFORM_BLUR_STRENGTH_NAME("uAnimationRatio");
static constexpr std::string_view UNIFORM_BLUR_OPACITY_NAME("uOpacity");
static constexpr std::string_view UNIFORM_BLUR_OFFSET_DIRECTION_NAME("uOffsetDirection");

bool IsIntermediateDownsampleRequired(float downscaleFactor)
{
  return downscaleFactor < MINIMUM_SOURCE_DOWNSCALE_FACTOR;
}

inline static Dali::Sampler GetCachedLinearSampler()
{
  thread_local static Dali::Sampler gLinearSampler;
  if(!gLinearSampler)
  {
    gLinearSampler = Dali::Sampler::New();
    gLinearSampler.SetFilterMode(Dali::FilterMode::LINEAR, Dali::FilterMode::LINEAR);
    gLinearSampler.SetWrapMode(Dali::WrapMode::MIRRORED_REPEAT, Dali::WrapMode::MIRRORED_REPEAT);
  }
  return gLinearSampler;
}
} // namespace

namespace DALI_NAMESPACE
{
namespace Toolkit
{
namespace Internal
{
#ifdef DEBUG_ENABLED
extern Debug::Filter* gRenderEffectLogFilter; ///< Define at render-effect-impl.cpp
#endif

GaussianBlurEffectImpl::GaussianBlurEffectImpl()
: GaussianBlurEffectImpl(BLUR_EFFECT_BLUR_RADIUS)
{
}

GaussianBlurEffectImpl::GaussianBlurEffectImpl(uint32_t blurRadius)
: RenderEffectImpl(),
  mInternalRoot(Actor::New()),
  mDownscaleFactor(BLUR_EFFECT_DOWNSCALE_FACTOR),
  mBlurRadius(blurRadius),
  mBlurStrength(1.0f),
  mSkipBlur(false),
  mBlurOnce(false),
  mBlurStrengthAnimationActive(false),
  mZeroStrengthBypass(false)
{
  SetDitherNoiseStrength(0.1f);
  UpdateDownscaledBlurRadius(mDownscaleFactor);
}

GaussianBlurEffectImpl::~GaussianBlurEffectImpl()
{
}

GaussianBlurEffectImplPtr GaussianBlurEffectImpl::New()
{
  return GaussianBlurEffectImpl::New(BLUR_EFFECT_BLUR_RADIUS);
}

GaussianBlurEffectImplPtr GaussianBlurEffectImpl::New(uint32_t blurRadius)
{
  GaussianBlurEffectImplPtr handle = new GaussianBlurEffectImpl(blurRadius);
  handle->Initialize();
  return handle;
}

OffScreenRenderable::Type GaussianBlurEffectImpl::GetOffScreenRenderableType() const
{
  return (mSkipBlur || mZeroStrengthBypass) ? OffScreenRenderable::Type::NONE : OffScreenRenderable::Type::FORWARD;
}

void GaussianBlurEffectImpl::GetOffScreenRenderTasks(Dali::Vector<Dali::RenderTask>& tasks, bool isForward)
{
  if(isForward)
  {
    if(mSourceRenderTask)
    {
      tasks.PushBack(mSourceRenderTask);
    }
    if(mDownsampleTask)
    {
      tasks.PushBack(mDownsampleTask);
    }
    if(mHorizontalBlurTask)
    {
      tasks.PushBack(mHorizontalBlurTask);
    }
    if(mVerticalBlurTask)
    {
      tasks.PushBack(mVerticalBlurTask);
    }
  }
}

void GaussianBlurEffectImpl::SetBlurOnce(bool blurOnce)
{
  mBlurOnce = blurOnce;

  if(!mSkipBlur && IsActivated())
  {
    if(!mSourceRenderTask || !mHorizontalBlurTask || !mVerticalBlurTask)
    {
      OnRefresh();
    }
    else
    {
      if(mBlurOnce)
      {
        mSourceRenderTask.SetRefreshRate(RenderTask::REFRESH_ONCE);
        if(mDownsampleTask)
        {
          mDownsampleTask.SetRefreshRate(RenderTask::REFRESH_ONCE);
        }
        mHorizontalBlurTask.SetRefreshRate(RenderTask::REFRESH_ONCE);
        mVerticalBlurTask.SetRefreshRate(RenderTask::REFRESH_ONCE);
        if(mVerticalBlurTask.FinishedSignal().Empty())
        {
          mVerticalBlurTask.FinishedSignal().Connect(this, &GaussianBlurEffectImpl::OnRenderFinished);
        }
      }
      else
      {
        if(!mVerticalBlurTask.FinishedSignal().Empty())
        {
          mVerticalBlurTask.FinishedSignal().Disconnect(this, &GaussianBlurEffectImpl::OnRenderFinished);
        }
        mSourceRenderTask.SetRefreshRate(RenderTask::REFRESH_ALWAYS);
        if(mDownsampleTask)
        {
          mDownsampleTask.SetRefreshRate(RenderTask::REFRESH_ALWAYS);
        }
        mHorizontalBlurTask.SetRefreshRate(RenderTask::REFRESH_ALWAYS);
        mVerticalBlurTask.SetRefreshRate(RenderTask::REFRESH_ALWAYS);
      }
    }
  }
}

bool GaussianBlurEffectImpl::GetBlurOnce() const
{
  return mBlurOnce;
}

void GaussianBlurEffectImpl::SetBlurRadius(uint32_t blurRadius)
{
  if(mBlurRadius != blurRadius)
  {
    if(!mSkipBlur && IsActivated())
    {
      OnDeactivate();
    }

    mBlurRadius = blurRadius;
    UpdateDownscaledBlurRadius((mBlurStrengthAnimationActive || !Dali::Equals(mBlurStrength, 1.0f)) ? 1.0f : mDownscaleFactor);

    if(DALI_UNLIKELY(mSkipBlur))
    {
      return;
    }

    Renderer horizontalBlurRenderer = GaussianBlurAlgorithm::CreateRenderer(mDownscaledBlurRadius);
    mHorizontalBlurActor.RemoveRenderer(0u);
    mHorizontalBlurActor.AddRenderer(horizontalBlurRenderer);

    Renderer verticalBlurRenderer = GaussianBlurAlgorithm::CreateRenderer(mDownscaledBlurRadius);
    mVerticalBlurActor.RemoveRenderer(0u);
    mVerticalBlurActor.AddRenderer(verticalBlurRenderer);

    if(!mSkipBlur && IsActivated())
    {
      OnActivate();
    }
  }
}

uint32_t GaussianBlurEffectImpl::GetBlurRadius() const
{
  return mBlurRadius;
}

void GaussianBlurEffectImpl::SetBlurDownscaleFactor(float downscaleFactor)
{
  downscaleFactor = Dali::Clamp(downscaleFactor, MINIMUM_BLUR_DOWNSCALE_FACTOR, MAXIMUM_BLUR_DOWNSCALE_FACTOR);

  if(mDownscaleFactor != downscaleFactor)
  {
    if(!mSkipBlur && IsActivated())
    {
      OnDeactivate();
    }

    mDownscaleFactor = downscaleFactor;
    UpdateDownscaledBlurRadius((mBlurStrengthAnimationActive || !Dali::Equals(mBlurStrength, 1.0f)) ? 1.0f : mDownscaleFactor);

    if(DALI_UNLIKELY(mSkipBlur))
    {
      return;
    }

    Renderer horizontalBlurRenderer = GaussianBlurAlgorithm::CreateRenderer(mDownscaledBlurRadius);
    mHorizontalBlurActor.RemoveRenderer(0u);
    mHorizontalBlurActor.AddRenderer(horizontalBlurRenderer);

    Renderer verticalBlurRenderer = GaussianBlurAlgorithm::CreateRenderer(mDownscaledBlurRadius);
    mVerticalBlurActor.RemoveRenderer(0u);
    mVerticalBlurActor.AddRenderer(verticalBlurRenderer);

    if(!mSkipBlur && IsActivated())
    {
      OnActivate();
    }
  }
}

float GaussianBlurEffectImpl::GetBlurDownscaleFactor() const
{
  return mDownscaleFactor;
}

void GaussianBlurEffectImpl::SetDitherNoiseStrength(float strength)
{
  RenderEffectImpl::SetDitherNoiseStrength(strength);
}

float GaussianBlurEffectImpl::GetDitherNoiseStrength() const
{
  return RenderEffectImpl::GetDitherNoiseStrength();
}

void GaussianBlurEffectImpl::AddBlurStrengthAnimation(Animation& animation, AlphaFunction alphaFunction, TimePeriod timePeriod, float fromValue, float toValue)
{
  if(DALI_UNLIKELY(mSkipBlur))
  {
    DALI_LOG_ERROR("Blur radius is too small. Blur animation will be ignored.");
    return;
  }

  if(mBlurOnce)
  {
    DALI_LOG_ERROR("This blur effect is set to render only once, so the animation will be ignored. Call SetBlurOnce(false) to render it every frame.");
    return;
  }

  fromValue = Dali::Clamp(fromValue, 0.0f, 1.0f);
  toValue   = Dali::Clamp(toValue, 0.0f, 1.0f);

  mBlurStrengthAnimationActive = true;
  ApplyInternalDownscaleFactor(1.0f);

  KeyFrames keyFrames = KeyFrames::New();
  keyFrames.Add(0.0f, fromValue);
  keyFrames.Add(1.0f, toValue);

  Property::Index horizontalAnimationIndex = mHorizontalBlurActor.GetPropertyIndex(UNIFORM_BLUR_STRENGTH_NAME.data());
  animation.AnimateBetween(Property(mHorizontalBlurActor, horizontalAnimationIndex), keyFrames, alphaFunction, timePeriod);
  Property::Index verticalAnimationIndex = mVerticalBlurActor.GetPropertyIndex(UNIFORM_BLUR_STRENGTH_NAME.data());
  animation.AnimateBetween(Property(mVerticalBlurActor, verticalAnimationIndex), keyFrames, alphaFunction, timePeriod);

  animation.FinishedSignal().Connect(this, &GaussianBlurEffectImpl::OnBlurStrengthAnimationFinished);
}

void GaussianBlurEffectImpl::AddBlurOpacityAnimation(Animation& animation, AlphaFunction alphaFunction, TimePeriod timePeriod, float fromValue, float toValue)
{
  if(DALI_UNLIKELY(mSkipBlur))
  {
    DALI_LOG_ERROR("Blur radius is too small. Blur animation will be ignored.");
    return;
  }
  if(mBlurOnce)
  {
    DALI_LOG_ERROR("This blur effect is set to render only once, so the animation will be ignored. Call SetBlurOnce(false) to render it every frame.");
    return;
  }

  fromValue = Dali::Clamp(fromValue, 0.0f, 1.0f);
  toValue   = Dali::Clamp(toValue, 0.0f, 1.0f);

  KeyFrames keyFrames = KeyFrames::New();
  keyFrames.Add(0.0f, fromValue);
  keyFrames.Add(1.0f, toValue);

  Property::Index horizontalAnimationIndex = mHorizontalBlurActor.GetPropertyIndex(UNIFORM_BLUR_OPACITY_NAME.data());
  animation.AnimateBetween(Property(mHorizontalBlurActor, horizontalAnimationIndex), keyFrames, alphaFunction, timePeriod);
  Property::Index verticalAnimationIndex = mVerticalBlurActor.GetPropertyIndex(UNIFORM_BLUR_OPACITY_NAME.data());
  animation.AnimateBetween(Property(mVerticalBlurActor, verticalAnimationIndex), keyFrames, alphaFunction, timePeriod);
}

void GaussianBlurEffectImpl::OnInitialize()
{
  // Create blur actors
  {
    mInternalRoot.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);

    Renderer downsampleRenderer = CreateRenderer(BASIC_VERTEX_SOURCE, BASIC_FRAGMENT_SOURCE);
    downsampleRenderer.SetProperty(Dali::Renderer::Property::BLEND_PRE_MULTIPLIED_ALPHA, true);
    downsampleRenderer.GetTextures().SetSampler(0u, GetCachedLinearSampler());
    mDownsampleActor = Actor::New();
    mDownsampleActor.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
    mDownsampleActor.AddRenderer(downsampleRenderer);

    mInternalRoot.Add(mDownsampleActor);

    // Create an actor for performing a vertical blur on the texture
    Renderer horizontalBlurRenderer = GaussianBlurAlgorithm::CreateRenderer(mDownscaledBlurRadius);
    mHorizontalBlurActor            = Actor::New();
    mHorizontalBlurActor.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
    mHorizontalBlurActor.AddRenderer(horizontalBlurRenderer);

    mHorizontalBlurActor.RegisterProperty(UNIFORM_BLUR_OPACITY_NAME.data(), 1.0f);
    mHorizontalBlurActor.RegisterProperty(UNIFORM_BLUR_STRENGTH_NAME.data(), 1.0f);

    mInternalRoot.Add(mHorizontalBlurActor);

    // Create an actor for performing a vertical blur on the texture
    Renderer verticalBlurRenderer = GaussianBlurAlgorithm::CreateRenderer(mDownscaledBlurRadius);
    mVerticalBlurActor            = Actor::New();
    mVerticalBlurActor.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
    mVerticalBlurActor.AddRenderer(verticalBlurRenderer);

    mVerticalBlurActor.RegisterProperty(UNIFORM_BLUR_OPACITY_NAME.data(), 1.0f);
    mVerticalBlurActor.RegisterProperty(UNIFORM_BLUR_STRENGTH_NAME.data(), 1.0f);

    mInternalRoot.Add(mVerticalBlurActor);
  }
}

void GaussianBlurEffectImpl::OnActivate()
{
  if(DALI_UNLIKELY(mSkipBlur || mZeroStrengthBypass))
  {
    return;
  }

  Toolkit::Control ownerControl = GetOwnerControl();
  DALI_ASSERT_ALWAYS(ownerControl && "Set the owner of RenderEffect before you activate.");

  // Reset animation properties
  mHorizontalBlurActor.RegisterProperty(UNIFORM_BLUR_OPACITY_NAME.data(), 1.0f);
  mHorizontalBlurActor.RegisterProperty(UNIFORM_BLUR_STRENGTH_NAME.data(), 1.0f);
  mVerticalBlurActor.RegisterProperty(UNIFORM_BLUR_OPACITY_NAME.data(), 1.0f);
  mVerticalBlurActor.RegisterProperty(UNIFORM_BLUR_STRENGTH_NAME.data(), 1.0f);

  // Get size
  Vector2 size = GetTargetSize();
  DALI_LOG_INFO(gRenderEffectLogFilter, Debug::General, "[GaussianBlurEffect:%p] OnActivated! [ID:%d][size:%fx%f] [radius:%u, scale:%f, downscaledRadius:%u=%u*%f]\n", this, ownerControl ? ownerControl.GetProperty<int>(Actor::Property::ID) : -1, size.x, size.y, mBlurRadius, mDownscaleFactor, mDownscaledBlurRadius, mInternalBlurRadius, mInternalDownscaleFactor);

  bool        useIntermediateDownsample = IsIntermediateDownsampleRequired(mInternalDownscaleFactor);
  const float sourceDownscaleFactor     = useIntermediateDownsample ? MINIMUM_SOURCE_DOWNSCALE_FACTOR : mInternalDownscaleFactor;

  uint32_t sourceDownsampledWidth  = Max(static_cast<uint32_t>(size.width * sourceDownscaleFactor), 1u);
  uint32_t sourceDownsampledHeight = Max(static_cast<uint32_t>(size.height * sourceDownscaleFactor), 1u);
  uint32_t downsampledWidth        = Max(static_cast<uint32_t>(size.width * mInternalDownscaleFactor), 1u);
  uint32_t downsampledHeight       = Max(static_cast<uint32_t>(size.height * mInternalDownscaleFactor), 1u);
  useIntermediateDownsample        = sourceDownsampledWidth != downsampledWidth || sourceDownsampledHeight != downsampledHeight;

  // Set size
  if(!mCamera)
  {
    mCamera = CameraActor::New();
    mCamera.SetInvertYAxis(true);
    mCamera.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
    mCamera.SetProperty(Actor::Property::PIVOT, Pivot::CENTER);
    mCamera.SetType(Dali::Camera::FREE_LOOK);
    mInternalRoot.Add(mCamera);
  }
  mCamera.SetPerspectiveProjection(GetTargetSize());

  if(!mRenderDownsampledCamera)
  {
    mRenderDownsampledCamera = CameraActor::New();
    mRenderDownsampledCamera.SetInvertYAxis(true);
    mRenderDownsampledCamera.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
    mRenderDownsampledCamera.SetProperty(Actor::Property::PIVOT, Pivot::CENTER);
    mRenderDownsampledCamera.SetType(Dali::Camera::FREE_LOOK);
    mInternalRoot.Add(mRenderDownsampledCamera);
  }
  mRenderDownsampledCamera.SetPerspectiveProjection(Size(downsampledWidth, downsampledHeight));

  mDownsampleActor.SetProperty(Actor::Property::VISIBLE, useIntermediateDownsample);
  if(useIntermediateDownsample)
  {
    mDownsampleActor.SetProperty(Actor::Property::SIZE, Vector2(downsampledWidth, downsampledHeight));
  }
  mHorizontalBlurActor.SetProperty(Actor::Property::SIZE, Vector2(downsampledWidth, downsampledHeight));
  mVerticalBlurActor.SetProperty(Actor::Property::SIZE, Vector2(downsampledWidth, downsampledHeight));

  // Set blur
  CreateFrameBuffers(ImageDimensions(sourceDownsampledWidth, sourceDownsampledHeight), ImageDimensions(downsampledWidth, downsampledHeight));
  CreateRenderTasks(GetSceneHolder(), ownerControl, sourceDownscaleFactor);

  // Reset shader constants
  auto&    blurShader             = GaussianBlurAlgorithm::GetGaussianBlurShader(mDownscaledBlurRadius);
  Renderer horizontalBlurRenderer = mHorizontalBlurActor.GetRendererAt(0);
  horizontalBlurRenderer.SetShader(blurShader);
  SetRendererTexture(horizontalBlurRenderer, useIntermediateDownsample ? mDownsampledInputFrameBuffer : mInputFrameBuffer);
  horizontalBlurRenderer.RegisterProperty(UNIFORM_BLUR_OFFSET_DIRECTION_NAME.data(), Vector2(1.0f / downsampledWidth, 0.0f));

  Renderer verticalBlurRenderer = mVerticalBlurActor.GetRendererAt(0);
  verticalBlurRenderer.SetShader(blurShader);
  SetRendererTexture(verticalBlurRenderer, mTemporaryFrameBuffer);
  verticalBlurRenderer.RegisterProperty(UNIFORM_BLUR_OFFSET_DIRECTION_NAME.data(), Vector2(0.0f, 1.0f / downsampledHeight));

  // Inject blurred output to control
  Renderer targetRenderer = GetTargetRenderer();
  targetRenderer.SetProperty(Dali::Renderer::Property::DEPTH_INDEX, Dali::Toolkit::DepthIndex::FOREGROUND_EFFECT);
  ownerControl.AddCacheRenderer(targetRenderer);
  ownerControl.GetImplementation().RegisterOffScreenRenderableType(GetOffScreenRenderableType());
  SetRendererTexture(targetRenderer, mBlurredOutputFrameBuffer);

  ownerControl.Add(mInternalRoot);

  // Reorder render task
  // TODO : Can we remove this GetImplementation?
  GetImplementation(ownerControl).RequestRenderTaskReorder();
}

void GaussianBlurEffectImpl::OnDeactivate()
{
  if(DALI_UNLIKELY(mSkipBlur || mZeroStrengthBypass))
  {
    return;
  }

  Renderer targetRenderer = GetTargetRenderer();
  SetRendererTexture(targetRenderer, Dali::Texture());
  if(mDownsampleActor)
  {
    SetRendererTexture(mDownsampleActor.GetRendererAt(0), Dali::Texture());
  }
  SetRendererTexture(mHorizontalBlurActor.GetRendererAt(0), Dali::Texture());
  SetRendererTexture(mVerticalBlurActor.GetRendererAt(0), Dali::Texture());

  auto ownerControl = GetOwnerControl();
  if(DALI_LIKELY(ownerControl))
  {
    ownerControl.RemoveCacheRenderer(targetRenderer);
    ownerControl.GetImplementation().UnregisterOffScreenRenderableType(GetOffScreenRenderableType());
  }
  DALI_LOG_INFO(gRenderEffectLogFilter, Debug::General, "[GaussianBlurEffect:%p] OnDeactivated! [ID:%d]\n", this, ownerControl ? ownerControl.GetProperty<int>(Actor::Property::ID) : -1);

  mInternalRoot.Unparent();

  DestroyFrameBuffers();
  DestroyRenderTasks();
}

void GaussianBlurEffectImpl::OnRefresh()
{
  if(DALI_UNLIKELY(mSkipBlur || mZeroStrengthBypass))
  {
    return;
  }

  // Reset animation properties
  mHorizontalBlurActor.RegisterProperty(UNIFORM_BLUR_OPACITY_NAME.data(), 1.0f);
  mHorizontalBlurActor.RegisterProperty(UNIFORM_BLUR_STRENGTH_NAME.data(), 1.0f);
  mVerticalBlurActor.RegisterProperty(UNIFORM_BLUR_OPACITY_NAME.data(), 1.0f);
  mVerticalBlurActor.RegisterProperty(UNIFORM_BLUR_STRENGTH_NAME.data(), 1.0f);

  DestroyFrameBuffers();

  Vector2     size                      = GetTargetSize();
  bool        useIntermediateDownsample = IsIntermediateDownsampleRequired(mInternalDownscaleFactor);
  const float sourceDownscaleFactor     = useIntermediateDownsample ? MINIMUM_SOURCE_DOWNSCALE_FACTOR : mInternalDownscaleFactor;

  uint32_t sourceDownsampledWidth  = Max(static_cast<uint32_t>(size.width * sourceDownscaleFactor), 1u);
  uint32_t sourceDownsampledHeight = Max(static_cast<uint32_t>(size.height * sourceDownscaleFactor), 1u);
  uint32_t downsampledWidth        = Max(static_cast<uint32_t>(size.width * mInternalDownscaleFactor), 1u);
  uint32_t downsampledHeight       = Max(static_cast<uint32_t>(size.height * mInternalDownscaleFactor), 1u);
  useIntermediateDownsample        = sourceDownsampledWidth != downsampledWidth || sourceDownsampledHeight != downsampledHeight;

  // Set size
  mCamera.SetPerspectiveProjection(size);
  mRenderDownsampledCamera.SetPerspectiveProjection(Size(downsampledWidth, downsampledHeight));
  mDownsampleActor.SetProperty(Actor::Property::VISIBLE, useIntermediateDownsample);
  if(useIntermediateDownsample)
  {
    mDownsampleActor.SetProperty(Actor::Property::SIZE, Vector2(downsampledWidth, downsampledHeight));
  }
  mHorizontalBlurActor.SetProperty(Actor::Property::SIZE, Vector2(downsampledWidth, downsampledHeight));
  mVerticalBlurActor.SetProperty(Actor::Property::SIZE, Vector2(downsampledWidth, downsampledHeight));

  // Reset buffers and renderers
  CreateFrameBuffers(ImageDimensions(sourceDownsampledWidth, sourceDownsampledHeight), ImageDimensions(downsampledWidth, downsampledHeight));

  const bool recreateRenderTasks = !mSourceRenderTask || !mHorizontalBlurTask || !mVerticalBlurTask ||
                                   (static_cast<bool>(mDownsampleTask) != useIntermediateDownsample);
  if(recreateRenderTasks)
  {
    Toolkit::Control ownerControl = GetOwnerControl();
    if(!mSourceRenderTask)
    {
      ownerControl.Add(mInternalRoot);
    }
    else
    {
      DestroyRenderTasks();
    }
    CreateRenderTasks(GetSceneHolder(), ownerControl, sourceDownscaleFactor);
    GetImplementation(ownerControl).RequestRenderTaskReorder();
  }
  else
  {
    mSourceRenderTask.SetFrameBuffer(mInputFrameBuffer);
    mSourceRenderTask.SetProperty(Dali::RenderTask::Property::RENDERED_SCALE_FACTOR, sourceDownscaleFactor);
    if(mDownsampleTask)
    {
      mDownsampleTask.SetFrameBuffer(mDownsampledInputFrameBuffer);
    }
    mHorizontalBlurTask.SetFrameBuffer(mTemporaryFrameBuffer);
    mVerticalBlurTask.SetFrameBuffer(mBlurredOutputFrameBuffer);
  }

  if(useIntermediateDownsample)
  {
    SetRendererTexture(mDownsampleActor.GetRendererAt(0), mInputFrameBuffer);
  }

  Renderer horizontalBlurRenderer = mHorizontalBlurActor.GetRendererAt(0);
  SetRendererTexture(horizontalBlurRenderer, useIntermediateDownsample ? mDownsampledInputFrameBuffer : mInputFrameBuffer);
  horizontalBlurRenderer.RegisterProperty(UNIFORM_BLUR_OFFSET_DIRECTION_NAME.data(), Vector2(1.0f / downsampledWidth, 0.0f));

  Renderer verticalBlurRenderer = mVerticalBlurActor.GetRendererAt(0);
  SetRendererTexture(verticalBlurRenderer, mTemporaryFrameBuffer);
  verticalBlurRenderer.RegisterProperty(UNIFORM_BLUR_OFFSET_DIRECTION_NAME.data(), Vector2(0.0f, 1.0f / downsampledHeight));

  SetRendererTexture(GetTargetRenderer(), mBlurredOutputFrameBuffer);
}

void GaussianBlurEffectImpl::CreateFrameBuffers(const ImageDimensions inputSize, const ImageDimensions downsampledSize)
{
  uint32_t inputWidth        = inputSize.GetWidth();
  uint32_t inputHeight       = inputSize.GetHeight();
  uint32_t downsampledWidth  = downsampledSize.GetWidth();
  uint32_t downsampledHeight = downsampledSize.GetHeight();

  // buffer to draw input texture
  mInputFrameBuffer              = FrameBuffer::New(inputWidth, inputHeight, FrameBuffer::Attachment::AUTO);
  Texture inputBackgroundTexture = Texture::New(TextureType::TEXTURE_2D, Dali::Pixel::RGBA8888, inputWidth, inputHeight);

  const bool useIntermediateDownsample = inputWidth != downsampledWidth || inputHeight != downsampledHeight;
  Texture    downsampledInputTexture;
  if(useIntermediateDownsample)
  {
    // buffer to draw downsampled input texture
    mDownsampledInputFrameBuffer = FrameBuffer::New(downsampledWidth, downsampledHeight, FrameBuffer::Attachment::NONE);
    downsampledInputTexture      = Texture::New(TextureType::TEXTURE_2D, Dali::Pixel::RGBA8888, downsampledWidth, downsampledHeight);
  }

  // buffer to draw half-blurred output
  mTemporaryFrameBuffer    = FrameBuffer::New(downsampledWidth, downsampledHeight, FrameBuffer::Attachment::NONE);
  Texture temporaryTexture = Texture::New(TextureType::TEXTURE_2D, Dali::Pixel::RGBA8888, downsampledWidth, downsampledHeight);

  // buffer to draw blurred output
  mBlurredOutputFrameBuffer = FrameBuffer::New(downsampledWidth, downsampledHeight, FrameBuffer::Attachment::NONE);
  Texture sourceTexture     = Texture::New(TextureType::TEXTURE_2D, Dali::Pixel::RGBA8888, downsampledWidth, downsampledHeight);

  if(DALI_UNLIKELY(Dali::Integration::IsGpuMemoryProfileEnabled()))
  {
    {
      std::ostringstream oss;
      oss.imbue(std::locale::classic());
      oss << "GaussianBlurEffect r:" << mBlurRadius << " d:" << mDownscaleFactor << " once: " << mBlurOnce;
      std::string prefix = oss.str();

      Dali::Integration::TextureUploadWithContent(inputBackgroundTexture, Dali::PixelData(), ToDaliString(prefix + "(1)"), Dali::Integration::TextureContextTypeHint::FBO_ATTACHED_COLOR_TEXTURE, true);
      if(useIntermediateDownsample)
      {
        Dali::Integration::TextureUploadWithContent(downsampledInputTexture, Dali::PixelData(), ToDaliString(prefix + "(2)"), Dali::Integration::TextureContextTypeHint::FBO_ATTACHED_COLOR_TEXTURE, true);
        Dali::Integration::TextureUploadWithContent(temporaryTexture, Dali::PixelData(), ToDaliString(prefix + "(3)"), Dali::Integration::TextureContextTypeHint::FBO_ATTACHED_COLOR_TEXTURE, true);
        Dali::Integration::TextureUploadWithContent(sourceTexture, Dali::PixelData(), ToDaliString(prefix + "(4)"), Dali::Integration::TextureContextTypeHint::FBO_ATTACHED_COLOR_TEXTURE, true);
      }
      else
      {
        Dali::Integration::TextureUploadWithContent(temporaryTexture, Dali::PixelData(), ToDaliString(prefix + "(2)"), Dali::Integration::TextureContextTypeHint::FBO_ATTACHED_COLOR_TEXTURE, true);
        Dali::Integration::TextureUploadWithContent(sourceTexture, Dali::PixelData(), ToDaliString(prefix + "(3)"), Dali::Integration::TextureContextTypeHint::FBO_ATTACHED_COLOR_TEXTURE, true);
      }
    }
  }

  mInputFrameBuffer.AttachColorTexture(inputBackgroundTexture);
  if(useIntermediateDownsample)
  {
    mDownsampledInputFrameBuffer.AttachColorTexture(downsampledInputTexture);
  }
  mTemporaryFrameBuffer.AttachColorTexture(temporaryTexture);
  mBlurredOutputFrameBuffer.AttachColorTexture(sourceTexture);
}

void GaussianBlurEffectImpl::DestroyFrameBuffers()
{
  mInputFrameBuffer.Reset();
  mDownsampledInputFrameBuffer.Reset();
  mTemporaryFrameBuffer.Reset();
  mBlurredOutputFrameBuffer.Reset();
}

void GaussianBlurEffectImpl::CreateRenderTasks(Dali::Integration::SceneHolder sceneHolder, const Toolkit::Control sourceControl, float sourceDownscaleFactor)
{
  RenderTaskList taskList = sceneHolder.GetRenderTaskList();

  // draw input texture
  mSourceRenderTask = taskList.CreateTask();
  mSourceRenderTask.SetSourceActor(sourceControl); // -> should use cache renderer
  mSourceRenderTask.SetExclusive(true);
  mSourceRenderTask.SetInputEnabled(true);
  mSourceRenderTask.SetScreenToFrameBufferMappingActor(sourceControl);
  mSourceRenderTask.SetCameraActor(mCamera);
  mSourceRenderTask.SetFrameBuffer(mInputFrameBuffer);
  mSourceRenderTask.SetRenderPassTag(GetRenderPassTag());

  // Clear inputBackgroundTexture as scene holder
  mSourceRenderTask.SetClearEnabled(true);
  mSourceRenderTask.SetClearColor(Color::TRANSPARENT);
  mSourceRenderTask.SetProperty(Dali::RenderTask::Property::RENDERED_SCALE_FACTOR, sourceDownscaleFactor);

  if(mDownsampledInputFrameBuffer)
  {
    // draw downsampled input texture
    mDownsampleTask = taskList.CreateTask();
    mDownsampleTask.SetSourceActor(mDownsampleActor);
    mDownsampleTask.SetExclusive(true);
    mDownsampleTask.SetInputEnabled(false);
    mDownsampleTask.SetCameraActor(mRenderDownsampledCamera);
    mDownsampleTask.SetFrameBuffer(mDownsampledInputFrameBuffer);

    // Clear downsampledInputTexture as Transparent.
    mDownsampleTask.SetClearEnabled(true);
    mDownsampleTask.SetClearColor(Color::TRANSPARENT);
    SetRendererTexture(mDownsampleActor.GetRendererAt(0), mInputFrameBuffer);
  }

  // draw half-blurred output
  mHorizontalBlurTask = taskList.CreateTask();
  mHorizontalBlurTask.SetSourceActor(mHorizontalBlurActor);
  mHorizontalBlurTask.SetExclusive(true);
  mHorizontalBlurTask.SetInputEnabled(false); ///< Input is handled by the source task's mapping actor.
  mHorizontalBlurTask.SetCameraActor(mRenderDownsampledCamera);
  mHorizontalBlurTask.SetFrameBuffer(mTemporaryFrameBuffer);

  // Clear temporaryTexture as Transparent.
  mHorizontalBlurTask.SetClearEnabled(true);
  mHorizontalBlurTask.SetClearColor(Color::TRANSPARENT);

  // draw blurred output
  mVerticalBlurTask = taskList.CreateTask();
  mVerticalBlurTask.SetSourceActor(mVerticalBlurActor);
  mVerticalBlurTask.SetExclusive(true);
  mVerticalBlurTask.SetInputEnabled(false); ///< Input is handled by the source task's mapping actor.
  mVerticalBlurTask.SetCameraActor(mRenderDownsampledCamera);
  mVerticalBlurTask.SetFrameBuffer(mBlurredOutputFrameBuffer);

  // Clear sourceTexture as Transparent.
  mVerticalBlurTask.SetClearEnabled(true);
  mVerticalBlurTask.SetClearColor(Color::TRANSPARENT);
  mVerticalBlurTask.SetProperty(Dali::RenderTask::Property::RENDERED_SCALE_FACTOR, 1.0f / Max(mInternalDownscaleFactor, Dali::Math::MACHINE_EPSILON_1000));

  // Adjust refresh rate
  if(mBlurOnce)
  {
    mSourceRenderTask.SetRefreshRate(RenderTask::REFRESH_ONCE);
    if(mDownsampleTask)
    {
      mDownsampleTask.SetRefreshRate(RenderTask::REFRESH_ONCE);
    }
    mHorizontalBlurTask.SetRefreshRate(RenderTask::REFRESH_ONCE);
    mVerticalBlurTask.SetRefreshRate(RenderTask::REFRESH_ONCE);

    mVerticalBlurTask.FinishedSignal().Connect(this, &GaussianBlurEffectImpl::OnRenderFinished);
  }
  else
  {
    mSourceRenderTask.SetRefreshRate(RenderTask::REFRESH_ALWAYS);
    if(mDownsampleTask)
    {
      mDownsampleTask.SetRefreshRate(RenderTask::REFRESH_ALWAYS);
    }
    mHorizontalBlurTask.SetRefreshRate(RenderTask::REFRESH_ALWAYS);
    mVerticalBlurTask.SetRefreshRate(RenderTask::REFRESH_ALWAYS);
  }
}

void GaussianBlurEffectImpl::DestroyRenderTasks()
{
  auto sceneHolder = GetSceneHolder();
  if(DALI_LIKELY(sceneHolder))
  {
    RenderTaskList taskList = sceneHolder.GetRenderTaskList();
    taskList.RemoveTask(mHorizontalBlurTask);
    taskList.RemoveTask(mVerticalBlurTask);
    if(mDownsampleTask)
    {
      taskList.RemoveTask(mDownsampleTask);
    }
    taskList.RemoveTask(mSourceRenderTask);
  }

  mHorizontalBlurTask.Reset();
  mVerticalBlurTask.Reset();
  mDownsampleTask.Reset();
  mSourceRenderTask.Reset();
}

void GaussianBlurEffectImpl::OnRenderFinished(Dali::RenderTask renderTask)
{
  if(DALI_LIKELY(mVerticalBlurTask == renderTask))
  {
    auto sceneHolder = GetSceneHolder();
    if(DALI_LIKELY(sceneHolder))
    {
      RenderTaskList taskList = sceneHolder.GetRenderTaskList();
      taskList.RemoveTask(mHorizontalBlurTask);
      taskList.RemoveTask(mVerticalBlurTask);
      if(mDownsampleTask)
      {
        taskList.RemoveTask(mDownsampleTask);
      }
    }

    mHorizontalBlurTask.Reset();
    mVerticalBlurTask.Reset();
    mDownsampleTask.Reset();

    // Keep only the source task as the exclusive-rendering marker. The empty
    // framebuffer releases the source image while the owner keeps displaying
    // the final texture held by its cache renderer.
    mSourceRenderTask.SetFrameBuffer(FrameBuffer());

    if(mDownsampleActor)
    {
      SetRendererTexture(mDownsampleActor.GetRendererAt(0u), Dali::Texture());
    }
    SetRendererTexture(mHorizontalBlurActor.GetRendererAt(0u), Dali::Texture());
    SetRendererTexture(mVerticalBlurActor.GetRendererAt(0u), Dali::Texture());
    DestroyFrameBuffers();

    mFinishedSignal.Emit();
  }
}

void GaussianBlurEffectImpl::ApplyInternalDownscaleFactor(float downscaleFactor)
{
  downscaleFactor = Dali::Clamp(downscaleFactor, MINIMUM_BLUR_DOWNSCALE_FACTOR, MAXIMUM_BLUR_DOWNSCALE_FACTOR);
  if(Dali::Equals(mInternalDownscaleFactor, downscaleFactor) && !mZeroStrengthBypass)
  {
    return;
  }

  const bool reactivate = IsActivated();
  if(reactivate && !mZeroStrengthBypass)
  {
    OnDeactivate();
  }

  mZeroStrengthBypass = false;
  UpdateDownscaledBlurRadius(downscaleFactor);

  Renderer horizontalBlurRenderer = GaussianBlurAlgorithm::CreateRenderer(mDownscaledBlurRadius);
  mHorizontalBlurActor.RemoveRenderer(0u);
  mHorizontalBlurActor.AddRenderer(horizontalBlurRenderer);

  Renderer verticalBlurRenderer = GaussianBlurAlgorithm::CreateRenderer(mDownscaledBlurRadius);
  mVerticalBlurActor.RemoveRenderer(0u);
  mVerticalBlurActor.AddRenderer(verticalBlurRenderer);

  if(reactivate)
  {
    OnActivate();
  }
}

void GaussianBlurEffectImpl::OnBlurStrengthAnimationFinished(Animation)
{
  mBlurStrengthAnimationActive = false;

  Property::Index strengthIndex = mHorizontalBlurActor.GetPropertyIndex(UNIFORM_BLUR_STRENGTH_NAME.data());
  mBlurStrength                 = Dali::Clamp(mHorizontalBlurActor.GetCurrentProperty<float>(strengthIndex), 0.0f, 1.0f);

  if(Dali::EqualsZero(mBlurStrength))
  {
    if(IsActivated() && !mZeroStrengthBypass)
    {
      OnDeactivate();
    }
    mZeroStrengthBypass = true;
    return;
  }

  ApplyInternalDownscaleFactor(Dali::Equals(mBlurStrength, 1.0f) ? mDownscaleFactor : 1.0f);
}

void GaussianBlurEffectImpl::UpdateDownscaledBlurRadius(float downscaleFactor)
{
  mInternalDownscaleFactor = downscaleFactor;
  mInternalBlurRadius      = mBlurRadius;
  mDownscaledBlurRadius    = GaussianBlurAlgorithm::GetDownscaledBlurRadius(mInternalDownscaleFactor, mInternalBlurRadius);

  mSkipBlur = false;
  if(DALI_UNLIKELY((mDownscaledBlurRadius >> 1) < MINIMUM_GPU_ARRAY_SIZE))
  {
    if(mInternalBlurRadius == 0u)
    {
      mSkipBlur = true;
      DALI_LOG_ERROR("Zero blur radius. This blur will be ignored.\n");
    }
    else
    {
      mDownscaledBlurRadius = MINIMUM_GPU_ARRAY_SIZE * 2;
      DALI_LOG_ERROR("Blur radius is too small. This blur will use minimum radius value.\n");
    }
  }
}

Dali::Toolkit::GaussianBlurEffect::FinishedSignalType& GaussianBlurEffectImpl::FinishedSignal()
{
  return mFinishedSignal;
}

} // namespace Internal
} // namespace Toolkit
} //namespace DALI_NAMESPACE
