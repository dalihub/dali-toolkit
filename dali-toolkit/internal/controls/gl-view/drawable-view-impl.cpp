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
#include <dali-toolkit/internal/controls/gl-view/drawable-view-impl.h>

// EXTERNAL INCLUDES
#include <dali/devel-api/adaptor-framework/lifecycle-controller.h>
#include <dali/devel-api/rendering/renderer-devel.h>
#include <dali/devel-api/signals/render-callback.h>
#include <dali/integration-api/adaptor-framework/adaptor.h>
#include <dali/integration-api/adaptor-framework/scene-holder.h>
#include <dali/integration-api/debug.h>
#include <dali/public-api/adaptor-framework/ui-context.h>
#include <dali/public-api/adaptor-framework/window.h>
#include <dali/public-api/rendering/renderer.h>
#include <dali/public-api/update/frame-callback-interface.h>

namespace DALI_NAMESPACE::Toolkit::Internal
{
/**
 * FrameCallback implementation. Will run the OnUpdate method.
 */
class DrawableView::FrameCallback : public Dali::FrameCallbackInterface
{
public:
  FrameCallback(Dali::Extension::EventThreadCallback* eventThreadCallback, Dali::Actor actor, uint32_t updateCount)
  : mEventTrigger(eventThreadCallback),
    mReferenceHolder(actor),
    mUpdateCount(updateCount)
  {
  }

private:
  /**
   * Called each frame.
   * @param[in] updateProxy Used to set world matrix and size
   * @param[in] elapsedSeconds Time since last frame
   * @return Whether we should keep rendering.
   */
  bool Update(Dali::UpdateProxy& updateProxy, float elapsedSeconds) override
  {
    if(mUpdateCount > 0)
    {
      if(--mUpdateCount == 0u)
      {
        mEventTrigger->Trigger();
        return false;
      }
      return true;
    }
    return false;
  }

private:
  Dali::Extension::EventThreadCallback* mEventTrigger{nullptr};
  Dali::Actor                           mReferenceHolder{};
  uint32_t                              mUpdateCount{0u};
};

Dali::Toolkit::GlView DrawableView::New(GlView::BackendMode backendMode)
{
  auto*                 impl   = new DrawableView(backendMode);
  Dali::Toolkit::GlView handle = Dali::Toolkit::GlView(*impl);
  impl->Initialize();
  return handle;
}

DrawableView::DrawableView(GlView::BackendMode backendMode)
: Dali::Toolkit::Internal::GlViewImpl(backendMode),
  mRenderingMode(Toolkit::GlView::RenderingMode::CONTINUOUS),
  mDepth(false),
  mStencil(false),
  mMSAA(0)
{
  // Create NativeRenderer
  Dali::Internal::NativeRendererCreateInfo createInfo;
  createInfo.maxOffscreenBuffers = 2u;
  createInfo.threadEnabled       = (backendMode == GlView::BackendMode::DIRECT_RENDERING_THREADED);
  createInfo.directExecution     = (backendMode == GlView::BackendMode::UNSAFE_DIRECT_RENDERING);
  createInfo.presentationMode    = Dali::Internal::NativeRendererCreateInfo::PresentationMode::FIFO;

  mRenderCallback = RenderCallback::New(this, &DrawableView::OnRenderCallback, createInfo.directExecution ? RenderCallback::ExecutionMode::UNSAFE : RenderCallback::ExecutionMode::ISOLATED);

  mNativeRenderer = std::make_unique<Dali::Internal::DrawableViewNativeRenderer>(createInfo);
}

DrawableView::~DrawableView()
{
  // The render side holds a reference of its own, so the callback outlives this object -
  // and the terminate invocation DALi still owes may run once it is gone. Detaching here
  // is what keeps that invocation from reaching a destroyed view, and releases the bound
  // textures on this thread.
  mRenderCallback->Invalidate();

  // Ensure to unregister frame callback
  OnTerminateCompleted();
}

void DrawableView::RegisterGlCallbacks(std::unique_ptr<CallbackBase> initCallback, std::unique_ptr<CallbackBase> renderFrameCallback, std::unique_ptr<CallbackBase> terminateCallback)
{
  if(DALI_LIKELY(!mTerminateRequested.load()))
  {
    mNativeRenderer->RegisterGlCallbacks(std::move(initCallback), std::move(renderFrameCallback), std::move(terminateCallback));
  }
}

void DrawableView::SetResizeCallback(std::unique_ptr<CallbackBase> resizeCallback)
{
  if(DALI_LIKELY(!mTerminateRequested.load()))
  {
    mOnResizeCallback.reset(resizeCallback.release());
  }
}

bool DrawableView::SetGraphicsConfig(bool depth, bool stencil, int msaa, Dali::Toolkit::GlView::GraphicsApiVersion version)
{
  // Currently, the settings are not relevant for the DirectRendering feature as all the
  // setup is inherited from DALi graphics backend.
  return true;
}

void DrawableView::SetRenderingMode(Dali::Toolkit::GlView::RenderingMode mode)
{
  mRenderingMode    = mode;
  Renderer renderer = Self().GetRendererAt(0);

  if(mRenderingMode == Dali::Toolkit::GlView::RenderingMode::ON_DEMAND)
  {
    renderer.SetProperty(DevelRenderer::Property::RENDERING_BEHAVIOR, DevelRenderer::Rendering::IF_REQUIRED);
  }
  else
  {
    renderer.SetProperty(DevelRenderer::Property::RENDERING_BEHAVIOR, DevelRenderer::Rendering::CONTINUOUSLY);
  }
}

Dali::Toolkit::GlView::RenderingMode DrawableView::GetRenderingMode() const
{
  return mRenderingMode;
}

void DrawableView::RenderOnce()
{
  // Ignored.
  // TODO: without rendering on the separate thread the RenderOnce won't
  // work as expected. Potential implementation of threading may enable that
  // feature.
  if(DALI_LIKELY(Dali::Adaptor::IsAvailable()))
  {
    Dali::Adaptor::Get().RenderOnce();
    Dali::Window window = Window::Get(Self());
    if(DALI_LIKELY(window))
    {
      // TODO : Change it as SceneHolder in future, for OffscreenApplication or GlWindow case.
      window.KeepRendering(0.016f); // Trigger event processing, and keep rendering.
    }
  }
}

void DrawableView::BindTextureResources(Dali::Vector<Dali::Texture> textures)
{
  mRenderCallback->BindTextureResources(std::move(textures));
}

void DrawableView::Terminate()
{
  if(!mTerminateRequested.load())
  {
    mTerminateRequested.store(true);
    Actor self = Self();

    // Make render callback execute forcibly next frame.
    DevelRenderer::TerminateRenderCallback(mRenderer);
    self.RemoveRenderer(mRenderer);

    if(DALI_LIKELY(Dali::Adaptor::IsAvailable()))
    {
      mEventTrigger = std::unique_ptr<Dali::Extension::EventThreadCallback>(new Dali::Extension::EventThreadCallback(Dali::Callback<void()>::New(this, &DrawableView::OnTerminateCompleted)));
      DALI_LOG_DEBUG_INFO("DrawableView::Terminate Trigger Id(%d)\n", mEventTrigger->GetId());

      // Ensure to trigger callbacks after 2 frames.
      mFrameCallback = std::make_unique<FrameCallback>(mEventTrigger.get(), self, 2u);

      // Register global frame callbacks.
      Dali::UiContext::Get().AddFrameCallback(*mFrameCallback, Dali::Actor());
      Dali::Window window = Window::Get(Self());
      if(DALI_LIKELY(window))
      {
        // TODO : Change it as SceneHolder in future, for OffscreenApplication or GlWindow case.
        window.KeepRendering(0.0f); // Trigger event processing, and frame callback.
      }
    }
  }
}

void DrawableView::OnTerminateCompleted()
{
  if(DALI_LIKELY(Dali::Adaptor::IsAvailable() && mFrameCallback))
  {
    // Unregister global frame callbacks.
    Dali::UiContext::Get().RemoveFrameCallback(*mFrameCallback);
    mFrameCallback.reset();
  }

  // Now we can assume that native draw call completed.
  mRenderer.Reset();
}

void DrawableView::OnInitialize()
{
  Actor self = Self();

  // Initialize Renderer. The render side takes a reference, so the callback outlives this
  // object where there is still queued work that refers to it - the terminate invocation
  // DALi delivers exactly once, among others.
  mRenderer = DevelRenderer::New(mRenderCallback);
  self.AddRenderer(mRenderer);

  // Adding VisibilityChange Signal.
  self.VisibilityChangedSignal().Connect(this, &DrawableView::OnControlVisibilityChanged);
}

void DrawableView::OnSizeSet(const Vector3& targetSize)
{
  ControlImpl::OnSizeSet(targetSize);

  mSurfaceSize = targetSize;

  // If the callbacks are set then schedule execution of resize callback
  if(mRenderCallback && mNativeRenderer)
  {
    mNativeRenderer->Resize(uint32_t(targetSize.width), uint32_t(targetSize.height));
    mSurfaceResized = true;
  }
}

void DrawableView::OnControlVisibilityChanged(Dali::Actor actor, bool visible, Dali::VisibilityChangeType type)
{
  // Ignored due to lack dedicated rendering thread
}

void DrawableView::OnWindowVisibilityChanged(Window window, bool visible)
{
  // Ignored due to lack dedicated rendering thread
}

void DrawableView::OnSceneConnection(int depth)
{
  ControlImpl::OnSceneConnection(depth);

  Actor  self   = Self();
  Window window = Window::Get(self);

  // Despite OnWindowVisibilityChanged() is ignored it still should follow
  // the designed behaviour of GlView so signal is connected regardless
  if(window)
  {
    mPlacementWindow = window;
    window.VisibilityChangedSignal().Connect(this, &DrawableView::OnWindowVisibilityChanged);
  }
}

void DrawableView::OnSceneDisconnection()
{
  ControlImpl::OnSceneDisconnection();

  mNativeRenderer->Terminate();

  Window window = mPlacementWindow.GetHandle();
  if(window)
  {
    window.VisibilityChangedSignal().Disconnect(this, &DrawableView::OnWindowVisibilityChanged);
    mPlacementWindow.Reset();
  }
}

// Call from DALi render thread
bool DrawableView::OnRenderCallback(const RenderCallbackInput& renderCallbackInput)
{
  if(DALI_LIKELY(!mTerminated.load()) && mNativeRenderer)
  {
    // A terminate invocation is delivered even when the GL resources it would have released
    // are already gone - the view was never drawn, or its render target has been destroyed.
    // Nothing that needs DALi's rendering context can run then, so the init and terminate
    // callbacks are skipped.
    //
    // The threaded backend is still shut down, because none of that applies to it: it owns
    // its own thread and EGL context, stopping it costs no GL call here, and its terminate
    // callback runs on that thread where the context is still perfectly good.
    if(renderCallbackInput.isTerminated && !renderCallbackInput.isNativeApiUsable)
    {
      mCurrentViewState = ViewState::TERMINATE;
      mNativeRenderer->Terminate(); // Does nothing for the non-threaded backends
      mTerminated.store(true);
      return true;
    }

    mNativeRenderer->PushRenderCallbackInputData(renderCallbackInput);

    // Init state
    if(mCurrentViewState == ViewState::INIT)
    {
      mNativeRenderer->InvokeGlInitCallback(renderCallbackInput);
      mCurrentViewState = ViewState::RENDER;
    }

    if(renderCallbackInput.isTerminated)
    {
      mCurrentViewState = ViewState::TERMINATE;
    }

    if(mSurfaceResized)
    {
      mNativeRenderer->Resize(uint32_t(mSurfaceSize.width), uint32_t(mSurfaceSize.height));
      mSurfaceResized = false;
    }

    if(mCurrentViewState == ViewState::RENDER)
    {
      // The mSurfaceResized is set by another thread so atomic check must be provided
      bool expected{true};
      if(mSurfaceResized.compare_exchange_weak(expected, false, std::memory_order_release, std::memory_order_relaxed) && mOnResizeCallback)
      {
        CallbackBase::Execute(*mOnResizeCallback, static_cast<int>(mSurfaceSize.x), static_cast<int>(mSurfaceSize.y));
      }

      mNativeRenderer->InvokeGlRenderCallback(renderCallbackInput);
    }

    if(mCurrentViewState == ViewState::TERMINATE)
    {
      mNativeRenderer->InvokeGlTerminateCallback(renderCallbackInput);
      mTerminated.store(true);
    }
  }

  return true;
}

} //namespace DALI_NAMESPACE::Toolkit::Internal
