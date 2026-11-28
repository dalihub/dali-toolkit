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
#include "control-accessible.h"

// EXTERNAL INCLUDES
#ifdef DGETTEXT_ENABLED
#include <libintl.h>
#endif

#include <dali/devel-api/actors/actor-devel.h>
#include <dali/devel-api/actors/actor-enumerations-devel.h>
#include <dali/devel-api/object/type-info.h>
#include <dali/integration-api/adaptor-framework/accessibility/accessibility-bridge.h>
#include <dali/integration-api/debug.h>
#include <dali/integration-api/string-utils.h>
#include <dali/public-api/object/property-map.h>

// INTERNAL INCLUDES
#include <dali-toolkit/devel-api/asset-manager/asset-manager.h>
#include <dali-toolkit/devel-api/property-bridge/property-bridge.h>
#include <dali-toolkit/internal/controls/control/control-accessibility-data.h>
#include <dali-toolkit/internal/visuals/image/image-visual.h>
#include <dali-toolkit/public-api/controls/control-impl.h>
#include <dali-toolkit/public-api/controls/control.h>
#include <dali-toolkit/public-api/controls/image-view/image-view.h>
#include <dali-toolkit/public-api/focus-manager/keyboard-focus-manager.h>

using Dali::Integration::GetStdString;
using Dali::Integration::ToDaliString;
using Dali::Integration::ToStdString;

namespace DALI_NAMESPACE::Toolkit::DevelControl
{
namespace
{
#if defined(DEBUG_ENABLED)
Debug::Filter* gLogFilter = Debug::Filter::New(Debug::NoLogging, false, "LOG_CONTROL_ACCESSIBLE");
#endif

uint32_t ControlAccessibilityStateToMask(Accessibility::State state)
{
  return 1u << static_cast<uint32_t>(state);
}

bool HasAccessibilityState(uint32_t states, Accessibility::State state)
{
  return (states & ControlAccessibilityStateToMask(state)) != 0u;
}

constexpr const char* ATTR_IMG_SRC_KEY = "imgSrc";

// The gettext domain carries the API major (dali3-toolkit); the build defines it.
#ifndef DALI_TOOLKIT_TEXT_DOMAIN
#define DALI_TOOLKIT_TEXT_DOMAIN "dali-toolkit"
#endif

std::string GetLocaleText(std::string string, const char* domain = DALI_TOOLKIT_TEXT_DOMAIN)
{
#ifdef DGETTEXT_ENABLED
  /*TODO: currently non-localized string is used as a key for translation lookup. In case the lookup key formatting is forced
          consider calling utility function for converting non-localized string into well-formatted key before lookup. */
  return dgettext(domain, string.c_str());
#else
  return string;
#endif
}

Dali::Actor CreateHighlightIndicatorActor()
{
  std::string focusBorderImagePath(AssetManager::GetDaliImagePath());
  focusBorderImagePath += "/keyboard_focus.9.webp";

  // Create the default if it hasn't been set and one that's shared by all the
  // keyboard focusable actors
  auto actor = Toolkit::ImageView::New(ToDaliString(focusBorderImagePath));
  DevelActor::SetResizePolicy(actor, ResizePolicy::FILL_TO_PARENT, Dimension::ALL_DIMENSIONS);

  DevelControl::AppendAccessibilityAttribute(actor, "highlight", std::string());
  actor.SetProperty(Toolkit::DevelControl::Property::ACCESSIBILITY_HIGHLIGHTABLE, false);

  return actor;
}

Actor GetHighlightOverlay(Actor clipper)
{
  constexpr const char* name = "AccessibilityHighlightOverlay";
  for(uint32_t i = 0; i < clipper.GetChildCount(); ++i)
  {
    auto child = clipper.GetChildAt(i);
    if(child.GetName() == name)
    {
      child.RaiseToTop();
      return child;
    }
  }

  // Keep the outline in the clipper's render layer so popups can cover it.
  auto overlay = Actor::New();
  overlay.SetProperty(Actor::Property::NAME, name);
  overlay.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::CENTER);
  overlay.SetProperty(Actor::Property::PIVOT, Pivot::CENTER);
  overlay.SetProperty(Actor::Property::INHERIT_SCALE, false);
  overlay.SetProperty(Actor::Property::INHERIT_ORIENTATION, false);
  overlay.SetProperty(Actor::Property::SENSITIVE, false);
  clipper.Add(overlay);
  return overlay;
}

std::string FetchImageSrcFromMap(const Dali::Property::Map& imageMap)
{
  auto urlVal = imageMap.Find(Toolkit::ImageVisual::Property::URL);
  if(urlVal)
  {
    if(urlVal->GetType() == Dali::Property::STRING)
    {
      return ToStdString(*urlVal);
    }
    else if(urlVal->GetType() == Dali::Property::ARRAY)
    {
      auto urlArray = urlVal->GetArray();
      if(urlArray && !urlArray->Empty())
      {
        // Returns first element if url is an array
        return ToStdString((*urlArray)[0].Get<Dali::String>());
      }
    }
  }
  return {};
}

std::string FetchImageSrc(const Toolkit::ImageView& imageView)
{
  Dali::Property::Value urlValue = imageView.GetProperty(Toolkit::ImageView::Property::IMAGE);
  std::string           url;
  if(GetStdString(urlValue, url))
  {
    return url;
  }

  const auto imageMap = imageView.GetProperty<Dali::Property::Map>(Toolkit::ImageView::Property::IMAGE);
  if(!imageMap.Empty())
  {
    return FetchImageSrcFromMap(imageMap);
  }
  return {};
}

bool IsAccessibilityRole(int32_t rawRole)
{
  return rawRole >= static_cast<int32_t>(Dali::Integration::Accessibility::Role::INVALID) && rawRole < static_cast<int32_t>(Dali::Integration::Accessibility::Role::MAX_COUNT);
}

bool IsRoleV2(int32_t rawRole)
{
  return rawRole >= static_cast<int32_t>(Accessibility::ROLE_START_INDEX) && rawRole < static_cast<int32_t>(Accessibility::Role::MAX_COUNT);
}

#define TO_V1_ROLE_TYPE(v2RoleType, v1RoleType) \
  case Accessibility::Role::v2RoleType:         \
  {                                             \
    return Role::v1RoleType;                    \
  }
#define TO_SAME_ROLE_TYPE(roleType)   \
  case Accessibility::Role::roleType: \
  {                                   \
    return Role::roleType;            \
  }

Dali::Integration::Accessibility::Role ConvertV2RoleToAccessibilityRole(Accessibility::Role role)
{
  using Dali::Integration::Accessibility::Role;
  switch(role)
  {
    TO_V1_ROLE_TYPE(ADJUSTABLE, SLIDER)
    TO_SAME_ROLE_TYPE(ALERT)
    TO_V1_ROLE_TYPE(BUTTON, PUSH_BUTTON)
    TO_SAME_ROLE_TYPE(CHECK_BOX)
    TO_SAME_ROLE_TYPE(COMBO_BOX)
    TO_V1_ROLE_TYPE(CONTAINER, FILLER)
    TO_SAME_ROLE_TYPE(DIALOG)
    TO_SAME_ROLE_TYPE(ENTRY)
    TO_SAME_ROLE_TYPE(HEADER)
    TO_SAME_ROLE_TYPE(IMAGE)
    TO_SAME_ROLE_TYPE(LINK)
    TO_SAME_ROLE_TYPE(LIST)
    TO_SAME_ROLE_TYPE(LIST_ITEM)
    TO_SAME_ROLE_TYPE(MENU)
    TO_SAME_ROLE_TYPE(MENU_BAR)
    TO_SAME_ROLE_TYPE(MENU_ITEM)
    TO_V1_ROLE_TYPE(NONE, UNKNOWN)
    TO_SAME_ROLE_TYPE(NOTIFICATION)
    TO_SAME_ROLE_TYPE(PASSWORD_TEXT)
    TO_SAME_ROLE_TYPE(POPUP_MENU)
    TO_SAME_ROLE_TYPE(PROGRESS_BAR)
    TO_SAME_ROLE_TYPE(RADIO_BUTTON)
    TO_SAME_ROLE_TYPE(SCROLL_BAR)
    TO_SAME_ROLE_TYPE(SPIN_BUTTON)
    TO_V1_ROLE_TYPE(TAB, PAGE_TAB)
    TO_V1_ROLE_TYPE(TAB_LIST, PAGE_TAB_LIST)
    TO_V1_ROLE_TYPE(TEXT, LABEL)
    TO_SAME_ROLE_TYPE(TOGGLE_BUTTON)
    TO_SAME_ROLE_TYPE(TOOL_BAR)
    TO_V1_ROLE_TYPE(SCENE_3D, FILLER)
    TO_V1_ROLE_TYPE(MODEL, IMAGE)
    default:
    {
      return Role::UNKNOWN;
    }
  }
}

Dali::Integration::Accessibility::Role ConvertRawRoleToAccessibilityRole(int32_t rawRole)
{
  if(IsAccessibilityRole(rawRole))
  {
    return static_cast<Dali::Integration::Accessibility::Role>(rawRole);
  }
  else if(IsRoleV2(rawRole))
  {
    return ConvertV2RoleToAccessibilityRole(static_cast<Accessibility::Role>(rawRole));
  }
  else
  {
    return Dali::Integration::Accessibility::Role::UNKNOWN;
  }
}

bool IsModalRole(int32_t rawRole)
{
  return IsRoleV2(rawRole) && (static_cast<Accessibility::Role>(rawRole) == Accessibility::Role::ALERT ||
                               static_cast<Accessibility::Role>(rawRole) == Accessibility::Role::DIALOG ||
                               static_cast<Accessibility::Role>(rawRole) == Accessibility::Role::POPUP_MENU);
}

bool IsScene3DRole(int32_t rawRole)
{
  return IsRoleV2(rawRole) && (static_cast<Accessibility::Role>(rawRole) == Accessibility::Role::SCENE_3D);
}

bool IsHighlightableRole(int32_t rawRole)
{
  return IsRoleV2(rawRole) && static_cast<Accessibility::Role>(rawRole) != Accessibility::Role::NONE;
}

using Dali::Toolkit::Internal::TriStateProperty;
bool IsHighlightable(TriStateProperty highlightable, int32_t rawRole)
{
  switch(highlightable)
  {
    case TriStateProperty::AUTO:
    {
      return IsHighlightableRole(rawRole);
    }
    case TriStateProperty::TRUE:
    {
      return true;
    }
    default:
    {
      return false;
    }
  }
}

} // unnamed namespace

ControlAccessible::ControlAccessible(Dali::Actor self)
: ActorAccessible(self),
  mStatesSnapshot(0u)
{
}

std::string ControlAccessible::GetName() const
{
  auto control = Dali::Toolkit::Control::DownCast(Self());

  ControlImpl&       controlImpl     = GetImplementation(control);
  Internal::Control& internalControl = Internal::Control::Get(controlImpl);
  std::string        name;

  auto* accessibilityData = internalControl.GetAccessibilityData();
  if(DALI_LIKELY(accessibilityData) && !accessibilityData->mAccessibilityGetNameSignal.Empty())
  {
    accessibilityData->mAccessibilityGetNameSignal.Emit(name);
  }
  else if(DALI_LIKELY(accessibilityData) && !accessibilityData->mAccessibilityProps.name.empty())
  {
    name = accessibilityData->mAccessibilityProps.name;
  }
  else if(auto raw = GetNameRaw(); !raw.first.empty() || raw.second)
  {
    name = raw.first;
  }
  else
  {
    name = Dali::Integration::ToStdString(Self().GetProperty(Actor::Property::NAME));
  }

  return GetLocaleText(name);
}

std::pair<std::string, bool> ControlAccessible::GetNameRaw() const
{
  return {"", false};
}

std::string ControlAccessible::GetDescription() const
{
  auto control = Dali::Toolkit::Control::DownCast(Self());

  ControlImpl&       controlImpl     = GetImplementation(control);
  Internal::Control& internalControl = Internal::Control::Get(controlImpl);
  std::string        description;

  auto* accessibilityData = internalControl.GetAccessibilityData();
  if(DALI_LIKELY(accessibilityData) && !accessibilityData->mAccessibilityGetDescriptionSignal.Empty())
  {
    accessibilityData->mAccessibilityGetDescriptionSignal.Emit(description);
  }
  else if(DALI_LIKELY(accessibilityData) && !accessibilityData->mAccessibilityProps.description.empty())
  {
    description = accessibilityData->mAccessibilityProps.description;
  }
  else
  {
    description = GetDescriptionRaw();
  }

  return GetLocaleText(description);
}

std::string ControlAccessible::GetDescriptionRaw() const
{
  return {};
}

std::string ControlAccessible::GetValue() const
{
  return Dali::Integration::ToStdString(Self().GetProperty(Toolkit::DevelControl::Property::ACCESSIBILITY_VALUE));
}

Dali::Integration::Accessibility::Role ControlAccessible::GetRole() const
{
  int32_t rawRole = Self().GetProperty<int32_t>(Toolkit::DevelControl::Property::ACCESSIBILITY_ROLE);
  return ConvertRawRoleToAccessibilityRole(rawRole);
}

std::string ControlAccessible::GetLocalizedRoleName() const
{
  return GetLocaleText(GetRoleName());
}

bool ControlAccessible::IsShowing()
{
  Dali::Actor self = Self();
  if(Dali::EqualsZero(self.GetProperty<Vector4>(Actor::Property::WORLD_COLOR_MULTIPLIER).a) || self.GetProperty<bool>(Dali::DevelActor::Property::CULLED) || !self.IsOnSceneVisible())
  {
    return false;
  }

  return true;
}

void ControlAccessible::ApplyAccessibilityProps(Dali::Integration::Accessibility::States& states)
{
  using Dali::Integration::Accessibility::State;
  auto control = Dali::Toolkit::Control::DownCast(Self());

  ControlImpl& controlImpl     = GetImplementation(control);
  auto&        internalControl = Internal::Control::Get(controlImpl);

  uint32_t controlStates{};

  int32_t rawRole = control.GetProperty<int32_t>(Toolkit::DevelControl::Property::ACCESSIBILITY_ROLE);

  bool             isModal       = false;
  TriStateProperty highlightable = TriStateProperty::AUTO;

  const auto* accessibilityData = internalControl.GetAccessibilityData();
  if(DALI_LIKELY(accessibilityData))
  {
    const auto& props = accessibilityData->mAccessibilityProps;

    controlStates = props.states;
    isModal       = props.isModal;
    highlightable = props.isHighlightable;
  }
  else
  {
    // Default states
    // TODO : Couldn't we get this value from ControlImpl::AccessibilityData::GetDefaultControlAccessibilityStates();
    controlStates |= ControlAccessibilityStateToMask(Accessibility::State::ENABLED);
  }

  // Apply states
  states[State::ENABLED]  = HasAccessibilityState(controlStates, Accessibility::State::ENABLED);
  states[State::SELECTED] = HasAccessibilityState(controlStates, Accessibility::State::SELECTED);
  states[State::CHECKED]  = HasAccessibilityState(controlStates, Accessibility::State::CHECKED);
  states[State::BUSY]     = HasAccessibilityState(controlStates, Accessibility::State::BUSY);
  states[State::EXPANDED] = HasAccessibilityState(controlStates, Accessibility::State::EXPANDED);

  // Apply traits
  states[State::MODAL]         = isModal || IsModalRole(rawRole);
  states[State::HIGHLIGHTABLE] = IsHighlightable(highlightable, rawRole);
}

Dali::Integration::Accessibility::States ControlAccessible::CalculateStates()
{
  using Dali::Integration::Accessibility::State;

  Dali::Actor                              self = Self();
  Dali::Integration::Accessibility::States states;

  states[State::FOCUSABLE]   = self.GetProperty<bool>(Actor::Property::FOCUSABLE);
  states[State::FOCUSED]     = Toolkit::KeyboardFocusManager::Get().GetCurrentFocusActor() == self;
  states[State::HIGHLIGHTED] = IsHighlighted();
  states[State::SENSITIVE]   = (Dali::DevelActor::IsHittable(self) && Dali::DevelActor::GetTouchRequired(self));
  states[State::VISIBLE]     = self.GetProperty<bool>(Actor::Property::VISIBLE);
  states[State::SHOWING]     = IsShowing();
  states[State::DEFUNCT]     = !self.GetProperty(Dali::DevelActor::Property::CONNECTED_TO_SCENE).Get<bool>();

  ApplyAccessibilityProps(states);

  return states;
}

Dali::Integration::Accessibility::States ControlAccessible::GetStates()
{
  return CalculateStates();
}

Dali::Devel::Accessibility::Attributes ControlAccessible::GetAttributes() const
{
  static const std::string automationIdKey = "automationId";
  static const std::string classKey        = "class";

  Dali::Devel::Accessibility::Attributes result;
  Toolkit::Control                       control        = Toolkit::Control::DownCast(Self());
  Dali::Property::Value                  property       = control.GetProperty(DevelControl::Property::ACCESSIBILITY_ATTRIBUTES);
  Dali::Property::Map*                   attributeMap   = property.GetMap();
  std::size_t                            attributeCount = attributeMap ? attributeMap->Count() : 0U;

  for(std::size_t i = 0; i < attributeCount; i++)
  {
    Dali::Property::Key mapKey = attributeMap->GetKeyAt(i);
    std::string         mapValue;

    if(mapKey.type == Dali::Property::Key::Type::STRING && Dali::Integration::GetStdString(attributeMap->GetValue(i), mapValue))
    {
      result.emplace(Dali::Integration::ToStdString(mapKey.stringKey), std::move(mapValue));
    }
  }

  auto automationId = Dali::Integration::ToStdString(control.GetProperty(DevelControl::Property::AUTOMATION_ID));
  if(!automationId.empty())
  {
    result.emplace(automationIdKey, std::move(automationId));
  }

  if(auto imageView = Toolkit::ImageView::DownCast(Self()))
  {
    auto imageSrc = FetchImageSrc(imageView);
    if(!imageSrc.empty())
    {
      result.emplace(ATTR_IMG_SRC_KEY, std::move(imageSrc));
    }
  }

  // Add "class" if not present already
  if(result.find(classKey) == result.end())
  {
    Dali::TypeInfo typeInfo;
    Self().GetTypeInfo(typeInfo);
    if(typeInfo)
    {
      std::string typeName = Dali::Integration::ToStdString(typeInfo.GetName());

      result.emplace(classKey, typeName);

      // Save the 'typeName' so we don't have to calculate it again
      DevelControl::AppendAccessibilityAttribute(control, classKey, typeName);
    }
  }

  return result;
}

void ControlAccessible::InitDefaultFeatures()
{
  Dali::Accessibility::ActorAccessible::InitDefaultFeatures();
  AddFeature<Dali::Accessibility::Action>(SharedFromThis());
}

bool ControlAccessible::IsHidden() const
{
  auto control = Dali::Toolkit::Control::DownCast(Self());

  ControlImpl&       controlImpl     = GetImplementation(control);
  Internal::Control& internalControl = Internal::Control::Get(controlImpl);

  const auto* accessibilityData = internalControl.GetAccessibilityData();
  return DALI_LIKELY(accessibilityData) ? accessibilityData->mAccessibilityProps.isHidden : false;
}

bool ControlAccessible::GrabFocus()
{
  return Toolkit::KeyboardFocusManager::Get().SetCurrentFocusActor(Self());
}

void ControlAccessible::ScrollToSelf()
{
  auto* child  = this;
  auto* parent = dynamic_cast<Toolkit::DevelControl::ControlAccessible*>(child->GetParent());

  while(parent)
  {
    if(parent->IsScrollable())
    {
      parent->ScrollToChild(child->Self());
    }

    parent = dynamic_cast<Toolkit::DevelControl::ControlAccessible*>(parent->GetParent());
  }
}

void ControlAccessible::RegisterPositionPropertyNotification()
{
  RegisterPositionPropertyNotification({});
}

void ControlAccessible::RegisterPositionPropertyNotification(Dali::Actor overlay)
{
  auto  control         = Toolkit::Control::DownCast(Self());
  auto& controlImpl     = GetImplementation(control);
  auto& internalControl = Internal::Control::Get(controlImpl);

  internalControl.GetOrCreateAccessibilityData().RegisterAccessibilityPositionPropertyNotification(overlay);
}

void ControlAccessible::UnregisterPositionPropertyNotification()
{
  auto  control         = Toolkit::Control::DownCast(Self());
  auto& controlImpl     = GetImplementation(control);
  auto& internalControl = Internal::Control::Get(controlImpl);

  internalControl.GetOrCreateAccessibilityData().UnregisterAccessibilityPositionPropertyNotification();
}

void ControlAccessible::RegisterPropertySetSignal()
{
  auto  control         = Dali::Toolkit::Control::DownCast(Self());
  auto& controlImpl     = GetImplementation(control);
  auto& internalControl = Internal::Control::Get(controlImpl);

  auto& accessibilityData = internalControl.GetOrCreateAccessibilityData();
  accessibilityData.RegisterAccessibilityPropertySetSignal();

  mStatesSnapshot = accessibilityData.mAccessibilityProps.states;
}

void ControlAccessible::UnregisterPropertySetSignal()
{
  auto  control         = Dali::Toolkit::Control::DownCast(Self());
  auto& controlImpl     = GetImplementation(control);
  auto& internalControl = Internal::Control::Get(controlImpl);

  internalControl.GetOrCreateAccessibilityData().UnregisterAccessibilityPropertySetSignal();

  mStatesSnapshot = {};
}

bool ControlAccessible::GrabHighlight()
{
  Dali::Actor self                = Self();
  auto        oldHighlightedActor = GetCurrentlyHighlightedActor();

  if(!Dali::Integration::Accessibility::IsUp())
  {
    return false;
  }

  if(self == oldHighlightedActor)
  {
    return true;
  }

  // Clear the old highlight.
  if(oldHighlightedActor)
  {
    auto oldHighlightedObject = Accessible::Get(oldHighlightedActor);
    if(oldHighlightedObject)
    {
      oldHighlightedObject->ClearHighlight();
    }
  }

  auto highlight = GetHighlightActor();
  if(!highlight)
  {
    highlight = CreateHighlightIndicatorActor();
    SetHighlightActor(highlight);
  }

  highlight.SetProperty(Actor::Property::PIVOT, Pivot::TOP_LEFT);
  highlight.SetProperty(Actor::Property::POSITION_Z, 1.0f);
  highlight.SetProperty(Actor::Property::POSITION, Vector2(0.0f, 0.0f));

  // Need to set resize policy again, to update SIZE property which is set by
  // NUIViewAccessible. The highlight could move from NUIViewAccessible to
  // ControlAccessible. In this case, highlight has incorrect size.
  DevelActor::SetResizePolicy(highlight, ResizePolicy::FILL_TO_PARENT, Dimension::ALL_DIMENSIONS);

  // Remember the highlight actor, so that when the default is changed with
  // SetHighlightActor(), the currently displayed highlight can still be cleared.
  mCurrentHighlightActor = highlight;
  ScrollToSelf();
  self.Add(highlight);
  SetCurrentlyHighlightedActor(self);
  EmitHighlighted(true);
  Actor overlay;
  if(!mHighlightOverlay.UpdateOverlay(highlight) && self.IsConnectedToScene())
  {
    if(auto clipper = Internal::FindHighlightClippingAncestor(self))
    {
      overlay = GetHighlightOverlay(clipper);
      overlay.Add(highlight);
    }
  }
  RegisterPositionPropertyNotification(overlay);
  RegisterPropertySetSignal();

  auto control = Dali::Toolkit::Control::DownCast(self);
  if(!DevelControl::AccessibilityHighlightedSignal(control).Empty())
  {
    DevelControl::AccessibilityHighlightedSignal(control).Emit(true);
  }

  return true;
}

bool ControlAccessible::ClearHighlight()
{
  if(!Dali::Integration::Accessibility::IsUp())
  {
    return false;
  }

  if(IsHighlighted())
  {
    Dali::Actor self = Self();
    UnregisterPropertySetSignal();
    UnregisterPositionPropertyNotification();
    if(auto highlight = mCurrentHighlightActor.GetHandle())
    {
      highlight.Unparent();
    }
    mCurrentHighlightActor = {};
    SetCurrentlyHighlightedActor({});
    EmitHighlighted(false);
    auto control = Dali::Toolkit::Control::DownCast(self);
    if(!DevelControl::AccessibilityHighlightedSignal(control).Empty())
    {
      DevelControl::AccessibilityHighlightedSignal(control).Emit(false);
    }
    mHighlightOverlay.HideOverlay();
    return true;
  }
  return false;
}

std::string ControlAccessible::GetActionName(size_t index) const
{
  if(index >= GetActionCount())
  {
    return {};
  }

  Dali::TypeInfo type;
  Self().GetTypeInfo(type);
  DALI_ASSERT_ALWAYS(type && "no TypeInfo object");
  return Dali::Integration::ToStdString(type.GetActionName(index));
}

std::string ControlAccessible::GetLocalizedActionName(size_t index) const
{
  return GetLocaleText(GetActionName(index));
}

std::string ControlAccessible::GetActionDescription(size_t index) const
{
  return {};
}

size_t ControlAccessible::GetActionCount() const
{
  Dali::TypeInfo type;
  Self().GetTypeInfo(type);
  DALI_ASSERT_ALWAYS(type && "no TypeInfo object");
  return type.GetActionCount();
}

std::string ControlAccessible::GetActionKeyBinding(size_t index) const
{
  return {};
}

bool ControlAccessible::DoAction(size_t index)
{
  std::string actionName = GetActionName(index);
  return Self().DoAction(Dali::Integration::ToDaliStringView(actionName), {});
}

bool ControlAccessible::DoAction(const std::string& name)
{
  return Self().DoAction(Dali::Integration::ToDaliStringView(name), {});
}

bool ControlAccessible::DoGesture(const Dali::Devel::Accessibility::GestureInfo& gestureInfo)
{
  auto  control         = Dali::Toolkit::Control::DownCast(Self());
  auto& controlImpl     = GetImplementation(control);
  auto& internalControl = Internal::Control::Get(controlImpl);

  auto* accessibilityData = internalControl.GetAccessibilityData();
  if(DALI_LIKELY(accessibilityData) && !accessibilityData->mAccessibilityDoGestureSignal.Empty())
  {
    auto ret = std::make_pair(gestureInfo, false);
    accessibilityData->mAccessibilityDoGestureSignal.Emit(ret);
    return ret.second;
  }

  return false;
}

std::vector<Dali::Devel::Accessibility::Relation> ControlAccessible::GetRelationSet()
{
  auto control = Dali::Toolkit::Control::DownCast(Self());

  return DevelControl::GetAccessibilityRelations(control);
}

std::string ControlAccessible::GetStringProperty(std::string propertyName) const
{
  return Dali::Toolkit::PropertyBridge::Get().GetStringProperty(Self(), propertyName);
}

bool ControlAccessible::IsScrollable() const
{
  return Self().GetProperty<bool>(Toolkit::DevelControl::Property::ACCESSIBILITY_SCROLLABLE);
}

bool ControlAccessible::ScrollToChild(Actor child)
{
  auto control = Dali::Toolkit::Control::DownCast(Self());
  bool success = false;

  if(!DevelControl::AccessibilityActionSignal(control).Empty())
  {
    success = DevelControl::AccessibilityActionSignal(control).Emit({Dali::Devel::Accessibility::ActionType::SCROLL_TO_CHILD, child});
    DALI_LOG_INFO(gLogFilter, Debug::Verbose, "Performed AccessibilityAction: scrollToChild, success : %d\n", success);
  }

  return success;
}

Dali::Property::Index ControlAccessible::GetNamePropertyIndex()
{
  return Actor::Property::NAME;
}

Dali::Property::Index ControlAccessible::GetDescriptionPropertyIndex()
{
  return Dali::Property::INVALID_INDEX;
}

void ControlAccessible::SetLastPosition(Vector2 position)
{
  mLastPosition = position;
}

Vector2 ControlAccessible::GetLastPosition() const
{
  return mLastPosition;
}

void ControlAccessible::OnStatePropertySet(uint32_t newStates)
{
  int32_t rawRole = Self().GetProperty<int32_t>(Property::ACCESSIBILITY_ROLE);
  if(IsRoleV2(rawRole))
  {
    Accessibility::Role role = static_cast<Accessibility::Role>(rawRole);

    const bool newChecked = HasAccessibilityState(newStates, Accessibility::State::CHECKED);
    if(newChecked != HasAccessibilityState(mStatesSnapshot, Accessibility::State::CHECKED) &&
       (role == Accessibility::Role::CHECK_BOX || role == Accessibility::Role::RADIO_BUTTON || role == Accessibility::Role::TOGGLE_BUTTON))
    {
      EmitStateChanged(Dali::Integration::Accessibility::State::CHECKED, newChecked);
    }

    const bool newSelected = HasAccessibilityState(newStates, Accessibility::State::SELECTED);
    if(newSelected != HasAccessibilityState(mStatesSnapshot, Accessibility::State::SELECTED) &&
       (role == Accessibility::Role::BUTTON || role == Accessibility::Role::LIST_ITEM || role == Accessibility::Role::MENU_ITEM || role == Accessibility::Role::TAB || role == Accessibility::Role::SCROLL_BAR))
    {
      EmitStateChanged(Dali::Integration::Accessibility::State::SELECTED, newSelected);
    }
  }
  else
  {
    DALI_LOG_INFO(gLogFilter, Debug::Verbose, "With V1 role, state change events are emitted manually by the app component.");
  }

  mStatesSnapshot = newStates;
}

bool ControlAccessible::IsModal(Actor actor)
{
  bool isModalPropertySet = actor.GetProperty<bool>(Property::ACCESSIBILITY_IS_MODAL);
  if(isModalPropertySet)
  {
    return true;
  }

  int32_t rawRole = actor.GetProperty<int32_t>(Property::ACCESSIBILITY_ROLE);
  return IsModalRole(rawRole);
}

bool ControlAccessible::IsScene3D(Actor actor)
{
  int32_t rawRole = static_cast<uint32_t>(Accessibility::Role::MAX_COUNT);
  if(actor.GetProperty(Property::ACCESSIBILITY_ROLE).Get(rawRole))
  {
    return IsScene3DRole(rawRole);
  }
  return false;
}

void ControlAccessible::SetCustomHighlightOverlay(Vector2 position, Vector2 size)
{
  mHighlightOverlay.SetCustomHighlight(position, size);
}

void ControlAccessible::ResetCustomHighlightOverlay()
{
  mHighlightOverlay.ResetCustomHighlight();
}
} //namespace DALI_NAMESPACE::Toolkit::DevelControl
