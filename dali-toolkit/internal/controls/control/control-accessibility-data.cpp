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
#include "control-accessibility-data.h"

// EXTERNAL INCLUDES
#include <algorithm>
#include <vector>

#include <dali/devel-api/actors/actor-devel.h>
#include <dali/devel-api/object/type-registry-helper.h>
#include <dali/integration-api/debug.h>
#include <dali/integration-api/scene.h>
#include <dali/integration-api/string-utils.h>

// INTERNAL INCLUDES
#include <dali-toolkit/devel-api/controls/control-accessible.h>

using Dali::Integration::GetStdString;
using Dali::Integration::InsertToMap;
using Dali::Integration::ToDaliString;
using Dali::Integration::ToDaliStringView;
using Dali::Integration::ToPropertyValue;

namespace DALI_NAMESPACE::Toolkit::Internal
{
namespace
{
static constexpr const char* READING_INFO_TYPE_NAME           = "name";
static constexpr const char* READING_INFO_TYPE_ATTRIBUTE_NAME = "reading_info_type";
static constexpr const char* READING_INFO_TYPE_ROLE           = "role";
static constexpr const char* READING_INFO_TYPE_DESCRIPTION    = "description";
static constexpr const char* READING_INFO_TYPE_STATE          = "state";
static constexpr const char* READING_INFO_TYPE_SEPARATOR      = "|";

Dali::Bounds IntersectGeometry(const Dali::Bounds& rect, const Dali::Bounds& parent)
{
  const float x = std::max(rect.x, parent.x);
  const float y = std::max(rect.y, parent.y);
  return {x, y, std::min(rect.x + rect.width, parent.x + parent.width) - x,
          std::min(rect.y + rect.height, parent.y + parent.height) - y};
}

// The default highlight nine-patch has a 5px fixed region on each side.
constexpr float MIN_HIGHLIGHT_SIZE = 10.0f;

Dali::Bounds GetWindowHighlightBounds(const Dali::Bounds& item, const Dali::Bounds& viewport)
{
  const auto overlap = IntersectGeometry(item, viewport);
  const auto width   = std::clamp(overlap.width, std::min(MIN_HIGHLIGHT_SIZE, viewport.width), viewport.width);
  const auto height  = std::clamp(overlap.height, std::min(MIN_HIGHLIGHT_SIZE, viewport.height), viewport.height);
  return {std::clamp(overlap.x, viewport.x, viewport.x + (viewport.width - width)),
          std::clamp(overlap.y, viewport.y, viewport.y + (viewport.height - height)), width, height};
}

static constexpr uint32_t DEFAULT_READING_INFO_TYPES_RAW_DATA = (1u << static_cast<uint32_t>(Dali::Integration::Accessibility::ReadingInfoType::NAME)) |
                                                                (1u << static_cast<uint32_t>(Dali::Integration::Accessibility::ReadingInfoType::ROLE)) |
                                                                (1u << static_cast<uint32_t>(Dali::Integration::Accessibility::ReadingInfoType::DESCRIPTION)) |
                                                                (1u << static_cast<uint32_t>(Dali::Integration::Accessibility::ReadingInfoType::STATE));

static constexpr uint32_t DEFAULT_DEVEL_CONTROL_ACCESSIBILITY_STATES_RAW_DATA = (1u << static_cast<uint32_t>(Accessibility::State::ENABLED)) |
                                                                                (0u << static_cast<uint32_t>(Accessibility::State::SELECTED)) |
                                                                                (0u << static_cast<uint32_t>(Accessibility::State::CHECKED)) |
                                                                                (0u << static_cast<uint32_t>(Accessibility::State::BUSY)) |
                                                                                (0u << static_cast<uint32_t>(Accessibility::State::EXPANDED));

} // unnamed namespace

Actor FindHighlightClippingAncestor(Actor item)
{
  for(auto parent = item.GetParent(); parent; parent = parent.GetParent())
  {
    const auto mode = parent.GetProperty<int32_t>(Actor::Property::CLIPPING_MODE);
    if(mode == ClippingMode::CLIP_CHILDREN ||
       (mode == ClippingMode::CLIP_TO_BOUNDING_BOX && parent.GetProperty<int32_t>(Actor::Property::DRAW_MODE) != DrawMode::OVERLAY_2D))
    {
      return parent;
    }
  }
  return {};
}

// A narrow or fully clipped inner container must not leave the overlay without
// room for the minimum outline. Keep the enclosing bounds on the affected axis.
Dali::Bounds Control::AccessibilityData::GetHighlightViewport(Dali::Bounds viewport, Actor item)
{
  std::vector<Dali::Bounds> ancestors;
  for(auto parent = FindHighlightClippingAncestor(item); parent; parent = FindHighlightClippingAncestor(parent))
  {
    ancestors.push_back(parent.CalculateCurrentScreenBounds());
  }
  for(auto parent = ancestors.rbegin(); parent != ancestors.rend(); ++parent)
  {
    const auto overlap = IntersectGeometry(viewport, *parent);
    if(overlap.width >= MIN_HIGHLIGHT_SIZE)
    {
      viewport.x     = overlap.x;
      viewport.width = overlap.width;
    }
    if(overlap.height >= MIN_HIGHLIGHT_SIZE)
    {
      viewport.y      = overlap.y;
      viewport.height = overlap.height;
    }
  }
  return viewport;
}

Control::AccessibilityData::AccessibilityData(ControlImpl& controlImpl)
: mAccessibilityGetNameSignal(),
  mAccessibilityGetDescriptionSignal(),
  mAccessibilityDoGestureSignal(),
  mControlImpl(controlImpl),
  mIsAccessibilityPositionPropertyNotificationSet(false),
  mIsAccessibilityPropertySetSignalRegistered(false)
{
  mAccessibilityProps.states = GetDefaultControlAccessibilityStates();
}

void Control::AccessibilityData::AppendAccessibilityAttribute(const std::string& key, const std::string value)
{
  Property::Value* checkedValue = mAccessibilityProps.extraAttributes.Find(ToDaliStringView(key));
  if(checkedValue)
  {
    mAccessibilityProps.extraAttributes[ToDaliString(key)] = ToPropertyValue(value);
  }
  else
  {
    InsertToMap(mAccessibilityProps.extraAttributes, key, value);
  }
}

void Control::AccessibilityData::CheckHighlightedObjectGeometry()
{
  auto accessible = GetAccessibleObject();
  if(DALI_LIKELY(accessible))
  {
    auto lastPosition   = accessible->GetLastPosition();
    auto accessibleRect = accessible->GetExtents(Dali::Devel::Accessibility::CoordinateType::WINDOW);
    auto rect           = accessibleRect;
    auto overlay        = mClippedHighlightOverlay.GetHandle();
    for(auto* parent = dynamic_cast<Toolkit::DevelControl::ControlAccessible*>(accessible->GetParent());
        parent; parent = dynamic_cast<Toolkit::DevelControl::ControlAccessible*>(parent->GetParent()))
    {
      auto bounds = parent->GetExtents(Dali::Devel::Accessibility::CoordinateType::WINDOW);
      rect = IntersectGeometry(rect, bounds);
      if(rect.width < 0.0f || rect.height < 0.0f)
      {
        break;
      }
    }
    const bool showing = rect.width > 0.0f && rect.height > 0.0f;
    auto highlight = mClippedHighlightActor.GetHandle();
    if(overlay && highlight)
    {
      auto clipper = overlay.GetParent();
      if(clipper && clipper.IsConnectedToScene())
      {
        const auto windowSize = Dali::Integration::Scene::Get(clipper).GetSize();
        const auto viewport   = GetHighlightViewport({0.0f, 0.0f, windowSize.x, windowSize.y}, mControlImpl.Self());
        const auto outline    = GetWindowHighlightBounds(accessibleRect, viewport);
        const Vector2 size(outline.width, outline.height);
        // The layer follows the clipper center while the outline remains screen-aligned.
        const auto bounds = clipper.CalculateCurrentScreenBounds();
        highlight.SetProperty(Actor::Property::POSITION, Vector3(outline.x - (bounds.x + bounds.width * 0.5f),
                                                                  outline.y - (bounds.y + bounds.height * 0.5f), 0.0f));
        if(highlight.GetProperty<Vector2>(DevelActor::Property::MINIMUM_SIZE) != size ||
           highlight.GetProperty<Vector2>(DevelActor::Property::MAXIMUM_SIZE) != size)
        {
          // Derived accessibles can set SIZE again after GrabHighlight().
          // Fix both layout limits so that request cannot expand the window outline.
          highlight.SetProperty(DevelActor::Property::MINIMUM_SIZE, size);
          highlight.SetProperty(DevelActor::Property::MAXIMUM_SIZE, size);
          highlight.SetProperty(Actor::Property::SIZE, size);
        }
      }
    }

    const bool movedX = !Dali::Equals(accessibleRect.x, lastPosition.x);
    const bool movedY = !Dali::Equals(accessibleRect.y, lastPosition.y);

    switch(mAccessibilityLastScreenRelativeMoveType)
    {
      case Dali::Devel::Accessibility::ScreenRelativeMoveType::OUTSIDE:
      {
        if(showing)
        {
          mAccessibilityLastScreenRelativeMoveType = Dali::Devel::Accessibility::ScreenRelativeMoveType::INSIDE;
        }
        break;
      }
      case Dali::Devel::Accessibility::ScreenRelativeMoveType::INSIDE:
      {
        if(rect.width <= 0.0f && movedX)
        {
          mAccessibilityLastScreenRelativeMoveType = (accessibleRect.x < lastPosition.x) ? Dali::Devel::Accessibility::ScreenRelativeMoveType::OUTGOING_TOP_LEFT : Dali::Devel::Accessibility::ScreenRelativeMoveType::OUTGOING_BOTTOM_RIGHT;
        }
        if(rect.height <= 0.0f && movedY)
        {
          mAccessibilityLastScreenRelativeMoveType = (accessibleRect.y < lastPosition.y) ? Dali::Devel::Accessibility::ScreenRelativeMoveType::OUTGOING_TOP_LEFT : Dali::Devel::Accessibility::ScreenRelativeMoveType::OUTGOING_BOTTOM_RIGHT;
        }
        // notify AT-clients on outgoing moves only
        if(mAccessibilityLastScreenRelativeMoveType != Dali::Devel::Accessibility::ScreenRelativeMoveType::INSIDE)
        {
          accessible->EmitMovedOutOfScreen(mAccessibilityLastScreenRelativeMoveType);
        }
        break;
      }
      case Dali::Devel::Accessibility::ScreenRelativeMoveType::OUTGOING_TOP_LEFT:
      case Dali::Devel::Accessibility::ScreenRelativeMoveType::OUTGOING_BOTTOM_RIGHT:
      {
        if(showing)
        {
          mAccessibilityLastScreenRelativeMoveType = Dali::Devel::Accessibility::ScreenRelativeMoveType::INSIDE;
        }
        else
        {
          mAccessibilityLastScreenRelativeMoveType = Dali::Devel::Accessibility::ScreenRelativeMoveType::OUTSIDE;
        }
        break;
      }
      default:
      {
        break;
      }
    }

    accessible->SetLastPosition(Vector2(accessibleRect.x, accessibleRect.y));
  }
}

void Control::AccessibilityData::RegisterAccessibilityPositionPropertyNotification(Dali::Actor overlay)
{
  if(mIsAccessibilityPositionPropertyNotificationSet)
  {
    return;
  }
  // set default value until first move of object is detected
  mAccessibilityLastScreenRelativeMoveType = Dali::Devel::Accessibility::ScreenRelativeMoveType::OUTSIDE;
  // recalculate mAccessibilityLastScreenRelativeMoveType accordingly to the initial position
  mClippedHighlightOverlay = overlay;
  if(overlay)
  {
    auto highlight = overlay.GetChildAt(0);
    mClippedHighlightActor = highlight;
    mHighlightParentOrigin = highlight.GetProperty<Vector3>(Actor::Property::PARENT_ORIGIN);
    highlight.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
    mHighlightMinimumSize = highlight.GetProperty<Vector2>(DevelActor::Property::MINIMUM_SIZE);
    mHighlightMaximumSize = highlight.GetProperty<Vector2>(DevelActor::Property::MAXIMUM_SIZE);
    auto item = mControlImpl.Self();
    item.OnSceneVisibilityChangedSignal().Connect(this, &Control::AccessibilityData::OnHighlightedActorVisibilityChanged);
    OnHighlightedActorVisibilityChanged(item, item.IsOnSceneVisible());
  }
  CheckHighlightedObjectGeometry();
  mAccessibilityPositionNotification = mControlImpl.Self().AddPropertyNotification(Actor::Property::WORLD_POSITION, StepCondition(1.0f, 1.0f));
  mAccessibilityPositionNotification.SetNotifyMode(PropertyNotification::NOTIFY_ON_CHANGED);
  mAccessibilityPositionNotification.NotifySignal().Connect(this, [this](PropertyNotification)
  { CheckHighlightedObjectGeometry(); });
  mIsAccessibilityPositionPropertyNotificationSet = true;
}

void Control::AccessibilityData::UnregisterAccessibilityPositionPropertyNotification()
{
  auto item = mControlImpl.Self();
  item.RemovePropertyNotification(mAccessibilityPositionNotification);
  if(auto overlay = mClippedHighlightOverlay.GetHandle())
  {
    item.OnSceneVisibilityChangedSignal().Disconnect(this, &Control::AccessibilityData::OnHighlightedActorVisibilityChanged);
    overlay.SetProperty(Actor::Property::VISIBLE, false);
  }
  if(auto highlight = mClippedHighlightActor.GetHandle())
  {
    highlight.SetProperty(Actor::Property::PARENT_ORIGIN, mHighlightParentOrigin);
    highlight.SetProperty(DevelActor::Property::MINIMUM_SIZE, mHighlightMinimumSize);
    highlight.SetProperty(DevelActor::Property::MAXIMUM_SIZE, mHighlightMaximumSize);
  }
  mClippedHighlightOverlay = {};
  mClippedHighlightActor   = {};
  mIsAccessibilityPositionPropertyNotificationSet = false;
}

void Control::AccessibilityData::OnHighlightedActorVisibilityChanged(Dali::Actor actor, bool visible)
{
  if(auto overlay = mClippedHighlightOverlay.GetHandle())
  {
    auto clipper = overlay.GetParent();
    while(actor && actor != clipper)
    {
      actor = actor.GetParent();
    }
    overlay.SetProperty(Actor::Property::VISIBLE, visible && clipper && actor == clipper);
  }
}

void Control::AccessibilityData::RegisterAccessibilityPropertySetSignal()
{
  if(mIsAccessibilityPropertySetSignalRegistered)
  {
    return;
  }
  mControlImpl.Self().PropertySetSignal().Connect(this, &Control::AccessibilityData::OnAccessibilityPropertySet);
  mIsAccessibilityPropertySetSignalRegistered = true;
}

void Control::AccessibilityData::UnregisterAccessibilityPropertySetSignal()
{
  if(!mIsAccessibilityPropertySetSignalRegistered)
  {
    return;
  }
  mControlImpl.Self().PropertySetSignal().Disconnect(this, &Control::AccessibilityData::OnAccessibilityPropertySet);
  mIsAccessibilityPropertySetSignalRegistered = false;
}

void Control::AccessibilityData::OnAccessibilityPropertySet(Dali::Handle handle, Dali::Property::Index index, const Dali::Property::Value& value)
{
  auto accessible = GetAccessibleObject();
  if(DALI_LIKELY(accessible))
  {
    if(mAccessibilityGetNameSignal.Empty())
    {
      if(index == DevelControl::Property::ACCESSIBILITY_NAME || (mAccessibilityProps.name.empty() && index == accessible->GetNamePropertyIndex()))
      {
        accessible->Emit(Dali::Devel::Accessibility::ObjectPropertyChangeEvent::NAME);
        return;
      }
    }

    if(mAccessibilityGetDescriptionSignal.Empty())
    {
      if(index == DevelControl::Property::ACCESSIBILITY_DESCRIPTION || (mAccessibilityProps.description.empty() && index == accessible->GetDescriptionPropertyIndex()))
      {
        accessible->Emit(Dali::Devel::Accessibility::ObjectPropertyChangeEvent::DESCRIPTION);
        return;
      }
    }

    if(index == DevelControl::Property::ACCESSIBILITY_VALUE)
    {
      accessible->Emit(Dali::Devel::Accessibility::ObjectPropertyChangeEvent::VALUE);
      return;
    }
  }
}

Dali::Integration::Accessibility::ReadingInfoTypes Control::AccessibilityData::GetAccessibilityReadingInfoType() const
{
  std::string value{};
  auto        place = mAccessibilityProps.extraAttributes.Find(READING_INFO_TYPE_ATTRIBUTE_NAME);

  if(!place)
  {
    return GetDefaultReadingInfoTypes();
  }

  if(!GetStdString(*place, value))
  {
    return {};
  }

  Dali::Integration::Accessibility::ReadingInfoTypes types;

  if(value.find(READING_INFO_TYPE_NAME) != std::string::npos)
  {
    types[Dali::Integration::Accessibility::ReadingInfoType::NAME] = true;
  }
  if(value.find(READING_INFO_TYPE_ROLE) != std::string::npos)
  {
    types[Dali::Integration::Accessibility::ReadingInfoType::ROLE] = true;
  }
  if(value.find(READING_INFO_TYPE_DESCRIPTION) != std::string::npos)
  {
    types[Dali::Integration::Accessibility::ReadingInfoType::DESCRIPTION] = true;
  }
  if(value.find(READING_INFO_TYPE_STATE) != std::string::npos)
  {
    types[Dali::Integration::Accessibility::ReadingInfoType::STATE] = true;
  }

  return types;
}

void Control::AccessibilityData::RemoveAccessibilityAttribute(const std::string& key)
{
  Property::Value* value = mAccessibilityProps.extraAttributes.Find(ToDaliStringView(key));
  if(value)
  {
    mAccessibilityProps.extraAttributes[ToDaliString(key)] = Property::Value();
  }
}

void Control::AccessibilityData::ClearAccessibilityAttributes()
{
  mAccessibilityProps.extraAttributes.Clear();
}

void Control::AccessibilityData::SetAccessibilityReadingInfoType(const Dali::Integration::Accessibility::ReadingInfoTypes types)
{
  std::string value{};
  if(types[Dali::Integration::Accessibility::ReadingInfoType::NAME])
  {
    value += READING_INFO_TYPE_NAME;
  }
  if(types[Dali::Integration::Accessibility::ReadingInfoType::ROLE])
  {
    if(!value.empty())
    {
      value += READING_INFO_TYPE_SEPARATOR;
    }
    value += READING_INFO_TYPE_ROLE;
  }
  if(types[Dali::Integration::Accessibility::ReadingInfoType::DESCRIPTION])
  {
    if(!value.empty())
    {
      value += READING_INFO_TYPE_SEPARATOR;
    }
    value += READING_INFO_TYPE_DESCRIPTION;
  }
  if(types[Dali::Integration::Accessibility::ReadingInfoType::STATE])
  {
    if(!value.empty())
    {
      value += READING_INFO_TYPE_SEPARATOR;
    }
    value += READING_INFO_TYPE_STATE;
  }
  AppendAccessibilityAttribute(READING_INFO_TYPE_ATTRIBUTE_NAME, value);
}

SharedPtr<DevelControl::ControlAccessible> Control::AccessibilityData::GetAccessibleObject()
{
  return DynamicPointerCast<DevelControl::ControlAccessible>(Dali::Accessibility::Accessible::GetOwningPtr(mControlImpl.Self()));
}

Dali::Integration::Accessibility::ReadingInfoTypes Control::AccessibilityData::GetDefaultReadingInfoTypes()
{
  return Dali::Integration::Accessibility::ReadingInfoTypes{DEFAULT_READING_INFO_TYPES_RAW_DATA};
}

uint32_t Control::AccessibilityData::GetDefaultControlAccessibilityStates()
{
  return DEFAULT_DEVEL_CONTROL_ACCESSIBILITY_STATES_RAW_DATA;
}

} //namespace DALI_NAMESPACE::Toolkit::Internal
