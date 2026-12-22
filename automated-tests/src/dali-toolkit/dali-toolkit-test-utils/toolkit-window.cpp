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
#include "toolkit-window-impl.h"

// EXTERNAL INCLUDES
#include <dali/public-api/actors/actor.h>
#include <dali/public-api/actors/layer.h>
#include <dali/public-api/events/key-event.h>
#include <dali/public-api/object/base-object.h>
#include <dali/public-api/render-tasks/render-task-list.h>

#define DALI_WINDOW_H
#include <dali/integration-api/adaptor-framework/adaptor.h>
#include <toolkit-adaptor-impl.h>

using AdaptorImpl = Dali::Internal::Adaptor::Adaptor;

namespace DALI_NAMESPACE
{
class Window;

/********************************************************************************
 * Stub for Dali::Internal::Adaptor::Window
 ********************************************************************************/

namespace Internal
{
namespace Adaptor
{
Window::Window(const PositionSize& positionSize)
: SceneHolder(positionSize),
  mFocusChangedSignal(),
  mResizedSignal(),
  mMovedSignal(),
  mMoveCompletedSignal(),
  mResizeCompletedSignal(),
  mRotationAngle(90), // dummy angle for test coverage
  mVisible(true),
  mVisibilityChangedSignal(),
  mKeyEventSignal(),
  mTouchEventSignal(),
  mWheelEventSignal(),
  mKeyEventGeneratedSignal(),
  mWheelEventGeneratedSignal(),
  mSlotDelegate(this)
{
  SceneHolder::KeyEventSignal().Connect(mSlotDelegate, &Window::OnKeyEvent);
  SceneHolder::TouchEventSignal().Connect(mSlotDelegate, &Window::OnTouchEvent);
}

Window* Window::New(const PositionSize& positionSize, const Dali::String& name, const Dali::String& className, bool isTransparent)
{
  return new Window(positionSize);
}

PositionSize Window::GetPositionSize() const
{
  return mRenderSurface->GetPositionSize();
}

Dali::Window::KeyEventSignalType& Window::KeyEventSignal()
{
  return mKeyEventSignal;
}

Dali::Window::TouchEventSignalType& Window::TouchEventSignal()
{
  return mTouchEventSignal;
}

void Window::OnKeyEvent(Dali::Integration::SceneHolder /*sceneHolder*/, Dali::KeyEvent event)
{
  Dali::Window window(this);
  mKeyEventSignal.Emit(window, event);
}

void Window::OnTouchEvent(Dali::Integration::SceneHolder /*sceneHolder*/, Dali::TouchEvent event)
{
  Dali::Window window(this);
  mTouchEventSignal.Emit(window, event);
}

void Window::SetPositionSize(PositionSize positionSize)
{
  mRenderSurface->MoveResize(positionSize);

  Int32Pair    newSize(positionSize.width, positionSize.height);
  Dali::Window handle(this);
  mResizedSignal.Emit(handle, newSize);
}

std::string Window::GetNativeResourceId() const
{
  return "123";
}

bool Window::IsMaximized() const
{
  return mMaximized;
}

void Window::Maximize(bool maximize)
{
  mMaximized = maximize;
  if(maximize)
  {
    mMinimized = false;
  }
}

bool Window::IsMinimized() const
{
  return mMinimized;
}

void Window::Minimize(bool minimize)
{
  mMinimized = minimize;
}

void Window::SetMinimumSize(Dali::Window::WindowSize size)
{
  mMinimumSize = size;
}

void Window::SetMaximumSize(Dali::Window::WindowSize size)
{
  mMaximumSize = size;
}

void Window::AddFramePresentedCallback(Dali::CallbackBase* callback, int32_t frameId)
{
  mFramePresentedCallbacks.emplace_back(std::unique_ptr<Dali::CallbackBase>(callback), frameId);
}

void Window::EmitFramePresented()
{
  std::vector<std::pair<std::unique_ptr<Dali::CallbackBase>, int32_t>> callbacks;
  callbacks.swap(mFramePresentedCallbacks);
  for(auto& entry : callbacks)
  {
    if(entry.first)
    {
      Dali::CallbackBase::Execute(*entry.first, entry.second);
    }
  }
}

void Window::SetAcceptFocus(bool accept)
{
  mAcceptFocus = accept;
}

bool Window::IsFocusAcceptable() const
{
  return mAcceptFocus;
}

void Window::SetPreferredOrientation(WindowOrientation orientation)
{
  mPreferredOrientation = orientation;
}

WindowOrientation Window::GetPreferredOrientation() const
{
  return mPreferredOrientation;
}

WindowOrientation Window::GetCurrentOrientation() const
{
  return static_cast<WindowOrientation>(mRotationAngle);
}

bool Window::IsOrientationChanging() const
{
  return false;
}

void Window::SetType(WindowType type)
{
  mWindowType = type;
}

void Window::EnableFloatingMode(bool enable)
{
  mFloatingMode = enable;
}

bool Window::IsFloatingModeEnabled() const
{
  return mFloatingMode;
}

void Window::SetAlwaysOnTop(bool alwaysOnTop)
{
  mAlwaysOnTop = alwaysOnTop;
}

bool Window::IsAlwaysOnTop() const
{
  return mAlwaysOnTop;
}

void Window::SetOpaqueState(bool opaque)
{
  mOpaque = opaque;
}

bool Window::IsOpaqueState() const
{
  return mOpaque;
}

void Window::SetPartialUpdateEnabled(bool enabled)
{
  mPartialUpdateEnabled = enabled;
}

bool Window::IsPartialUpdateEnabled() const
{
  return mPartialUpdateEnabled;
}

void Window::SetFrontBufferRenderingEnabled(bool enable)
{
  mFrontBufferRenderingEnabled = enable;
}

bool Window::IsFrontBufferRenderingEnabled() const
{
  return mFrontBufferRenderingEnabled;
}

void Window::EnableScreenReaderAutoRead(bool enable)
{
  mScreenReaderAutoRead = enable;
}

bool Window::IsScreenReaderAutoReadEnabled() const
{
  return mScreenReaderAutoRead;
}

void Window::SetScreen(const Dali::String& screenName)
{
  mScreenName = screenName;
}

Dali::String Window::GetScreen() const
{
  return mScreenName;
}

uint32_t Window::GetLayerCount() const
{
  return mScene.GetLayerCount();
}

Dali::Layer Window::GetLayer(uint32_t depth) const
{
  return mScene.GetLayer(depth);
}

Int32Pair Window::GetScreenSize() const
{
  const PositionSize positionSize = GetPositionSize();
  return Int32Pair(positionSize.width, positionSize.height);
}

WindowType Window::GetType() const
{
  return mWindowType;
}

void Window::KeepRendering(float durationSeconds)
{
  mScene.KeepRendering(durationSeconds);
}

} // namespace Adaptor
} // namespace Internal

inline Internal::Adaptor::Window& GetImplementation(Dali::Window& window)
{
  DALI_ASSERT_ALWAYS(window && "Window handle is empty");
  BaseObject& object = window.GetBaseObject();
  return static_cast<Internal::Adaptor::Window&>(object);
}

inline const Internal::Adaptor::Window& GetImplementation(const Dali::Window& window)
{
  DALI_ASSERT_ALWAYS(window && "Window handle is empty");
  const BaseObject& object = window.GetBaseObject();
  return static_cast<const Internal::Adaptor::Window&>(object);
}

Window::Window()
{
}

Window::~Window()
{
}

Window::Window(const Window& copy) = default;

Window& Window::operator=(const Window& rhs) = default;

Window::Window(Window&& rhs) = default;

Window& Window::operator=(Window&& rhs) = default;

Dali::Window Window::New(PositionSize windowPosition, const Dali::String& name, bool isTransparent)
{
  return New(windowPosition, name, "", isTransparent);
}

Dali::Window Window::New(PositionSize windowPosition, const Dali::String& name, const Dali::String& className, bool isTransparent)
{
  Internal::Adaptor::Window* window = Internal::Adaptor::Window::New(windowPosition, name, className, isTransparent);

  Dali::Window result(window);

  // This will also emit the window created signals
  AdaptorImpl::GetImpl(AdaptorImpl::Get()).AddWindow(window);

  return result;
}

Window Window::DownCast(BaseHandle handle)
{
  Internal::Adaptor::Window* windowImpl = nullptr;
  if(Dali::Adaptor::IsAvailable())
  {
    windowImpl = dynamic_cast<Dali::Internal::Adaptor::Window*>(handle.GetObjectPtr());
  }
  return Dali::Window(windowImpl);
}

Window Window::Get(Actor actor)
{
  Internal::Adaptor::Window* windowImpl = nullptr;

  if(Dali::Adaptor::IsAvailable())
  {
    windowImpl = static_cast<Internal::Adaptor::Window*>(AdaptorImpl::GetImpl(AdaptorImpl::Get()).GetWindow(actor));
  }

  return Dali::Window(windowImpl);
}

Window::Window(Internal::Adaptor::Window* window)
: BaseHandle(window)
{
}

void Window::SetPositionSize(PositionSize positionSize)
{
  GetImplementation(*this).SetPositionSize(positionSize);
}

void Window::RequestMoveToServer()
{
  GetImplementation(*this);
}

PositionSize Window::GetPositionSize() const
{
  return GetImplementation(*this).GetPositionSize();
}

Dali::Integration::Scene Window::GetScene()
{
  return GetImplementation(*this).GetScene();
}

Dali::Integration::RenderSurfaceInterface& Window::GetRenderSurface()
{
  return GetImplementation(*this).GetRenderSurface();
}

void Window::Add(Actor actor)
{
  GetImplementation(*this).Add(actor);
}

void Window::Remove(Actor actor)
{
  GetImplementation(*this).Remove(actor);
}

Dali::Layer Window::GetRootLayer() const
{
  return GetImplementation(*this).GetRootLayer();
}

int32_t Window::GetNativeId() const
{
  return GetImplementation(*this).GetNativeId();
}

Dali::Layer Window::GetOverlayLayer()
{
  return GetImplementation(*this).GetScene().GetOverlayLayer();
}

void Window::SetBackgroundColor(const Vector4& color)
{
  GetImplementation(*this).SetBackgroundColor(color);
}

Vector4 Window::GetBackgroundColor() const
{
  return GetImplementation(*this).GetBackgroundColor();
}

void Window::Raise()
{
  GetImplementation(*this).mFocused = true;
  GetImplementation(*this).mFocusChangedSignal.Emit(*this, true);
  GetImplementation(*this).FocusChanged(true);
}

void Window::Lower()
{
  GetImplementation(*this).mFocused = false;
  GetImplementation(*this).mFocusChangedSignal.Emit(*this, false);
  GetImplementation(*this).FocusChanged(false);
}

void Window::Show()
{
  GetImplementation(*this).mVisible = true;
  GetImplementation(*this).GetScene().Show();
  GetImplementation(*this).mVisibilityChangedSignal.Emit(*this, true);
}

void Window::Hide()
{
  GetImplementation(*this).mVisible = false;
  GetImplementation(*this).GetScene().Hide();
  GetImplementation(*this).mVisibilityChangedSignal.Emit(*this, false);
}

bool Window::IsVisible() const
{
  return GetImplementation(*this).mVisible;
}

bool Window::IsFocused() const
{
  return GetImplementation(*this).mFocused;
}

void Window::SetAcceptFocus(bool accept)
{
  GetImplementation(*this).SetAcceptFocus(accept);
}

bool Window::IsFocusAcceptable() const
{
  return GetImplementation(*this).IsFocusAcceptable();
}

void Window::SetPreferredOrientation(WindowOrientation orientation)
{
  GetImplementation(*this).SetPreferredOrientation(orientation);
}

WindowOrientation Window::GetPreferredOrientation()
{
  return GetImplementation(*this).GetPreferredOrientation();
}

WindowOrientation Window::GetCurrentOrientation()
{
  return GetImplementation(*this).GetCurrentOrientation();
}

bool Window::IsOrientationChanging() const
{
  return GetImplementation(*this).IsOrientationChanging();
}

void Window::SetType(WindowType type)
{
  GetImplementation(*this).SetType(type);
}

void Window::EnableFloatingMode(bool enable)
{
  GetImplementation(*this).EnableFloatingMode(enable);
}

bool Window::IsFloatingModeEnabled() const
{
  return GetImplementation(*this).IsFloatingModeEnabled();
}

void Window::SetAlwaysOnTop(bool alwaysOnTop)
{
  GetImplementation(*this).SetAlwaysOnTop(alwaysOnTop);
}

bool Window::IsAlwaysOnTop() const
{
  return GetImplementation(*this).IsAlwaysOnTop();
}

void Window::SetOpaqueState(bool opaque)
{
  GetImplementation(*this).SetOpaqueState(opaque);
}

bool Window::IsOpaqueState() const
{
  return GetImplementation(*this).IsOpaqueState();
}

void Window::SetPartialUpdateEnabled(bool enabled)
{
  GetImplementation(*this).SetPartialUpdateEnabled(enabled);
}

bool Window::IsPartialUpdateEnabled() const
{
  return GetImplementation(*this).IsPartialUpdateEnabled();
}

void Window::SetFrontBufferRenderingEnabled(bool enable)
{
  GetImplementation(*this).SetFrontBufferRenderingEnabled(enable);
}

bool Window::IsFrontBufferRenderingEnabled() const
{
  return GetImplementation(*this).IsFrontBufferRenderingEnabled();
}

void Window::EnableScreenReaderAutoRead(bool enable)
{
  GetImplementation(*this).EnableScreenReaderAutoRead(enable);
}

bool Window::IsScreenReaderAutoReadEnabled() const
{
  return GetImplementation(*this).IsScreenReaderAutoReadEnabled();
}

void Window::SetScreen(const Dali::String& screenName)
{
  GetImplementation(*this).SetScreen(screenName);
}

Dali::String Window::GetScreen() const
{
  return GetImplementation(*this).GetScreen();
}

uint32_t Window::GetLayerCount() const
{
  return GetImplementation(*this).GetLayerCount();
}

Dali::Layer Window::GetLayer(uint32_t depth) const
{
  return GetImplementation(*this).GetLayer(depth);
}

Int32Pair Window::GetScreenSize() const
{
  return GetImplementation(*this).GetScreenSize();
}

WindowType Window::GetType() const
{
  return GetImplementation(*this).GetType();
}

FocusChangedSignalType& Window::FocusChangedSignal()
{
  return GetImplementation(*this).mFocusChangedSignal;
}

ResizedSignalType& Window::ResizedSignal()
{
  return GetImplementation(*this).mResizedSignal;
}

Window::MovedSignalType& Window::MovedSignal()
{
  return GetImplementation(*this).mMovedSignal;
}

Window::MovedSignalType& Window::MoveCompletedSignal()
{
  return GetImplementation(*this).mMoveCompletedSignal;
}

Window::ResizedSignalType& Window::ResizeCompletedSignal()
{
  return GetImplementation(*this).mResizeCompletedSignal;
}

Window::KeyEventSignalType& Window::KeyEventSignal()
{
  return GetImplementation(*this).KeyEventSignal();
}

Window::TouchEventSignalType& Window::TouchEventSignal()
{
  return GetImplementation(*this).TouchEventSignal();
}

Window::WheelEventSignalType& Window::WheelEventSignal()
{
  return GetImplementation(*this).mWheelEventSignal;
}
Window::VisibilityChangedSignalType& Window::VisibilityChangedSignal()
{
  return GetImplementation(*this).mVisibilityChangedSignal;
}

bool Window::IsMaximized() const
{
  return GetImplementation(*this).IsMaximized();
}

void Window::Maximize(bool maximize)
{
  GetImplementation(*this).Maximize(maximize);
}

bool Window::IsMinimized() const
{
  return GetImplementation(*this).IsMinimized();
}

void Window::Minimize(bool minimize)
{
  GetImplementation(*this).Minimize(minimize);
}

void Window::SetMinimumSize(WindowSize size)
{
  GetImplementation(*this).SetMinimumSize(size);
}

void Window::SetMaximumSize(WindowSize size)
{
  GetImplementation(*this).SetMaximumSize(size);
}

unsigned int Window::AddAuxiliaryHint(const Dali::String& hint, const Dali::String& value)
{
  auto& implementation               = GetImplementation(*this);
  implementation.mAuxiliaryHintId    = 1u;
  implementation.mAuxiliaryHintName  = hint;
  implementation.mAuxiliaryHintValue = value;
  return implementation.mAuxiliaryHintId;
}

bool Window::RemoveAuxiliaryHint(unsigned int id)
{
  auto& implementation = GetImplementation(*this);
  if(id != implementation.mAuxiliaryHintId || id == 0u)
  {
    return false;
  }
  implementation.mAuxiliaryHintId    = 0u;
  implementation.mAuxiliaryHintName  = Dali::String();
  implementation.mAuxiliaryHintValue = Dali::String();
  return true;
}

bool Window::SetAuxiliaryHintValue(unsigned int id, const Dali::String& value)
{
  auto& implementation = GetImplementation(*this);
  if(id != implementation.mAuxiliaryHintId || id == 0u)
  {
    return false;
  }
  implementation.mAuxiliaryHintValue = value;
  return true;
}

Dali::String Window::GetAuxiliaryHintValue(unsigned int id) const
{
  const auto& implementation = GetImplementation(*this);
  return id == implementation.mAuxiliaryHintId ? implementation.mAuxiliaryHintValue : Dali::String();
}

unsigned int Window::GetAuxiliaryHintId(const Dali::String& hint) const
{
  const auto& implementation = GetImplementation(*this);
  return hint == implementation.mAuxiliaryHintName ? implementation.mAuxiliaryHintId : 0u;
}

void Window::AddFramePresentedCallback(Callback<void(int32_t)> callback, int32_t frameId)
{
  if(callback)
  {
    GetImplementation(*this).AddFramePresentedCallback(callback.Release(), frameId);
  }
}

Dali::RenderTaskList Window::GetRenderTaskList()
{
  return GetImplementation(*this).GetRenderTaskList();
}

void Window::KeepRendering(float durationSeconds)
{
  GetImplementation(*this).KeepRendering(durationSeconds);
}

namespace DevelWindow
{
int GetPhysicalOrientation(Window window)
{
  return GetImplementation(window).mRotationAngle;
}

void RequestResizeToServer(Window window, WindowResizeDirection)
{
  GetImplementation(window);
}

EventProcessingFinishedSignalType& EventProcessingFinishedSignal(Window window)
{
  return GetImplementation(window).GetScene().EventProcessingFinishedSignal();
}

KeyEventGeneratedSignalType& KeyEventGeneratedSignal(Window window)
{
  return GetImplementation(window).mKeyEventGeneratedSignal;
}

WheelEventGeneratedSignalType& WheelEventGeneratedSignal(Window window)
{
  return GetImplementation(window).mWheelEventGeneratedSignal;
}

} // namespace DevelWindow

} //namespace DALI_NAMESPACE

namespace Test
{
void EmitFramePresented(Dali::Window window)
{
  Dali::GetImplementation(window).EmitFramePresented();
}

Dali::Window::WindowSize GetWindowMinimumSize(Dali::Window window)
{
  return Dali::GetImplementation(window).mMinimumSize;
}

Dali::Window::WindowSize GetWindowMaximumSize(Dali::Window window)
{
  return Dali::GetImplementation(window).mMaximumSize;
}
} // namespace Test
