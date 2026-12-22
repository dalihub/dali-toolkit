#ifndef TOOLKIT_WINDOW_H
#define TOOLKIT_WINDOW_H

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
#include <dali/integration-api/scene.h>
#include <dali/public-api/adaptor-framework/window-data.h>
#include <dali/public-api/adaptor-framework/window-definitions.h>
#include <dali/public-api/common/dali-string.h>
#include <dali/public-api/math/int-pair.h>
#include <dali/public-api/math/rect.h>
#include <dali/public-api/object/base-handle.h>
#include <dali/public-api/signals/callback.h>
#include <dali/public-api/signals/dali-signal.h>

namespace DALI_NAMESPACE
{
class Actor;
class Layer;
class RenderSurfaceInterface;
class KeyEvent;
class TouchEvent;
class WheelEvent;

typedef Dali::BoundsInteger PositionSize;

namespace Internal
{
namespace Adaptor
{
class Window;
}
} // namespace Internal

class Window;
typedef Signal<void(Window, bool)>      FocusChangedSignalType;
typedef Signal<void(Window, Int32Pair)> ResizedSignalType;

class Window : public BaseHandle
{
public:
  using WindowSize     = Int32Pair;
  using WindowPosition = Int32Pair;

  using KeyEventSignalType          = Signal<void(Window, KeyEvent)>;
  using TouchEventSignalType        = Signal<void(Window, TouchEvent)>;
  using WheelEventSignalType        = Signal<void(Window, WheelEvent)>;
  using ResizedSignalType           = Signal<void(Window, WindowSize)>;
  using MovedSignalType             = Signal<void(Window, WindowPosition)>;
  using VisibilityChangedSignalType = Signal<void(Window, bool)>;

  static Window New(PositionSize windowPosition, const Dali::String& name, bool isTransparent = false);
  static Window New(PositionSize windowPosition, const Dali::String& name, const Dali::String& className, bool isTransparent = false);

  Window();
  ~Window();
  Window(const Window& handle);
  Window& operator=(const Window& rhs);
  Window(Window&& rhs);
  Window&       operator=(Window&& rhs);
  static Window DownCast(BaseHandle handle);
  static Window Get(Actor actor);

  void         SetPositionSize(PositionSize positionSize);
  PositionSize GetPositionSize() const;
  void         RequestMoveToServer();

  Dali::Integration::Scene                   GetScene();
  Dali::Integration::RenderSurfaceInterface& GetRenderSurface();
  void                                       Add(Dali::Actor actor);
  void                                       Remove(Dali::Actor actor);
  Dali::Layer                                GetRootLayer() const;
  uint32_t                                   GetLayerCount() const;
  Dali::Layer                                GetLayer(uint32_t depth) const;
  int32_t                                    GetNativeId() const;
  Dali::Layer                                GetOverlayLayer();
  void                                       SetBackgroundColor(const Vector4& color);
  Vector4                                    GetBackgroundColor() const;
  void                                       Raise();
  void                                       Lower();
  void                                       Show();
  void                                       Hide();
  bool                                       IsVisible() const;
  bool                                       IsFocused() const;
  void                                       SetAcceptFocus(bool accept);
  bool                                       IsFocusAcceptable() const;
  void                                       SetPreferredOrientation(WindowOrientation orientation);
  WindowOrientation                          GetPreferredOrientation();
  WindowOrientation                          GetCurrentOrientation();
  bool                                       IsOrientationChanging() const;
  void                                       SetType(WindowType type);
  WindowType                                 GetType() const;
  void                                       EnableFloatingMode(bool enable);
  bool                                       IsFloatingModeEnabled() const;
  void                                       SetAlwaysOnTop(bool alwaysOnTop);
  bool                                       IsAlwaysOnTop() const;
  void                                       SetOpaqueState(bool opaque);
  bool                                       IsOpaqueState() const;
  void                                       SetPartialUpdateEnabled(bool enabled);
  bool                                       IsPartialUpdateEnabled() const;
  void                                       SetFrontBufferRenderingEnabled(bool enable);
  bool                                       IsFrontBufferRenderingEnabled() const;
  void                                       EnableScreenReaderAutoRead(bool enable);
  bool                                       IsScreenReaderAutoReadEnabled() const;
  void                                       SetScreen(const Dali::String& screenName);
  Dali::String                               GetScreen() const;
  Int32Pair                                  GetScreenSize() const;
  FocusChangedSignalType&                    FocusChangedSignal();
  ResizedSignalType&                         ResizedSignal();
  MovedSignalType&                           MovedSignal();
  MovedSignalType&                           MoveCompletedSignal();
  ResizedSignalType&                         ResizeCompletedSignal();
  KeyEventSignalType&                        KeyEventSignal();
  TouchEventSignalType&                      TouchEventSignal();
  WheelEventSignalType&                      WheelEventSignal();
  VisibilityChangedSignalType&               VisibilityChangedSignal();

  bool         IsMaximized() const;
  void         Maximize(bool maximize);
  bool         IsMinimized() const;
  void         Minimize(bool minimize);
  void         SetMinimumSize(WindowSize size);
  void         SetMaximumSize(WindowSize size);
  unsigned int AddAuxiliaryHint(const Dali::String& hint, const Dali::String& value);
  bool         RemoveAuxiliaryHint(unsigned int id);
  bool         SetAuxiliaryHintValue(unsigned int id, const Dali::String& value);
  Dali::String GetAuxiliaryHintValue(unsigned int id) const;
  unsigned int GetAuxiliaryHintId(const Dali::String& hint) const;
  void         AddFramePresentedCallback(Callback<void(int32_t)> callback, int32_t frameId);

  Dali::RenderTaskList GetRenderTaskList();
  void                 KeepRendering(float durationSeconds);

public:
  explicit Window(Internal::Adaptor::Window* window);
};

Internal::Adaptor::Window&       GetImplementation(Dali::Window& window);
const Internal::Adaptor::Window& GetImplementation(const Dali::Window& window);

namespace DevelWindow
{
typedef Signal<void()>                   EventProcessingFinishedSignalType;
typedef Signal<bool(Window, KeyEvent)>   KeyEventGeneratedSignalType;
typedef Signal<bool(Window, WheelEvent)> WheelEventGeneratedSignalType;

int  GetPhysicalOrientation(Window window);
void RequestResizeToServer(Window window, WindowResizeDirection direction);

EventProcessingFinishedSignalType& EventProcessingFinishedSignal(Window window);
KeyEventGeneratedSignalType&       KeyEventGeneratedSignal(Dali::Window window);
WheelEventGeneratedSignalType&     WheelEventGeneratedSignal(Dali::Window window);
} // namespace DevelWindow

} //namespace DALI_NAMESPACE

namespace Test
{
void                     EmitFramePresented(Dali::Window window);
Dali::Window::WindowSize GetWindowMinimumSize(Dali::Window window);
Dali::Window::WindowSize GetWindowMaximumSize(Dali::Window window);
} // namespace Test

#endif // TOOLKIT_WINDOW_H
