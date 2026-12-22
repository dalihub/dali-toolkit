#ifndef TOOLKIT_WINDOW_IMPL_H
#define TOOLKIT_WINDOW_IMPL_H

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
#include <dali/integration-api/adaptor-framework/scene-holder.h>
#include <dali/public-api/adaptor-framework/window-data.h>
#include <dali/public-api/adaptor-framework/window-definitions.h>
#include <dali/public-api/signals/slot-delegate.h>
#include <memory>
#include <string>
#include <utility>
#include <vector>

// INTERNAL INCLUDES
#include <toolkit-scene-holder-impl.h>
#include <toolkit-window.h>

namespace DALI_NAMESPACE
{
using PositionSize = Dali::BoundsInteger;

namespace Internal
{
namespace Adaptor
{
class Window : public SceneHolder
{
public:
  Window(const PositionSize& positionSize);
  virtual ~Window() = default;
  static Window* New(const PositionSize& positionSize, const String& name, const String& className, bool isTransparent);

  PositionSize      GetPositionSize() const;
  std::string       GetNativeResourceId() const;
  WindowType        GetType() const;
  void              SetType(WindowType type);
  uint32_t          GetLayerCount() const;
  Dali::Layer       GetLayer(uint32_t depth) const;
  void              SetAcceptFocus(bool accept);
  bool              IsFocusAcceptable() const;
  void              SetPreferredOrientation(WindowOrientation orientation);
  WindowOrientation GetPreferredOrientation() const;
  WindowOrientation GetCurrentOrientation() const;
  bool              IsOrientationChanging() const;
  void              EnableFloatingMode(bool enable);
  bool              IsFloatingModeEnabled() const;
  void              SetAlwaysOnTop(bool alwaysOnTop);
  bool              IsAlwaysOnTop() const;
  void              SetOpaqueState(bool opaque);
  bool              IsOpaqueState() const;
  void              SetPartialUpdateEnabled(bool enabled);
  bool              IsPartialUpdateEnabled() const;
  void              SetFrontBufferRenderingEnabled(bool enable);
  bool              IsFrontBufferRenderingEnabled() const;
  void              EnableScreenReaderAutoRead(bool enable);
  bool              IsScreenReaderAutoReadEnabled() const;
  void              SetScreen(const Dali::String& screenName);
  Dali::String      GetScreen() const;
  Int32Pair         GetScreenSize() const;
  void              KeepRendering(float durationSeconds);

  void SetPositionSize(PositionSize positionSize);

  Dali::Window::KeyEventSignalType&   KeyEventSignal();
  Dali::Window::TouchEventSignalType& TouchEventSignal();

  void OnKeyEvent(Dali::Integration::SceneHolder sceneHolder, Dali::KeyEvent event);
  void OnTouchEvent(Dali::Integration::SceneHolder sceneHolder, Dali::TouchEvent event);

  bool IsMaximized() const;
  void Maximize(bool maximize);
  bool IsMinimized() const;
  void Minimize(bool minimize);
  void SetMinimumSize(Dali::Window::WindowSize size);
  void SetMaximumSize(Dali::Window::WindowSize size);
  void AddFramePresentedCallback(Dali::CallbackBase* callback, int32_t frameId);
  void EmitFramePresented();

  FocusChangedSignalType                                               mFocusChangedSignal;
  ResizedSignalType                                                    mResizedSignal;
  Dali::Window::MovedSignalType                                        mMovedSignal;
  Dali::Window::MovedSignalType                                        mMoveCompletedSignal;
  Dali::Window::ResizedSignalType                                      mResizeCompletedSignal;
  int                                                                  mRotationAngle;
  bool                                                                 mVisible;
  Dali::Window::VisibilityChangedSignalType                            mVisibilityChangedSignal;
  Dali::Window::KeyEventSignalType                                     mKeyEventSignal;
  Dali::Window::TouchEventSignalType                                   mTouchEventSignal;
  Dali::Window::WheelEventSignalType                                   mWheelEventSignal;
  DevelWindow::KeyEventGeneratedSignalType                             mKeyEventGeneratedSignal;
  DevelWindow::WheelEventGeneratedSignalType                           mWheelEventGeneratedSignal;
  Dali::SlotDelegate<Window>                                           mSlotDelegate;
  Dali::Window::WindowSize                                             mMinimumSize{0, 0};
  Dali::Window::WindowSize                                             mMaximumSize{0, 0};
  std::vector<std::pair<std::unique_ptr<Dali::CallbackBase>, int32_t>> mFramePresentedCallbacks;
  bool                                                                 mMaximized{false};
  bool                                                                 mMinimized{false};
  bool                                                                 mFocused{false};
  unsigned int                                                         mAuxiliaryHintId{0u};
  Dali::String                                                         mAuxiliaryHintName;
  Dali::String                                                         mAuxiliaryHintValue;
  Dali::String                                                         mScreenName;
  WindowOrientation                                                    mPreferredOrientation{WindowOrientation::NO_ORIENTATION_PREFERENCE};
  WindowType                                                           mWindowType{WindowType::NORMAL};
  bool                                                                 mAcceptFocus{true};
  bool                                                                 mFloatingMode{false};
  bool                                                                 mAlwaysOnTop{false};
  bool                                                                 mOpaque{false};
  bool                                                                 mPartialUpdateEnabled{true};
  bool                                                                 mFrontBufferRenderingEnabled{false};
  bool                                                                 mScreenReaderAutoRead{false};
};

} // namespace Adaptor

} // namespace Internal

} //namespace DALI_NAMESPACE

#endif // TOOLKIT_WINDOW_IMPL_H
