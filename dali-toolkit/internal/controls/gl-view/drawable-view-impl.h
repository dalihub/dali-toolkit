#ifndef DALI_TOOLKIT_INTERNAL_DRAWABLE_VIEW_H
#define DALI_TOOLKIT_INTERNAL_DRAWABLE_VIEW_H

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

// EXTERNAL INCLUDES
#include <dali/devel-api/actors/actor-devel.h>
#include <dali/devel-api/signals/render-callback.h>
#include <dali/extension-api/adaptor-framework/event-thread-callback.h>
#include <dali/public-api/adaptor-framework/window.h>
#include <dali/public-api/object/weak-handle.h>
#include <dali/public-api/rendering/geometry.h>
#include <dali/public-api/rendering/renderer.h>
#include <dali/public-api/rendering/shader.h>
#include <atomic>

// INTERNAL INCLUDES
#include <dali-toolkit/internal/controls/gl-view/drawable-view-native-renderer.h>
#include <dali-toolkit/internal/controls/gl-view/gl-view-interface-impl.h>
#include <dali-toolkit/public-api/controls/control-impl.h>
#include <dali-toolkit/public-api/controls/gl-view/gl-view.h>
#include "gl-view-interface-impl.h"

namespace DALI_NAMESPACE::Toolkit
{
class GlView;

namespace Internal
{
class DrawableView : public Dali::Toolkit::Internal::GlViewImpl
{
protected:
  virtual ~DrawableView();

public:
  /**
   * @brief Creates GlView interface object using DrawableView implementation
   *
   * @param[in] backendMode Backend mode to be used. Only DIRECT_RENDERING and DIRECT_RENDERING_THREADED
   *                        are accepted.
   * @return Valid GlView object or nullptr on error
   */
  static Dali::Toolkit::GlView New(GlView::BackendMode backendMode);

  /**
   * @copydoc Dali::Toolkit::GlView::RegisterGlCallbacks()
   */
  void RegisterGlCallbacks(std::unique_ptr<CallbackBase> initCallback, std::unique_ptr<CallbackBase> renderFrameCallback, std::unique_ptr<CallbackBase> terminateCallback) override;

  /**
   * @copydoc Dali::Toolkit::GlView::SetResizeCallback()
   */
  void SetResizeCallback(std::unique_ptr<CallbackBase> resizeCallback) override;

  /**
   * @copydoc Dali::Toolkit::GlView::SetGraphicsConfig()
   */
  bool SetGraphicsConfig(bool depth, bool stencil, int msaa, Dali::Toolkit::GlView::GraphicsApiVersion version) override;

  /**
   * @copydoc Dali::Toolkit::GlView::SetRenderingMode()
   */
  void SetRenderingMode(Dali::Toolkit::GlView::RenderingMode mode) override;

  /**
   * @copydoc Dali::Toolkit::GlView::GetRenderingMode()
   */
  Dali::Toolkit::GlView::RenderingMode GetRenderingMode() const override;

  /**
   * @copydoc Dali::Toolkit::GlView::RenderOnce()
   */
  void RenderOnce() override;

  /**
   * @copydoc Dali::Toolkit::GlView::BindTextureResources()
   */
  void BindTextureResources(Dali::Vector<Dali::Texture> textures) override;

  /**
   * @copydoc Dali::Toolkit::GlView::Terminate()
   */
  void Terminate() override;

protected:
  /**
   * @brief Constructor creates GlView interface object using DrawableView implementation
   *
   * @param[in] backendMode Backend mode to be used. Only DIRECT_RENDERING and DIRECT_RENDERING_THREADED
   *                        are accepted.
   */
  explicit DrawableView(GlView::BackendMode backendMode);

private: // From Control
  /**
   * @copydoc Toolkit::Control::OnInitialize()
   */
  virtual void OnInitialize() override;

  /**
   * @copydoc Toolkit::Control::OnSceneConnection()
   */
  void OnSceneConnection(int depth) override;

  /**
   * @copydoc Toolkit::Control::OnSceneDisconnection()
   */
  void OnSceneDisconnection() override;

  /**
   * @copydoc Toolkit::Control::OnSizeSet()
   */
  void OnSizeSet(const Vector3& targetSize) override;
  // Undefined copy constructor and assignment operators
  DrawableView(const DrawableView& GlView);
  DrawableView& operator=(const DrawableView& GlView);

  /**
   * Callback when the visibility of the GlView is changed
   */
  void OnControlVisibilityChanged(Dali::Actor actor, bool visible, Dali::VisibilityChangeType type);

  /**
   * Callback when the visibility of the window is changed
   */
  void OnWindowVisibilityChanged(Dali::Window window, bool visible);

private:
  bool OnRenderCallback(const RenderCallbackInput& renderCallbackInput);

  /**
   * @brief Callback after that we can assume the Terminate callback called.
   */
  void OnTerminateCompleted();

private:
  WeakHandle<Window>                   mPlacementWindow;
  Dali::Toolkit::GlView::RenderingMode mRenderingMode;

  bool mDepth;
  bool mStencil;
  int  mMSAA;

  /// Shared with the render side, which invokes it until it is done with it.
  RenderCallbackPtr mRenderCallback;

  /*
   * Used within RenderCallback to handle the current render state
   */
  enum class ViewState
  {
    INIT,
    RENDER,
    TERMINATE
  };

  Dali::Renderer mRenderer;

  class FrameCallback;
  std::unique_ptr<Dali::Extension::EventThreadCallback> mEventTrigger{};  ///< Be used when terminated completed.
  std::unique_ptr<FrameCallback>                        mFrameCallback{}; ///< Be used when terminated completed.

  ViewState mCurrentViewState{ViewState::INIT}; ///< state within RenderCallback

  std::unique_ptr<CallbackBase> mOnResizeCallback; ///< Resize callback called when surface size changes

  std::atomic_bool mSurfaceResized{false};     ///< Flag to invoke surface resize callback.
  std::atomic_bool mTerminateRequested{false}; ///< Flag to invoke terminate call requested.
  std::atomic_bool mTerminated{false};         ///< Flag to terminated.

  Size mSurfaceSize{}; ///< Surface size

  std::unique_ptr<Dali::Internal::DrawableViewNativeRenderer> mNativeRenderer; ///< Pointer to the native renderer
};

} // namespace Internal

} //namespace DALI_NAMESPACE::Toolkit

#endif // DALI_TOOLKIT_INTERNAL_DRAWABLE_VIEW_H
