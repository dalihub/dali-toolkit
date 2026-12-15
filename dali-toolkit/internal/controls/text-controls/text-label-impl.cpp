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
#include <dali-toolkit/internal/controls/text-controls/text-label-impl.h>

// EXTERNAL INCLUDES
#include <dali/devel-api/actors/actor-devel.h>
#include <dali/devel-api/actors/actor-enumerations-devel.h>
#include <dali/devel-api/adaptor-framework/image-loading-devel.h>
#include <dali/devel-api/object/property-helper-devel.h>
#include <dali/devel-api/object/property-value-devel.h>
#include <dali/devel-api/object/type-registry-helper.h>
#include <dali/integration-api/adaptor-framework/accessibility/accessibility-bridge.h>
#include <dali/integration-api/adaptor-framework/adaptor.h>
#include <dali/integration-api/adaptor-framework/locale-context.h>
#include <dali/integration-api/debug.h>
#include <dali/integration-api/string-utils.h>
#include <dali/integration-api/texture-integ.h>
#include <dali/public-api/adaptor-framework/window.h>
#include <dali/public-api/common/dali-common.h>
#include <dali/public-api/common/dali-utility.h>
#include <cstring>

// INTERNAL INCLUDES
#include <dali-toolkit/devel-api/controls/control-depth-index-ranges.h>
#include <dali-toolkit/devel-api/text/rendering-backend.h>
#include <dali-toolkit/internal/controls/text-controls/common-text-utils.h>
#include <dali-toolkit/internal/render-effects/mask-effect-impl.h>
#include <dali-toolkit/internal/styling/default-theme.h>
#include <dali-toolkit/internal/styling/style-manager-impl.h>
#include <dali-toolkit/internal/text/property-string-parser.h>
#include <dali-toolkit/internal/text/rendering/text-backend.h>
#include <dali-toolkit/internal/text/text-definitions.h>
#include <dali-toolkit/internal/text/text-effects-style.h>
#include <dali-toolkit/internal/text/text-font-style.h>
#include <dali-toolkit/internal/text/text-view.h>
#include <dali-toolkit/public-api/text/text-enumerations.h>

#include <dali-toolkit/devel-api/controls/control-devel.h>
#include <dali-toolkit/devel-api/visual-factory/visual-base.h>
#include <dali-toolkit/devel-api/visual-factory/visual-factory.h>
#include <dali-toolkit/internal/text/text-enumerations-impl.h>
#include <dali-toolkit/public-api/align-enumerations.h>
#include <dali-toolkit/public-api/render-effects/mask-effect.h>
#include <dali-toolkit/public-api/visuals/color-visual-properties.h>
#include <dali-toolkit/public-api/visuals/text-visual-properties.h>
#include <dali-toolkit/public-api/visuals/visual-properties.h>

// DEVEL INCLUDES
#include <dali-toolkit/devel-api/controls/text-controls/text-label-devel.h>

using namespace Dali::Toolkit::Text;
using Dali::Integration::ToDaliString;
using Dali::Integration::ToDaliStringView;
using Dali::Integration::ToPropertyValue;
using Dali::Integration::ToStdString;

namespace DALI_NAMESPACE
{
namespace Toolkit
{
namespace Internal
{
namespace
{
static constexpr uint32_t NUMBER_OF_RENDER_MODE = 3;

const unsigned int DEFAULT_RENDERING_BACKEND = Dali::Toolkit::DevelText::DEFAULT_RENDERING_BACKEND;

/**
 * @brief How the text visual should be aligned vertically inside the control.
 *
 * 0.0f aligns the text to the top, 0.5f aligns the text to the center, 1.0f aligns the text to the bottom.
 * The alignment depends on the alignment value of the text label (Use Text::VerticalAlignment enumerations).
 */
const float VERTICAL_ALIGNMENT_TABLE[Text::VerticalAlignment::BOTTOM + 1] =
  {
    0.0f, // VerticalAlignment::TOP
    0.5f, // VerticalAlignment::CENTER
    1.0f  // VerticalAlignment::BOTTOM
};

const char* TEXT_FIT_ENABLE_KEY("enable");
const char* TEXT_FIT_MIN_SIZE_KEY("minSize");
const char* TEXT_FIT_MAX_SIZE_KEY("maxSize");
const char* TEXT_FIT_STEP_SIZE_KEY("stepSize");
const char* TEXT_FIT_FONT_SIZE_KEY("fontSize");
const char* TEXT_FIT_FONT_SIZE_TYPE_KEY("fontSizeType");

#if defined(DEBUG_ENABLED)
Debug::Filter* gLogFilter = Debug::Filter::New(Debug::NoLogging, true, "LOG_TEXT_CONTROLS");
#endif

const Scripting::StringEnum AUTO_SCROLL_STOP_MODE_TABLE[] =
  {
    {"IMMEDIATE", Toolkit::TextLabel::AutoScrollStopMode::IMMEDIATE},
    {"FINISH_LOOP", Toolkit::TextLabel::AutoScrollStopMode::FINISH_LOOP},
};
const unsigned int AUTO_SCROLL_STOP_MODE_TABLE_COUNT = sizeof(AUTO_SCROLL_STOP_MODE_TABLE) / sizeof(AUTO_SCROLL_STOP_MODE_TABLE[0]);

// Type registration
BaseHandle Create()
{
  return Toolkit::TextLabel::New();
}

// clang-format off
// Setup properties, signals and actions using the type-registry.
DALI_TYPE_REGISTRATION_BEGIN(Toolkit::TextLabel, Toolkit::Control, Create);

DALI_PROPERTY_REGISTRATION(Toolkit,                 TextLabel, "text",                         STRING,  TEXT                           )
DALI_PROPERTY_REGISTRATION(Toolkit,                 TextLabel, "fontFamily",                   STRING,  FONT_FAMILY                    )
DALI_PROPERTY_REGISTRATION(Toolkit,                 TextLabel, "fontStyle",                    MAP,     FONT_STYLE                     )
DALI_PROPERTY_REGISTRATION(Toolkit,                 TextLabel, "pointSize",                    FLOAT,   POINT_SIZE                     )
DALI_PROPERTY_REGISTRATION(Toolkit,                 TextLabel, "multiLine",                    BOOLEAN, MULTI_LINE                     )
DALI_PROPERTY_REGISTRATION(Toolkit,                 TextLabel, "horizontalAlignment",          STRING,  HORIZONTAL_ALIGNMENT           )
DALI_PROPERTY_REGISTRATION(Toolkit,                 TextLabel, "verticalAlignment",            STRING,  VERTICAL_ALIGNMENT             )
DALI_PROPERTY_REGISTRATION(Toolkit,                 TextLabel, "enableMarkup",                 BOOLEAN, ENABLE_MARKUP                  )
DALI_PROPERTY_REGISTRATION(Toolkit,                 TextLabel, "enableAutoScroll",             BOOLEAN, ENABLE_AUTO_SCROLL             )
DALI_PROPERTY_REGISTRATION(Toolkit,                 TextLabel, "autoScrollSpeed",              INTEGER, AUTO_SCROLL_SPEED              )
DALI_PROPERTY_REGISTRATION(Toolkit,                 TextLabel, "autoScrollLoopCount",          INTEGER, AUTO_SCROLL_LOOP_COUNT         )
DALI_PROPERTY_REGISTRATION(Toolkit,                 TextLabel, "autoScrollGap",                FLOAT,   AUTO_SCROLL_GAP                )
DALI_PROPERTY_REGISTRATION(Toolkit,                 TextLabel, "lineSpacing",                  FLOAT,   LINE_SPACING                   )
DALI_PROPERTY_REGISTRATION(Toolkit,                 TextLabel, "underline",                    MAP,     UNDERLINE                      )
DALI_PROPERTY_REGISTRATION(Toolkit,                 TextLabel, "shadow",                       MAP,     SHADOW                         )
DALI_PROPERTY_REGISTRATION(Toolkit,                 TextLabel, "emboss",                       MAP,     EMBOSS                         )
DALI_PROPERTY_REGISTRATION(Toolkit,                 TextLabel, "outline",                      MAP,     OUTLINE                        )
DALI_PROPERTY_REGISTRATION(Toolkit,                 TextLabel, "pixelSize",                    FLOAT,   PIXEL_SIZE                     )
DALI_PROPERTY_REGISTRATION(Toolkit,                 TextLabel, "ellipsis",                     BOOLEAN, ELLIPSIS                       )
DALI_PROPERTY_REGISTRATION(Toolkit,                 TextLabel, "autoScrollLoopDelay",          FLOAT,   AUTO_SCROLL_LOOP_DELAY         )
DALI_PROPERTY_REGISTRATION(Toolkit,                 TextLabel, "autoScrollStopMode",           STRING,  AUTO_SCROLL_STOP_MODE          )
DALI_PROPERTY_REGISTRATION_READ_ONLY(Toolkit,       TextLabel, "lineCount",                    INTEGER, LINE_COUNT                     )
DALI_PROPERTY_REGISTRATION(Toolkit,                 TextLabel, "lineWrapMode",                 INTEGER, LINE_WRAP_MODE                 )
DALI_DEVEL_PROPERTY_REGISTRATION_READ_ONLY(Toolkit, TextLabel, "textDirection",                INTEGER, TEXT_DIRECTION                 )
DALI_DEVEL_PROPERTY_REGISTRATION(Toolkit,           TextLabel, "verticalLineAlignment",        INTEGER, VERTICAL_LINE_ALIGNMENT        )
DALI_DEVEL_PROPERTY_REGISTRATION(Toolkit,           TextLabel, "textBackground",               MAP,     BACKGROUND                     )
DALI_DEVEL_PROPERTY_REGISTRATION(Toolkit,           TextLabel, "ignoreSpacesAfterText",        BOOLEAN, IGNORE_SPACES_AFTER_TEXT       )
DALI_DEVEL_PROPERTY_REGISTRATION(Toolkit,           TextLabel, "matchSystemLanguageDirection", BOOLEAN, MATCH_SYSTEM_LANGUAGE_DIRECTION)
DALI_DEVEL_PROPERTY_REGISTRATION(Toolkit,           TextLabel, "textFit",                      MAP,     TEXT_FIT                       )
DALI_DEVEL_PROPERTY_REGISTRATION(Toolkit,           TextLabel, "minLineSize",                  FLOAT,   MIN_LINE_SIZE                  )
DALI_DEVEL_PROPERTY_REGISTRATION(Toolkit,           TextLabel, "renderingBackend",             INTEGER, RENDERING_BACKEND              )
DALI_DEVEL_PROPERTY_REGISTRATION(Toolkit,           TextLabel, "fontSizeScale",                FLOAT,   FONT_SIZE_SCALE                )
DALI_DEVEL_PROPERTY_REGISTRATION(Toolkit,           TextLabel, "enableFontSizeScale",          BOOLEAN, ENABLE_FONT_SIZE_SCALE         )
DALI_DEVEL_PROPERTY_REGISTRATION(Toolkit,           TextLabel, "ellipsisPosition",             INTEGER, ELLIPSIS_POSITION              )
DALI_DEVEL_PROPERTY_REGISTRATION(Toolkit,           TextLabel, "strikethrough",                MAP,     STRIKETHROUGH                  )
DALI_DEVEL_PROPERTY_REGISTRATION(Toolkit,           TextLabel, "characterSpacing",             FLOAT,   CHARACTER_SPACING              )
DALI_DEVEL_PROPERTY_REGISTRATION(Toolkit,           TextLabel, "relativeLineSize",             FLOAT,   RELATIVE_LINE_SIZE             )
DALI_DEVEL_PROPERTY_REGISTRATION(Toolkit,           TextLabel, "anchorColor",                  VECTOR4, ANCHOR_COLOR                   )
DALI_DEVEL_PROPERTY_REGISTRATION(Toolkit,           TextLabel, "anchorClickedColor",           VECTOR4, ANCHOR_CLICKED_COLOR           )
DALI_DEVEL_PROPERTY_REGISTRATION(Toolkit,           TextLabel, "removeFrontInset",             BOOLEAN, REMOVE_FRONT_INSET             )
DALI_DEVEL_PROPERTY_REGISTRATION(Toolkit,           TextLabel, "removeBackInset",              BOOLEAN, REMOVE_BACK_INSET              )
DALI_DEVEL_PROPERTY_REGISTRATION(Toolkit,           TextLabel, "cutout",                       BOOLEAN, CUTOUT                         )
DALI_DEVEL_PROPERTY_REGISTRATION(Toolkit,           TextLabel, "renderMode",                   INTEGER, RENDER_MODE                    )
DALI_DEVEL_PROPERTY_REGISTRATION_READ_ONLY(Toolkit, TextLabel, "manualRendered",               BOOLEAN, MANUAL_RENDERED                )
DALI_DEVEL_PROPERTY_REGISTRATION_READ_ONLY(Toolkit, TextLabel, "asyncLineCount",               INTEGER, ASYNC_LINE_COUNT               )
DALI_DEVEL_PROPERTY_REGISTRATION(Toolkit,           TextLabel, "ellipsisMode",                 INTEGER, ELLIPSIS_MODE                  )
DALI_DEVEL_PROPERTY_REGISTRATION_READ_ONLY(Toolkit, TextLabel, "isScrolling",                  BOOLEAN, IS_SCROLLING                   )
DALI_DEVEL_PROPERTY_REGISTRATION(Toolkit,           TextLabel, "fontVariations",               MAP,     FONT_VARIATIONS                )
DALI_DEVEL_PROPERTY_REGISTRATION(Toolkit,           TextLabel, "renderScale",                  FLOAT,   RENDER_SCALE                   )
DALI_DEVEL_PROPERTY_REGISTRATION_READ_ONLY(Toolkit, TextLabel, "needRequestAsyncRender",       BOOLEAN, NEED_REQUEST_ASYNC_RENDER      )
DALI_DEVEL_PROPERTY_REGISTRATION(Toolkit,           TextLabel, "layoutDirectionPolicy",        INTEGER, LAYOUT_DIRECTION_POLICY        )
DALI_DEVEL_PROPERTY_REGISTRATION(Toolkit,           TextLabel, "autoScrollDirection",          INTEGER, AUTO_SCROLL_DIRECTION          )
DALI_DEVEL_PROPERTY_REGISTRATION(Toolkit,           TextLabel, "textLanguage",                 STRING,  TEXT_LANGUAGE                  )

DALI_ANIMATABLE_PROPERTY_REGISTRATION_WITH_DEFAULT(Toolkit, TextLabel, "textColor",       Color::BLACK,     TEXT_COLOR       )
DALI_ANIMATABLE_PROPERTY_COMPONENT_REGISTRATION(Toolkit,    TextLabel, "textColorRed",    TEXT_COLOR_RED,   TEXT_COLOR,     0)
DALI_ANIMATABLE_PROPERTY_COMPONENT_REGISTRATION(Toolkit,    TextLabel, "textColorGreen",  TEXT_COLOR_GREEN, TEXT_COLOR,     1)
DALI_ANIMATABLE_PROPERTY_COMPONENT_REGISTRATION(Toolkit,    TextLabel, "textColorBlue",   TEXT_COLOR_BLUE,  TEXT_COLOR,     2)
DALI_ANIMATABLE_PROPERTY_COMPONENT_REGISTRATION(Toolkit,    TextLabel, "textColorAlpha",  TEXT_COLOR_ALPHA, TEXT_COLOR,     3)
DALI_ANIMATABLE_PROPERTY_REGISTRATION(Toolkit,              TextLabel, "pixelSnapFactor", FLOAT,            PIXEL_SNAP_FACTOR)

DALI_SIGNAL_REGISTRATION(Toolkit, TextLabel, "anchorClicked",               SIGNAL_ANCHOR_CLICKED                 )
DALI_SIGNAL_REGISTRATION(Toolkit, TextLabel, "textFitChanged",              SIGNAL_TEXT_FIT_CHANGED               )
DALI_SIGNAL_REGISTRATION(Toolkit, TextLabel, "asyncTextRendered",           SIGNAL_ASYNC_TEXT_RENDERED            )
DALI_SIGNAL_REGISTRATION(Toolkit, TextLabel, "asyncNaturalSizeComputed",    SIGNAL_ASYNC_NATURAL_SIZE_COMPUTED    )
DALI_SIGNAL_REGISTRATION(Toolkit, TextLabel, "asyncHeightForWidthComputed", SIGNAL_ASYNC_HEIGHT_FOR_WIDTH_COMPUTED)

DALI_TYPE_REGISTRATION_END()
// clang-format on

/// Parses the property map for the TEXT_FIT property
void ParseTextFitProperty(Text::ControllerPtr& controller, const Property::Map* propertiesMap)
{
  if(propertiesMap && !propertiesMap->Empty())
  {
    bool                     enabled      = false;
    float                    minSize      = 0.f;
    float                    maxSize      = 0.f;
    float                    stepSize     = 0.f;
    bool                     isMinSizeSet = false, isMaxSizeSet = false, isStepSizeSet = false;
    Controller::FontSizeType type = Controller::FontSizeType::POINT_SIZE;

    const unsigned int numberOfItems = propertiesMap->Count();

    // Parses and applies
    for(unsigned int index = 0u; index < numberOfItems; ++index)
    {
      const KeyValuePair& valueGet = propertiesMap->GetKeyValue(index);

      if((Controller::TextFitInfo::Property::TEXT_FIT_ENABLE == valueGet.first.indexKey) || (strcmp(TEXT_FIT_ENABLE_KEY, valueGet.first.stringKey.CStr()) == 0))
      {
        /// Enable key.
        enabled = valueGet.second.Get<bool>();
      }
      else if((Controller::TextFitInfo::Property::TEXT_FIT_MIN_SIZE == valueGet.first.indexKey) || (strcmp(TEXT_FIT_MIN_SIZE_KEY, valueGet.first.stringKey.CStr()) == 0))
      {
        /// min size.
        minSize      = valueGet.second.Get<float>();
        isMinSizeSet = true;
      }
      else if((Controller::TextFitInfo::Property::TEXT_FIT_MAX_SIZE == valueGet.first.indexKey) || (strcmp(TEXT_FIT_MAX_SIZE_KEY, valueGet.first.stringKey.CStr()) == 0))
      {
        /// max size.
        maxSize      = valueGet.second.Get<float>();
        isMaxSizeSet = true;
      }
      else if((Controller::TextFitInfo::Property::TEXT_FIT_STEP_SIZE == valueGet.first.indexKey) || (strcmp(TEXT_FIT_STEP_SIZE_KEY, valueGet.first.stringKey.CStr()) == 0))
      {
        /// step size.
        stepSize      = valueGet.second.Get<float>();
        isStepSizeSet = true;
      }
      else if((Controller::TextFitInfo::Property::TEXT_FIT_FONT_SIZE_TYPE == valueGet.first.indexKey) || (strcmp(TEXT_FIT_FONT_SIZE_TYPE_KEY, valueGet.first.stringKey.CStr()) == 0))
      {
        if("pixelSize" == ToStdString(valueGet.second))
        {
          type = Controller::FontSizeType::PIXEL_SIZE;
        }
      }
    }

    controller->SetTextFitEnabled(enabled);
    // The TextFit operation is performed based on the MinLineSize set in the TextLabel at the moment when the TextFit property is set.
    // So, if you change the TextLabel's MinLineSize after setting the TextFit property, it does not affect the operation of TextFit.
    // This may require a new LineSize item in TextFit.
    controller->SetTextFitLineSize(controller->GetDefaultLineSize());
    if(isMinSizeSet)
    {
      controller->SetTextFitMinSize(minSize, type);
    }
    if(isMaxSizeSet)
    {
      controller->SetTextFitMaxSize(maxSize, type);
    }
    if(isStepSizeSet)
    {
      controller->SetTextFitStepSize(stepSize, type);
    }
  }
}

/**
 * @brief Discard the given visual into VisualFactory. The visual will be destroyed at next idle time.
 *
 * @param[in,out] visual Visual to be discarded. It will be reset to an empty handle.
 */
void DiscardTextLabelVisual(Dali::Toolkit::Visual::Base& visual)
{
  if(DALI_LIKELY(Dali::Adaptor::IsAvailable() && visual))
  {
    Dali::Toolkit::VisualFactory::Get().DiscardVisual(visual);
  }
  visual.Reset();
}

} // namespace

Toolkit::TextLabel TextLabel::New(ControlBehaviour additionalBehaviour)
{
  // Create the implementation, temporarily owned by this handle on stack
  IntrusivePtr<TextLabel> impl = new TextLabel(additionalBehaviour);

  // Pass ownership to CustomActor handle
  Toolkit::TextLabel handle(*impl);

  // Second-phase init of the implementation
  // This can only be done after the CustomActor connection has been made...
  impl->Initialize();

  return handle;
}

void TextLabel::SetProperty(BaseObject* object, Property::Index index, const Property::Value& value)
{
  Toolkit::TextLabel label = Toolkit::TextLabel::DownCast(Dali::BaseHandle(object));

  if(label)
  {
    TextLabel& impl(GetImpl(label));
    DALI_ASSERT_ALWAYS(impl.mController && "No text contoller");

    switch(index)
    {
      case Toolkit::DevelTextLabel::Property::RENDERING_BACKEND:
      {
        int backend = value.Get<int>();

#ifndef ENABLE_VECTOR_BASED_TEXT_RENDERING
        if(DevelText::RENDERING_VECTOR_BASED == backend)
        {
          backend = TextAbstraction::BITMAP_GLYPH; // Fallback to bitmap-based rendering
        }
#endif
        if(impl.mRenderingBackend != backend)
        {
          impl.mRenderingBackend = backend;
          impl.mTextUpdateNeeded = true;

          // When using the vector-based rendering, the size of the GLyphs are different
          TextAbstraction::GlyphType glyphType = (DevelText::RENDERING_VECTOR_BASED == impl.mRenderingBackend) ? TextAbstraction::VECTOR_GLYPH : TextAbstraction::BITMAP_GLYPH;
          impl.mController->SetGlyphType(glyphType);
        }
        break;
      }
      case Toolkit::DevelTextLabel::Property::TEXT_LANGUAGE:
      {
        if(value.GetType() == Property::STRING)
        {
          const auto previous = impl.mController->GetTextLanguage();
          if(impl.mController->SetTextLanguage(ToStdString(value)) && previous != impl.mController->GetTextLanguage())
          {
            impl.mTextUpdateNeeded = true;
          }
        }
        break;
      }
      case Toolkit::TextLabel::Property::TEXT:
      {
        impl.UpdateText(ToStdString(value));
        break;
      }
      case Toolkit::TextLabel::Property::FONT_FAMILY:
      {
        const std::string fontFamily = ToStdString(value);

        DALI_LOG_INFO(gLogFilter, Debug::Verbose, "TextLabel::SetProperty Property::FONT_FAMILY newFont(%s)\n", fontFamily.c_str());
        impl.mController->SetDefaultFontFamily(fontFamily);
        impl.mIsAsyncRenderNeeded = true;
        break;
      }
      case Toolkit::TextLabel::Property::FONT_STYLE:
      {
        SetFontStyleProperty(impl.mController, value, Text::FontStyle::DEFAULT);
        impl.mIsAsyncRenderNeeded = true;
        break;
      }
      case Toolkit::TextLabel::Property::POINT_SIZE:
      {
        const float pointSize = value.Get<float>();

        if(!Equals(impl.mController->GetDefaultFontSize(Text::Controller::POINT_SIZE), pointSize))
        {
          impl.mController->SetDefaultFontSize(pointSize, Text::Controller::POINT_SIZE);
          impl.mIsAsyncRenderNeeded = true;
        }
        break;
      }
      case Toolkit::TextLabel::Property::MULTI_LINE:
      {
        impl.mController->SetMultiLineEnabled(value.Get<bool>());
        impl.mIsAsyncRenderNeeded = true;
        impl.UpdateAutoScrollState();
        break;
      }
      case Toolkit::TextLabel::Property::HORIZONTAL_ALIGNMENT:
      {
        Text::HorizontalAlignment::Type alignment(static_cast<Text::HorizontalAlignment::Type>(-1)); // Set to invalid value to ensure a valid mode does get set
        if(Text::GetHorizontalAlignmentEnumeration(value, alignment))
        {
          impl.mController->SetHorizontalAlignment(alignment);
          impl.mIsAsyncRenderNeeded = true;
        }
        break;
      }
      case Toolkit::TextLabel::Property::VERTICAL_ALIGNMENT:
      {
        Toolkit::Text::VerticalAlignment::Type alignment(static_cast<Text::VerticalAlignment::Type>(-1)); // Set to invalid value to ensure a valid mode does get set
        if(Text::GetVerticalAlignmentEnumeration(value, alignment))
        {
          impl.mController->SetVerticalAlignment(alignment);
          impl.mIsAsyncRenderNeeded = true;
        }
        break;
      }
      case Toolkit::TextLabel::Property::ENABLE_MARKUP:
      {
        const bool enableMarkup = value.Get<bool>();
        impl.mController->SetMarkupProcessorEnabled(enableMarkup);

        if(impl.mController->HasAnchors())
        {
          impl.mIsHasAnchors = true;
          impl.Self().InterceptTouchEventSignal().Connect(&impl, &TextLabel::OnInterceptTouched);
        }
        else
        {
          impl.mIsHasAnchors = false;
          impl.Self().InterceptTouchEventSignal().Disconnect(&impl, &TextLabel::OnInterceptTouched);
        }
        break;
      }
      case Toolkit::TextLabel::Property::ENABLE_AUTO_SCROLL:
      {
        if(impl.mController->IsTextElideEnabled() && impl.mController->GetEllipsisMode() == DevelText::Ellipsize::AUTO_SCROLL)
        {
          DALI_LOG_DEBUG_INFO("Tried to autoscroll while in ellipsize auto scroll mode, request ignored.\n");
        }
        else
        {
          const bool enableAutoScroll = value.Get<bool>();
          impl.mLastAutoScrollEnabled = enableAutoScroll;
          // If request to auto scroll is the same as current state then do nothing.
          if(enableAutoScroll != impl.mController->IsAutoScrollEnabled())
          {
            // If request is disable (false) and auto scrolling is enabled then need to stop it
            if(enableAutoScroll == false)
            {
              if(impl.mTextScroller)
              {
                impl.mTextScroller->StopScrolling();
              }
            }
            // If request is enable (true) then start autoscroll as not already running
            else
            {
              impl.mController->SetAutoScrollEnabled(enableAutoScroll, true, impl.GetTextScroller()->GetDirection());
            }
            impl.mIsAsyncRenderNeeded = true;
          }
        }
        break;
      }
      case Toolkit::TextLabel::Property::AUTO_SCROLL_STOP_MODE:
      {
        Text::TextScrollerPtr                        textScroller = impl.GetTextScroller();
        Toolkit::TextLabel::AutoScrollStopMode::Type stopMode     = textScroller->GetStopMode();
        if(Scripting::GetEnumerationProperty<Toolkit::TextLabel::AutoScrollStopMode::Type>(value,
                                                                                           AUTO_SCROLL_STOP_MODE_TABLE,
                                                                                           AUTO_SCROLL_STOP_MODE_TABLE_COUNT,
                                                                                           stopMode))
        {
          textScroller->SetStopMode(stopMode);
        }
        break;
      }
      case Toolkit::TextLabel::Property::AUTO_SCROLL_SPEED:
      {
        impl.GetTextScroller()->SetSpeed(value.Get<int>());
        break;
      }
      case Toolkit::TextLabel::Property::AUTO_SCROLL_LOOP_COUNT:
      {
        impl.GetTextScroller()->SetLoopCount(value.Get<int>());
        break;
      }
      case Toolkit::TextLabel::Property::AUTO_SCROLL_LOOP_DELAY:
      {
        impl.GetTextScroller()->SetLoopDelay(value.Get<float>());
        break;
      }
      case Toolkit::TextLabel::Property::AUTO_SCROLL_GAP:
      {
        impl.GetTextScroller()->SetGap(value.Get<float>());
        break;
      }
      case Toolkit::DevelTextLabel::Property::AUTO_SCROLL_DIRECTION:
      {
        DevelText::AutoScroll::Direction direction = static_cast<DevelText::AutoScroll::Direction>(value.Get<int>());
        impl.GetTextScroller()->SetDirection(direction);
        impl.UpdateAutoScrollState();
        impl.mTextUpdateNeeded = true;
        break;
      }
      case Toolkit::TextLabel::Property::LINE_SPACING:
      {
        const float lineSpacing = value.Get<float>();
        impl.mTextUpdateNeeded  = impl.mController->SetDefaultLineSpacing(lineSpacing) || impl.mTextUpdateNeeded;
        break;
      }
      case Toolkit::TextLabel::Property::UNDERLINE:
      {
        impl.mTextUpdateNeeded = SetUnderlineProperties(impl.mController, value, Text::EffectStyle::DEFAULT) || impl.mTextUpdateNeeded;
        break;
      }
      case Toolkit::TextLabel::Property::SHADOW:
      {
        impl.mTextUpdateNeeded = SetShadowProperties(impl.mController, value, Text::EffectStyle::DEFAULT) || impl.mTextUpdateNeeded;
        break;
      }
      case Toolkit::TextLabel::Property::EMBOSS:
      {
        impl.mTextUpdateNeeded = SetEmbossProperties(impl.mController, value, Text::EffectStyle::DEFAULT) || impl.mTextUpdateNeeded;
        break;
      }
      case Toolkit::TextLabel::Property::OUTLINE:
      {
        impl.mTextUpdateNeeded = SetOutlineProperties(impl.mController, value, Text::EffectStyle::DEFAULT) || impl.mTextUpdateNeeded;
        break;
      }
      case Toolkit::TextLabel::Property::PIXEL_SIZE:
      {
        const float pixelSize = value.Get<float>();
        DALI_LOG_INFO(gLogFilter, Debug::General, "TextLabel %p PIXEL_SIZE %f\n", impl.mController.Get(), pixelSize);

        if(!Equals(impl.mController->GetDefaultFontSize(Text::Controller::PIXEL_SIZE), pixelSize))
        {
          impl.mController->SetDefaultFontSize(pixelSize, Text::Controller::PIXEL_SIZE);
          impl.mIsAsyncRenderNeeded = true;
        }
        break;
      }
      case Toolkit::TextLabel::Property::ELLIPSIS:
      {
        const bool ellipsis = value.Get<bool>();
        DALI_LOG_INFO(gLogFilter, Debug::General, "TextLabel %p ELLIPSIS %d\n", impl.mController.Get(), ellipsis);

        impl.mController->SetTextElideEnabled(ellipsis);
        impl.mIsAsyncRenderNeeded = true;
        impl.RequestTextRelayout();
        break;
      }
      case Toolkit::TextLabel::Property::LINE_WRAP_MODE:
      {
        Text::LineWrap::Mode lineWrapMode(static_cast<Text::LineWrap::Mode>(-1)); // Set to invalid value to ensure a valid mode does get set
        if(GetLineWrapModeEnumeration(value, lineWrapMode))
        {
          DALI_LOG_INFO(gLogFilter, Debug::General, "TextLabel %p LineWrap::MODE %d\n", impl.mController.Get(), lineWrapMode);
          impl.mController->SetLineWrapMode(lineWrapMode);
          impl.mIsAsyncRenderNeeded = true;
        }
        break;
      }
      case Toolkit::DevelTextLabel::Property::VERTICAL_LINE_ALIGNMENT:
      {
        if(impl.mController->GetTextModel())
        {
          DevelText::VerticalLineAlignment::Type alignment = static_cast<DevelText::VerticalLineAlignment::Type>(value.Get<int>());

          impl.mController->SetVerticalLineAlignment(alignment);

          // Property doesn't affect the layout, only Visual must be updated
          TextVisual::EnableRendererUpdate(impl.mVisual);

          // No need to trigger full re-layout. Instead call UpdateRenderer() directly
          TextVisual::UpdateRenderer(impl.mVisual);
          impl.mIsAsyncRenderNeeded = true;
        }
        break;
      }
      case Toolkit::DevelTextLabel::Property::BACKGROUND:
      {
        impl.mTextUpdateNeeded = SetBackgroundProperties(impl.mController, value, Text::EffectStyle::DEFAULT) || impl.mTextUpdateNeeded;
        break;
      }
      case Toolkit::DevelTextLabel::Property::IGNORE_SPACES_AFTER_TEXT:
      {
        impl.mController->SetIgnoreSpacesAfterText(value.Get<bool>());
        impl.mIsAsyncRenderNeeded = true;
        break;
      }
      case Toolkit::DevelTextLabel::Property::MATCH_SYSTEM_LANGUAGE_DIRECTION:
      {
        impl.mController->SetMatchLayoutDirection(value.Get<bool>() ? DevelText::MatchLayoutDirection::LOCALE : DevelText::MatchLayoutDirection::CONTENTS);
        impl.mIsAsyncRenderNeeded = true;
        break;
      }
      case Toolkit::DevelTextLabel::Property::TEXT_FIT:
      {
        // If TextFitArray is enabled, this should be disabled.
        if(impl.mController->IsTextFitArrayEnabled())
        {
          impl.mController->SetDefaultLineSize(impl.mController->GetCurrentLineSize());
          impl.mController->SetTextFitArrayEnabled(false);
        }

        ParseTextFitProperty(impl.mController, value.GetMap());
        impl.mController->SetTextFitChanged(true);
        impl.mIsAsyncRenderNeeded = true;
        break;
      }
      case Toolkit::DevelTextLabel::Property::MIN_LINE_SIZE:
      {
        const float lineSize = value.Get<float>();
        // If TextFitArray is enabled, do not update the default line size.
        if(!impl.mController->IsTextFitArrayEnabled())
        {
          impl.mTextUpdateNeeded = impl.mController->SetDefaultLineSize(lineSize) || impl.mTextUpdateNeeded;
        }
        impl.mController->SetCurrentLineSize(lineSize);
        impl.mIsAsyncRenderNeeded = true;
        break;
      }
      case Toolkit::DevelTextLabel::Property::FONT_SIZE_SCALE:
      {
        const float scale = value.Get<float>();
        DALI_LOG_INFO(gLogFilter, Debug::General, "TextLabel %p FONT_SIZE_SCALE %f\n", impl.mController.Get(), scale);

        if(!Equals(impl.mController->GetFontSizeScale(), scale))
        {
          impl.mController->SetFontSizeScale(scale);
          impl.mTextUpdateNeeded = true;
        }
        break;
      }
      case Toolkit::DevelTextLabel::Property::ENABLE_FONT_SIZE_SCALE:
      {
        const bool enableFontSizeScale = value.Get<bool>();
        if(!Equals(impl.mController->IsFontSizeScaleEnabled(), enableFontSizeScale))
        {
          impl.mController->SetFontSizeScaleEnabled(enableFontSizeScale);
          impl.mTextUpdateNeeded = true;
        }
        break;
      }
      case Toolkit::DevelTextLabel::Property::ELLIPSIS_POSITION:
      {
        DevelText::EllipsisPosition::Type ellipsisPositionType(static_cast<DevelText::EllipsisPosition::Type>(-1)); // Set to invalid value to ensure a valid mode does get set
        if(GetEllipsisPositionTypeEnumeration(value, ellipsisPositionType))
        {
          DALI_LOG_INFO(gLogFilter, Debug::General, "TextLabel %p EllipsisPosition::Type %d\n", impl.mController.Get(), ellipsisPositionType);
          impl.mController->SetEllipsisPosition(ellipsisPositionType);
          impl.mIsAsyncRenderNeeded = true;
          impl.RequestTextRelayout();
        }
        break;
      }
      case Toolkit::DevelTextLabel::Property::STRIKETHROUGH:
      {
        impl.mTextUpdateNeeded = SetStrikethroughProperties(impl.mController, value, Text::EffectStyle::DEFAULT) || impl.mTextUpdateNeeded;
        break;
      }
      case Toolkit::DevelTextLabel::Property::CHARACTER_SPACING:
      {
        const float characterSpacing = value.Get<float>();
        impl.mController->SetCharacterSpacing(characterSpacing);
        impl.mIsAsyncRenderNeeded = true;
        break;
      }
      case Toolkit::DevelTextLabel::Property::RELATIVE_LINE_SIZE:
      {
        const float relativeLineSize = value.Get<float>();
        DALI_LOG_INFO(gLogFilter, Debug::Verbose, "TextLabel %p RELATIVE_LINE_SIZE %f\n", impl.mController.Get(), relativeLineSize);

        impl.mController->SetRelativeLineSize(relativeLineSize);
        impl.mIsAsyncRenderNeeded = true;
        break;
      }
      case Toolkit::DevelTextLabel::Property::ANCHOR_COLOR:
      {
        const Vector4& anchorColor = value.Get<Vector4>();
        if(impl.mController->GetAnchorColor() != anchorColor)
        {
          impl.mController->SetAnchorColor(anchorColor);
          impl.mTextUpdateNeeded = true;
        }
        break;
      }
      case Toolkit::DevelTextLabel::Property::ANCHOR_CLICKED_COLOR:
      {
        const Vector4& anchorClickedColor = value.Get<Vector4>();
        if(impl.mController->GetAnchorClickedColor() != anchorClickedColor)
        {
          impl.mController->SetAnchorClickedColor(anchorClickedColor);
          impl.mTextUpdateNeeded = true;
        }
        break;
      }
      case Toolkit::DevelTextLabel::Property::REMOVE_FRONT_INSET:
      {
        const bool remove = value.Get<bool>();
        impl.mController->SetRemoveFrontInset(remove);
        impl.mIsAsyncRenderNeeded = true;
        break;
      }
      case Toolkit::DevelTextLabel::Property::REMOVE_BACK_INSET:
      {
        const bool remove = value.Get<bool>();
        impl.mController->SetRemoveBackInset(remove);
        impl.mIsAsyncRenderNeeded = true;
        break;
      }
      case Toolkit::DevelTextLabel::Property::CUTOUT:
      {
        const bool cutout = value.Get<bool>();

        impl.mController->SetTextCutout(cutout);
        impl.mIsAsyncRenderNeeded = true;
        break;
      }
      case Toolkit::DevelTextLabel::Property::RENDER_MODE:
      {
        DevelTextLabel::Render::Mode renderMode = static_cast<DevelTextLabel::Render::Mode>(value.Get<int>());
        if(renderMode < 0 || renderMode >= NUMBER_OF_RENDER_MODE)
        {
          renderMode = DevelTextLabel::Render::SYNC;
        }

        if(impl.mController->GetRenderMode() != renderMode)
        {
          impl.mController->SetRenderMode(renderMode);
          if(renderMode == DevelTextLabel::Render::ASYNC_AUTO)
          {
            impl.RequestTextRelayout();
          }
        }
        break;
      }
      case Toolkit::DevelTextLabel::Property::ELLIPSIS_MODE:
      {
        DevelText::Ellipsize::Mode ellipsisMode = static_cast<DevelText::Ellipsize::Mode>(value.Get<int>());
        if(impl.mController->GetEllipsisMode() != ellipsisMode)
        {
          impl.mController->SetEllipsisMode(ellipsisMode);
          Text::TextScrollerPtr textScroller = impl.GetTextScroller();
          if(textScroller)
          {
            textScroller->SetStopMode(Toolkit::TextLabel::AutoScrollStopMode::IMMEDIATE);
            textScroller->StopScrolling();
          }
          impl.mLastEllipsisMode    = ellipsisMode;
          impl.mIsAsyncRenderNeeded = true;
          impl.RequestTextRelayout();
        }
        break;
      }
      case Toolkit::DevelTextLabel::Property::FONT_VARIATIONS:
      {
        const Property::Map variationsMap = value.Get<Property::Map>();
        impl.mController->SetVariationsMap(variationsMap);

        impl.RequestTextRelayout();
        impl.mIsAsyncRenderNeeded = true;
        break;
      }
      case Toolkit::DevelTextLabel::Property::RENDER_SCALE:
      {
        float renderScale = value.Get<float>();
        if(renderScale < 1.0f)
        {
          DALI_LOG_DEBUG_INFO("RenderScale must be greater than or equal to 1.0f. It will change as follows:%f -> 1.0\n", renderScale);
          renderScale = 1.0f;
        }

        if(fabsf(renderScale - impl.mController->GetRenderScale()) > Math::MACHINE_EPSILON_1)
        {
          impl.mController->SetRenderScale(renderScale);
          impl.mIsAsyncRenderNeeded = true;
          impl.RequestTextRelayout();
        }
        break;
      }
      case Toolkit::DevelTextLabel::Property::LAYOUT_DIRECTION_POLICY:
      {
        DevelText::MatchLayoutDirection layoutDirectionPolicy = static_cast<DevelText::MatchLayoutDirection>(value.Get<int>());
        if(impl.mController->GetMatchLayoutDirection() != layoutDirectionPolicy)
        {
          impl.mController->SetMatchLayoutDirection(layoutDirectionPolicy);
          impl.mIsAsyncRenderNeeded = true;
        }
        break;
      }
    }

    // Request relayout when text update is needed. It's necessary to call it
    // as changing the property not via UI interaction brings no effect if only
    // the mTextUpdateNeeded is changed.
    if(impl.mTextUpdateNeeded)
    {
      // need to request relayout as size of text may have changed
      impl.RequestTextRelayout();
      impl.mIsAsyncRenderNeeded = true;
    }
  }
}

Text::ControllerPtr TextLabel::GetTextController()
{
  return mController;
}

Property::Value TextLabel::GetProperty(BaseObject* object, Property::Index index)
{
  Property::Value value;

  Toolkit::TextLabel label = Toolkit::TextLabel::DownCast(Dali::BaseHandle(object));

  if(label)
  {
    TextLabel& impl(GetImpl(label));
    DALI_ASSERT_DEBUG(impl.mController && "No text contoller");

    switch(index)
    {
      case Toolkit::DevelTextLabel::Property::RENDERING_BACKEND:
      {
        value = impl.mRenderingBackend;
        break;
      }
      case Toolkit::DevelTextLabel::Property::TEXT_LANGUAGE:
      {
        value = ToPropertyValue(impl.mController->GetTextLanguage());
        break;
      }
      case Toolkit::TextLabel::Property::TEXT:
      {
        std::string text;
        impl.mController->GetText(text);
        value = ToPropertyValue(text);
        break;
      }
      case Toolkit::TextLabel::Property::FONT_FAMILY:
      {
        value = ToPropertyValue(impl.mController->GetDefaultFontFamily());
        break;
      }
      case Toolkit::TextLabel::Property::FONT_STYLE:
      {
        GetFontStyleProperty(impl.mController, value, Text::FontStyle::DEFAULT);
        break;
      }
      case Toolkit::TextLabel::Property::POINT_SIZE:
      {
        value = impl.mController->GetDefaultFontSize(Text::Controller::POINT_SIZE);
        break;
      }
      case Toolkit::TextLabel::Property::MULTI_LINE:
      {
        value = impl.mController->IsMultiLineEnabled();
        break;
      }
      case Toolkit::TextLabel::Property::HORIZONTAL_ALIGNMENT:
      {
        const char* name = Text::GetHorizontalAlignmentString(impl.mController->GetHorizontalAlignment());

        if(name)
        {
          value = ToPropertyValue(std::string(name));
        }
        break;
      }
      case Toolkit::TextLabel::Property::VERTICAL_ALIGNMENT:
      {
        const char* name = Text::GetVerticalAlignmentString(impl.mController->GetVerticalAlignment());
        if(name)
        {
          value = ToPropertyValue(std::string(name));
        }
        break;
      }
      case Toolkit::TextLabel::Property::ENABLE_MARKUP:
      {
        value = impl.mController->IsMarkupProcessorEnabled();
        break;
      }
      case Toolkit::TextLabel::Property::ENABLE_AUTO_SCROLL:
      {
        value = impl.IsVisible() ? impl.mController->IsAutoScrollEnabled() : impl.mLastAutoScrollEnabled;
        break;
      }
      case Toolkit::TextLabel::Property::AUTO_SCROLL_STOP_MODE:
      {
        if(impl.mTextScroller)
        {
          const char* mode = Scripting::GetEnumerationName<Toolkit::TextLabel::AutoScrollStopMode::Type>(impl.mTextScroller->GetStopMode(),
                                                                                                         AUTO_SCROLL_STOP_MODE_TABLE,
                                                                                                         AUTO_SCROLL_STOP_MODE_TABLE_COUNT);
          if(mode)
          {
            value = ToPropertyValue(std::string(mode));
          }
        }
        break;
      }
      case Toolkit::TextLabel::Property::AUTO_SCROLL_SPEED:
      {
        if(impl.mTextScroller)
        {
          value = impl.mTextScroller->GetSpeed();
        }
        break;
      }
      case Toolkit::TextLabel::Property::AUTO_SCROLL_LOOP_COUNT:
      {
        if(impl.mTextScroller)
        {
          value = impl.mTextScroller->GetLoopCount();
        }
        break;
      }
      case Toolkit::TextLabel::Property::AUTO_SCROLL_LOOP_DELAY:
      {
        if(impl.mTextScroller)
        {
          value = impl.mTextScroller->GetLoopDelay();
        }
        break;
      }
      case Toolkit::TextLabel::Property::AUTO_SCROLL_GAP:
      {
        if(impl.mTextScroller)
        {
          value = impl.mTextScroller->GetGap();
        }
        break;
      }
      case Toolkit::DevelTextLabel::Property::AUTO_SCROLL_DIRECTION:
      {
        if(impl.mTextScroller)
        {
          value = impl.mTextScroller->GetDirection();
        }
        break;
      }
      case Toolkit::TextLabel::Property::LINE_SPACING:
      {
        value = impl.mController->GetDefaultLineSpacing();
        break;
      }
      case Toolkit::TextLabel::Property::UNDERLINE:
      {
        GetUnderlineProperties(impl.mController, value, Text::EffectStyle::DEFAULT);
        break;
      }
      case Toolkit::TextLabel::Property::SHADOW:
      {
        GetShadowProperties(impl.mController, value, Text::EffectStyle::DEFAULT);
        break;
      }
      case Toolkit::TextLabel::Property::EMBOSS:
      {
        GetEmbossProperties(impl.mController, value, Text::EffectStyle::DEFAULT);
        break;
      }
      case Toolkit::TextLabel::Property::OUTLINE:
      {
        GetOutlineProperties(impl.mController, value, Text::EffectStyle::DEFAULT);
        break;
      }
      case Toolkit::TextLabel::Property::PIXEL_SIZE:
      {
        value = impl.mController->GetDefaultFontSize(Text::Controller::PIXEL_SIZE);
        break;
      }
      case Toolkit::TextLabel::Property::ELLIPSIS:
      {
        value = impl.mController->IsTextElideEnabled();
        break;
      }
      case Toolkit::TextLabel::Property::LINE_WRAP_MODE:
      {
        value = impl.mController->GetLineWrapMode();
        break;
      }
      case Toolkit::TextLabel::Property::LINE_COUNT:
      {
        float width = label.GetProperty(Actor::Property::SIZE_WIDTH).Get<float>();
        value       = impl.mController->GetLineCount(width);
        break;
      }
      case Toolkit::DevelTextLabel::Property::TEXT_DIRECTION:
      {
        value = impl.mController->GetTextDirection();
        break;
      }
      case Toolkit::DevelTextLabel::Property::VERTICAL_LINE_ALIGNMENT:
      {
        value = impl.mController->GetVerticalLineAlignment();
        break;
      }
      case Toolkit::DevelTextLabel::Property::BACKGROUND:
      {
        GetBackgroundProperties(impl.mController, value, Text::EffectStyle::DEFAULT);
        break;
      }
      case Toolkit::DevelTextLabel::Property::IGNORE_SPACES_AFTER_TEXT:
      {
        value = impl.mController->IsIgnoreSpacesAfterText();
        break;
      }
      case Toolkit::DevelTextLabel::Property::MATCH_SYSTEM_LANGUAGE_DIRECTION:
      {
        value = impl.mController->GetMatchLayoutDirection() != DevelText::MatchLayoutDirection::CONTENTS;
        break;
      }
      case Toolkit::DevelTextLabel::Property::TEXT_FIT:
      {
        const bool  enabled   = impl.mController->IsTextFitEnabled();
        const float minSize   = impl.mController->GetTextFitMinSize();
        const float maxSize   = impl.mController->GetTextFitMaxSize();
        const float stepSize  = impl.mController->GetTextFitStepSize();
        const float pointSize = impl.mController->GetTextFitPointSize();

        Property::Map map;
        map.Insert(TEXT_FIT_ENABLE_KEY, Property::Value(enabled));
        map.Insert(TEXT_FIT_MIN_SIZE_KEY, Property::Value(minSize));
        map.Insert(TEXT_FIT_MAX_SIZE_KEY, Property::Value(maxSize));
        map.Insert(TEXT_FIT_STEP_SIZE_KEY, Property::Value(stepSize));
        map.Insert(TEXT_FIT_FONT_SIZE_KEY, Property::Value(pointSize));
        map.Insert(TEXT_FIT_FONT_SIZE_TYPE_KEY, Property::Value("pointSize"));

        value = map;
        break;
      }
      case Toolkit::DevelTextLabel::Property::MIN_LINE_SIZE:
      {
        // If TextFitArray is enabled, the stored value (MIN_LINE_SIZE set by the user) is retrun.
        value = impl.mController->IsTextFitArrayEnabled() ? impl.mController->GetCurrentLineSize() : impl.mController->GetDefaultLineSize();
        break;
      }
      case Toolkit::DevelTextLabel::Property::FONT_SIZE_SCALE:
      {
        value = impl.mController->GetFontSizeScale();
        break;
      }
      case Toolkit::DevelTextLabel::Property::ENABLE_FONT_SIZE_SCALE:
      {
        value = impl.mController->IsFontSizeScaleEnabled();
        break;
      }
      case Toolkit::DevelTextLabel::Property::ELLIPSIS_POSITION:
      {
        value = impl.mController->GetEllipsisPosition();
        break;
      }
      case Toolkit::DevelTextLabel::Property::STRIKETHROUGH:
      {
        GetStrikethroughProperties(impl.mController, value, Text::EffectStyle::DEFAULT);
        break;
      }
      case Toolkit::DevelTextLabel::Property::CHARACTER_SPACING:
      {
        value = impl.mController->GetCharacterSpacing();
        break;
      }
      case Toolkit::DevelTextLabel::Property::RELATIVE_LINE_SIZE:
      {
        value = impl.mController->GetRelativeLineSize();
        break;
      }
      case Toolkit::DevelTextLabel::Property::ANCHOR_COLOR:
      {
        value = impl.mController->GetAnchorColor();
        break;
      }
      case Toolkit::DevelTextLabel::Property::ANCHOR_CLICKED_COLOR:
      {
        value = impl.mController->GetAnchorClickedColor();
        break;
      }
      case Toolkit::DevelTextLabel::Property::REMOVE_FRONT_INSET:
      {
        value = impl.mController->IsRemoveFrontInset();
        break;
      }
      case Toolkit::DevelTextLabel::Property::REMOVE_BACK_INSET:
      {
        value = impl.mController->IsRemoveBackInset();
        break;
      }
      case Toolkit::DevelTextLabel::Property::CUTOUT:
      {
        value = impl.mController->IsTextCutout();
        break;
      }
      case Toolkit::DevelTextLabel::Property::RENDER_MODE:
      {
        value = impl.mController->GetRenderMode();
        break;
      }
      case Toolkit::DevelTextLabel::Property::MANUAL_RENDERED:
      {
        value = impl.mManualRendered;
        break;
      }
      case Toolkit::DevelTextLabel::Property::ASYNC_LINE_COUNT:
      {
        value = impl.mAsyncLineCount;
        break;
      }
      case Toolkit::DevelTextLabel::Property::ELLIPSIS_MODE:
      {
        value = impl.mController->GetEllipsisMode();
        break;
      }
      case Toolkit::DevelTextLabel::Property::IS_SCROLLING:
      {
        value = impl.mTextScroller && impl.mTextScroller->IsScrolling() ? true : false;
        break;
      }
      case Toolkit::DevelTextLabel::Property::FONT_VARIATIONS:
      {
        Property::Map variationsMap;
        impl.mController->GetVariationsMap(variationsMap);

        value = variationsMap;
        break;
      }
      case Toolkit::DevelTextLabel::Property::RENDER_SCALE:
      {
        value = impl.mController->GetRenderScale();
        break;
      }
      case Toolkit::DevelTextLabel::Property::NEED_REQUEST_ASYNC_RENDER:
      {
        value = impl.mIsAsyncRenderNeeded || impl.mTextUpdateNeeded;
        break;
      }
      case Toolkit::DevelTextLabel::Property::LAYOUT_DIRECTION_POLICY:
      {
        value = impl.mController->GetMatchLayoutDirection();
        break;
      }
    }
  }

  return value;
}

bool TextLabel::DoConnectSignal(BaseObject* object, ConnectionTrackerInterface* tracker, const Dali::String& signalName, FunctorDelegate* functor)
{
  Dali::BaseHandle handle(object);

  bool               connected(true);
  Toolkit::TextLabel label = Toolkit::TextLabel::DownCast(handle);

  if(0 == strcmp(signalName.CStr(), SIGNAL_ANCHOR_CLICKED))
  {
    if(label)
    {
      Internal::TextLabel& labelImpl(GetImpl(label));
      labelImpl.AnchorClickedSignal().Connect(tracker, functor);
    }
  }
  else if(0 == strcmp(signalName.CStr(), SIGNAL_TEXT_FIT_CHANGED))
  {
    if(label)
    {
      Internal::TextLabel& labelImpl(GetImpl(label));
      labelImpl.TextFitChangedSignal().Connect(tracker, functor);
    }
  }
  else if(0 == strcmp(signalName.CStr(), SIGNAL_ASYNC_TEXT_RENDERED))
  {
    if(label)
    {
      Internal::TextLabel& labelImpl(GetImpl(label));
      labelImpl.AsyncTextRenderedSignal().Connect(tracker, functor);
    }
  }
  else if(0 == strcmp(signalName.CStr(), SIGNAL_ASYNC_NATURAL_SIZE_COMPUTED))
  {
    if(label)
    {
      Internal::TextLabel& labelImpl(GetImpl(label));
      labelImpl.AsyncNaturalSizeComputedSignal().Connect(tracker, functor);
    }
  }
  else if(0 == strcmp(signalName.CStr(), SIGNAL_ASYNC_HEIGHT_FOR_WIDTH_COMPUTED))
  {
    if(label)
    {
      Internal::TextLabel& labelImpl(GetImpl(label));
      labelImpl.AsyncHeightForWidthComputedSignal().Connect(tracker, functor);
    }
  }
  else
  {
    // signalName does not match any signal
    connected = false;
  }

  return connected;
}

DevelTextLabel::AnchorClickedSignalType& TextLabel::AnchorClickedSignal()
{
  return mAnchorClickedSignal;
}

DevelTextLabel::TextFitChangedSignalType& TextLabel::TextFitChangedSignal()
{
  return mTextFitChangedSignal;
}

DevelTextLabel::AsyncTextRenderedSignalType& TextLabel::AsyncTextRenderedSignal()
{
  return mAsyncTextRenderedSignal;
}

DevelTextLabel::AsyncNaturalSizeComputedSignalType& TextLabel::AsyncNaturalSizeComputedSignal()
{
  return mAsyncNaturalSizeComputedSignal;
}

DevelTextLabel::AsyncHeightForWidthComputedSignalType& TextLabel::AsyncHeightForWidthComputedSignal()
{
  return mAsyncHeightForWidthComputedSignal;
}

void TextLabel::OnInitialize()
{
  Actor self = Self();

  Property::Map propertyMap;
  propertyMap.Add(Toolkit::Visual::Property::TYPE, Toolkit::Visual::TEXT);

  mVisual = Toolkit::VisualFactory::Get().CreateVisual(propertyMap);
  DevelControl::RegisterVisual(*this, Toolkit::TextLabel::Property::TEXT, mVisual, DepthIndex::CONTENT);

  TextVisual::SetAsyncTextInterface(mVisual, this);
  TextVisual::SetAnimatableTextColorProperty(mVisual, Toolkit::TextLabel::Property::TEXT_COLOR);
  TextVisual::SetConstraintApplyAlways(mVisual, mTextColorAnimatedCount > 0);
  self.SetProperty(Toolkit::TextLabel::Property::PIXEL_SNAP_FACTOR, 0.0f);

  mController = TextVisual::GetController(mVisual);
  DALI_ASSERT_DEBUG(mController && "Invalid Text Controller")

  mController->SetControlInterface(this);
  mController->SetAnchorControlInterface(this);

  // Use height-for-width negotiation by default
  DevelActor::SetResizePolicy(self, ResizePolicy::FILL_TO_PARENT, Dimension::WIDTH);
  DevelActor::SetResizePolicy(self, ResizePolicy::DIMENSION_DEPENDENCY, Dimension::HEIGHT);

  // Enable the text ellipsis.
  mController->SetTextElideEnabled(true); // If false then text larger than control will overflow

  self.OnSceneVisibilityChangedSignal().Connect(this, &TextLabel::OnControlEffectiveVisibilityChanged);
  self.LayoutDirectionChangedSignal().Connect(this, &TextLabel::OnLayoutDirectionChanged);

  if(Dali::Adaptor::IsAvailable())
  {
    Dali::Adaptor::Get().LocaleChangedSignal().Connect(this, &TextLabel::OnLocaleChanged);
  }

  Layout::Engine& engine = mController->GetLayoutEngine();
  engine.SetCursorWidth(0u); // Do not layout space for the cursor.

  // Accessibility
  self.SetProperty(DevelControl::Property::ACCESSIBILITY_ROLE, Accessibility::Role::TEXT);

  Integration::Accessibility::Bridge::EnabledSignal().Connect(this, &TextLabel::OnAccessibilityStatusChanged);
  Integration::Accessibility::Bridge::DisabledSignal().Connect(this, &TextLabel::OnAccessibilityStatusChanged);
}

bool TextLabel::IsVisible()
{
  if(!mIsVisibleInitialized)
  {
    mIsVisible            = Self().IsOnSceneVisible();
    mIsVisibleInitialized = true;
  }
  return mIsVisible;
}

void TextLabel::OnSceneConnection(int depth)
{
  ControlImpl::OnSceneConnection(depth);

  Dali::Window window = Window::Get(Self());
  if(window)
  {
    // Sets layoutDirection value
    Dali::LayoutDirection::Type layoutDirection = window.GetRootLayer().GetEffectiveLayoutDirection();
    mController->SetLayoutDirection(layoutDirection);
  }
}

DevelControl::ControlAccessible* TextLabel::CreateAccessibleObject()
{
  return new TextLabelAccessible(Self());
}

bool TextLabel::OnInterceptTouched(Actor actor, TouchEvent touch)
{
  if(touch.GetState(0) == PointState::STARTED)
  {
    mIsIntercepted = true;
    mTouchPosition = touch.GetScreenPosition(0);
  }
  else if(touch.GetState(0) == PointState::FINISHED)
  {
    if(mIsIntercepted && mIsHasAnchors)
    {
      const Vector2& screen(touch.GetScreenPosition(0));
      Vector2        distanceDelta(std::abs(mTouchPosition.x - screen.x),
                                   std::abs(mTouchPosition.y - screen.y));
      if(distanceDelta.x < 20 &&
         distanceDelta.y < 20)
      {
        Extents padding;
        GetExtents(Self().GetProperty(Toolkit::Control::Property::PADDING), padding);
        const Vector2& localPoint = touch.GetLocalPosition(0);
        mController->AnchorEvent(localPoint.x - padding.start, localPoint.y - padding.top);
      }
    }
    mIsIntercepted = false;
  }
  return false;
}

void TextLabel::OnStyleChange(Toolkit::StyleManager styleManager, StyleChange::Type change)
{
  DALI_LOG_INFO(gLogFilter, Debug::Verbose, "TextLabel::OnStyleChange\n");

  switch(change)
  {
    case StyleChange::DEFAULT_FONT_CHANGE:
    {
      // Property system did not set the font so should update it.
      const std::string& newFont = GetImpl(styleManager).GetDefaultFontFamily();
      DALI_LOG_INFO(gLogFilter, Debug::General, "TextLabel::OnStyleChange StyleChange::DEFAULT_FONT_CHANGE newFont(%s)\n", newFont.c_str());
      mController->UpdateAfterFontChange(newFont);
      RelayoutRequest();
      break;
    }
    case StyleChange::DEFAULT_FONT_SIZE_CHANGE:
    {
      GetImpl(styleManager).ApplyThemeStyle(Toolkit::Control(GetOwner()));
      RelayoutRequest();
      break;
    }
    case StyleChange::THEME_CHANGE:
    {
      // Nothing to do, let control base class handle this
      break;
    }
  }

  // Up call to Control
  ControlImpl::OnStyleChange(styleManager, change);
}

void TextLabel::OnApplyDefaultStyle()
{
  DefaultTheme::Get().ApplyDefaultStyle(Toolkit::TextLabel(GetOwner()));
}

bool TextLabel::AnchorClicked(uint32_t cursorPosition, std::string& href)
{
  return mController->AnchorClickEvent(cursorPosition, href);
}

void TextLabel::EmitAnchorClickedSignal(const std::string& href)
{
  Dali::Toolkit::TextLabel handle(GetOwner());
  mAnchorClickedSignal.Emit(handle, href.c_str(), href.length());
}

Vector3 TextLabel::GetNaturalSize()
{
  Extents padding;
  GetExtents(Self().GetProperty(Toolkit::Control::Property::PADDING), padding);

  Vector3 naturalSize = mController->GetNaturalSize();
  naturalSize.width += (padding.start + padding.end);
  naturalSize.height += (padding.top + padding.bottom);

  return naturalSize;
}

float TextLabel::GetHeightForWidth(float width)
{
  Extents padding;
  GetExtents(Self().GetProperty(Toolkit::Control::Property::PADDING), padding);

  return mController->GetHeightForWidth(width) + padding.top + padding.bottom;
}

void TextLabel::OnPropertySet(Property::Index index, const Property::Value& propertyValue)
{
  DALI_LOG_INFO(gLogFilter, Debug::Verbose, "TextLabel::OnPropertySet index[%d]\n", index);

  switch(index)
  {
    case Dali::Actor::Property::SIZE:
    {
      const Vector2& size = propertyValue.Get<Vector2>();
      if(mSize != size)
      {
        mSize          = size;
        mIsSizeChanged = true;
      }
      break;
    }
    case Dali::Actor::Property::SIZE_WIDTH:
    {
      const float width = propertyValue.Get<float>();
      if(mSize.width != width)
      {
        mSize.width    = width;
        mIsSizeChanged = true;
      }
      break;
    }
    case Dali::Actor::Property::SIZE_HEIGHT:
    {
      const float height = propertyValue.Get<float>();
      if(mSize.height != height)
      {
        mSize.height   = height;
        mIsSizeChanged = true;
      }
      break;
    }
    case Toolkit::Control::Property::PADDING:
    {
      // Unlike Size, Padding doesn't change unless the app intends to, so we don't check for actual changes.
      // If Padding is set multiple times, causing async render computation overhead, need to check for changes in Padding.
      mIsSizeChanged = true;
      break;
    }
    case Toolkit::TextLabel::Property::TEXT_COLOR:
    {
      const Vector4& textColor = propertyValue.Get<Vector4>();
      if(mController->GetDefaultColor() != textColor)
      {
        mController->SetDefaultColor(textColor);
        mTextUpdateNeeded    = true;
        mIsAsyncRenderNeeded = mIsAsyncRenderNeeded ? true : (mController->IsUnderlineEnabled() || mController->IsStrikethroughEnabled() || mController->IsAutoScrollEnabled());

        // Trigger constraint always.
        if(DALI_LIKELY(mVisual))
        {
          TextVisual::SetConstraintApplyAlways(mVisual, mTextColorAnimatedCount, true);
        }
      }
      break;
    }
    case Toolkit::Control::Property::BACKGROUND:
    {
      if(mController->IsTextCutout())
      {
        const Vector4 backgroundColor = propertyValue.Get<Vector4>();
        mController->SetBackgroundColorWithCutout(backgroundColor);
        mController->SetBackgroundWithCutoutEnabled(true);

        if(mController->GetRenderMode() == DevelTextLabel::Render::SYNC)
        {
          EnableControlBackground(false);
        }
        mIsAsyncRenderNeeded = true;
      }
      break;
    }
    case Toolkit::DevelTextLabel::Property::CUTOUT:
    {
      const bool cutoutEnabled = propertyValue.Get<bool>();
      mController->SetBackgroundWithCutoutEnabled(cutoutEnabled);
      if(cutoutEnabled)
      {
        const Property::Map    backgroundMap   = Self().GetProperty(Toolkit::Control::Property::BACKGROUND).Get<Property::Map>();
        const Property::Value* backgroundValue = backgroundMap.Find(ColorVisual::Property::MIX_COLOR);
        if(backgroundValue)
        {
          Vector4 backgroundColor = Vector4::ZERO;
          backgroundColor         = backgroundValue->Get<Vector4>();
          mController->SetBackgroundColorWithCutout(backgroundColor);
        }
      }
      if(mController->GetRenderMode() == DevelTextLabel::Render::SYNC)
      {
        EnableControlBackground(!cutoutEnabled);
        TextVisual::SetRequireRender(mVisual, cutoutEnabled);
      }
      mIsAsyncRenderNeeded = true;
      break;
    }
    default:
    {
      if(Self().DoesCustomPropertyExist(index) && mVariationIndexMap.find(index) != mVariationIndexMap.end())
      {
        std::string tag   = mVariationIndexMap[index];
        float       value = propertyValue.Get<float>();

        Property::Map map;
        mController->GetVariationsMap(map);
        map[tag.data()] = value;

        mController->SetVariationsMap(map);
      }
      else
      {
        ControlImpl::OnPropertySet(index, propertyValue); // up call to control for non-handled properties
      }
      break;
    }
  }
}

void TextLabel::OnAnimateAnimatableProperty(Animation& animation, Property::Index index, Animation::State state)
{
  if(DALI_LIKELY(mVisual) && index == Toolkit::TextLabel::Property::TEXT_COLOR)
  {
    if(state == Animation::State::PLAYING)
    {
      ++mTextColorAnimatedCount;
    }
    else if(state == Animation::State::STOPPED)
    {
      if(mTextColorAnimatedCount)
      {
        --mTextColorAnimatedCount;
      }
    }

    TextVisual::SetConstraintApplyAlways(mVisual, mTextColorAnimatedCount > 0);
  }
  ControlImpl::OnAnimateAnimatableProperty(animation, index, state);
}

void TextLabel::OnConstraintAnimatableProperty(Constraint& constraint, Property::Index index, bool applied)
{
  if(DALI_LIKELY(mVisual) && index == Toolkit::TextLabel::Property::TEXT_COLOR)
  {
    if(applied)
    {
      ++mTextColorAnimatedCount;
    }
    else
    {
      if(mTextColorAnimatedCount)
      {
        --mTextColorAnimatedCount;
      }
    }

    TextVisual::SetConstraintApplyAlways(mVisual, mTextColorAnimatedCount > 0);
  }
  ControlImpl::OnConstraintAnimatableProperty(constraint, index, applied);
}

void TextLabel::OnRelayout(const Vector2& size, RelayoutContainer& container)
{
  DALI_LOG_INFO(gLogFilter, Debug::General, "TextLabel::OnRelayout\n");
  bool sizeChanged    = mIsSizeChanged;
  bool manualRendered = mIsManualRendered;
  mIsSizeChanged      = false;
  mIsManualRendered   = false;

  if(mController->GetRenderMode() == DevelTextLabel::Render::ASYNC_MANUAL)
  {
    return;
  }

  if(mTextScroller && mTextScroller->IsStop())
  {
    // When auto scroll is playing, it triggers a relayout only when an update is absolutely necessary.
    return;
  }

  Actor self = Self();

  Extents padding;
  GetExtents(self.GetProperty(Toolkit::Control::Property::PADDING), padding);

  float   width  = Max(size.x - (padding.start + padding.end), 0.0f);
  float   height = Max(size.y - (padding.top + padding.bottom), 0.0f);
  Vector2 contentSize(width, height);

  // Support Right-To-Left
  Dali::LayoutDirection::Type layoutDirection = mController->GetLayoutDirection(self);

  // Support Right-To-Left of padding
  if(Dali::LayoutDirection::RIGHT_TO_LEFT == layoutDirection)
  {
    std::swap(padding.start, padding.end);
  }

  if(mController->GetRenderMode() == DevelTextLabel::Render::ASYNC_AUTO ||
     mController->GetRenderMode() == DevelTextLabel::Render::ASYNC_MANUAL)
  {
    if(mController->GetRenderMode() == DevelTextLabel::Render::ASYNC_AUTO && mTextScroller && mTextScroller->IsScrolling() && !(mTextUpdateNeeded || sizeChanged))
    {
      // When auto scroll is playing, a text load request is made only if a text update is absolutely necessary.
      return;
    }

    if(mIsManualRender || !(sizeChanged || mIsAsyncRenderNeeded))
    {
      // Do not request async render if the manual render is still ongoing or if there are no size or property updates.
      return;
    }

    if(manualRendered && sizeChanged && !mIsAsyncRenderNeeded)
    {
      // Do not request async render if only the size has changed when manual render is completed.
      // Users may attempt to change the size inside the completed callback post manual render.
      // In case of ASYNC_AUTO, this could potentially trigger relayout and engender further computation.
      // This is needed to avoid recomputations, but it may have some limitations.
      return;
    }

    DALI_LOG_RELEASE_INFO("Request render, size : %f, %f [%p]\n", contentSize.width, contentSize.height, static_cast<void*>(mController.Get()));
    AsyncTextParameters parameters = GetAsyncTextParameters(Async::RENDER_FIXED_SIZE, contentSize, padding, layoutDirection);
    TextVisual::UpdateAsyncRenderer(mVisual, parameters);
    mTextUpdateNeeded    = false;
    mIsAsyncRenderNeeded = false;
    return;
  }

  if(mController->IsTextFitArrayEnabled())
  {
    mController->FitArrayPointSizeforLayout(contentSize);
    mController->SetTextFitContentSize(contentSize);
  }
  else if(mController->IsTextFitEnabled())
  {
    mController->FitPointSizeforLayout(contentSize);
    mController->SetTextFitContentSize(contentSize);
  }

  DevelText::AutoScroll::Direction autoScrollDirection = mTextScroller ? mTextScroller->GetDirection() : DevelText::AutoScroll::HORIZONTAL;

  if(mController->IsTextElideEnabled() && mController->GetEllipsisMode() == DevelText::Ellipsize::AUTO_SCROLL)
  {
    if(IsVisible())
    {
      bool enableAutoScroll = false;
      if(autoScrollDirection == DevelText::AutoScroll::HORIZONTAL)
      {
        if(mController->IsMultiLineEnabled())
        {
          DALI_LOG_DEBUG_INFO("Attempted ellipsize auto scroll on a non SINGLE_LINE_BOX, request ignored\n");
          enableAutoScroll = false;
        }
        else
        {
          const Size naturalSize = mController->GetNaturalSize(false).GetVectorXY();
          enableAutoScroll       = contentSize.width < naturalSize.width ? true : false;
        }
      }
      else
      {
        const float textHeight = mController->GetHeightForWidth(contentSize.width);
        enableAutoScroll       = contentSize.height < textHeight ? true : false;
      }

      if(enableAutoScroll != mController->IsAutoScrollEnabled())
      {
        mController->SetAutoScrollEnabled(enableAutoScroll, false, autoScrollDirection);
      }
    }
  }

  Size originSize       = Size::ZERO;
  bool isVerticalScroll = false;
  if(mController->IsAutoScrollEnabled())
  {
    isVerticalScroll               = autoScrollDirection == DevelText::AutoScroll::VERTICAL ? true : false;
    bool needLayoutSizeCalculation = (isVerticalScroll && mController->GetVerticalAlignment() != Text::VerticalAlignment::TOP) ? true : false;
    if(needLayoutSizeCalculation)
    {
      mController->SetAutoScrollEnabled(false, false, DevelText::AutoScroll::VERTICAL);
      originSize = mController->CalculateLayoutSize(contentSize.x, contentSize.y, true);
      mController->SetAutoScrollEnabled(true, false, DevelText::AutoScroll::VERTICAL);
    }
  }

  const Text::Controller::UpdateTextType updateTextType = mController->Relayout(contentSize, layoutDirection);

  if((Text::Controller::NONE_UPDATED != (Text::Controller::MODEL_UPDATED & updateTextType)) || mTextUpdateNeeded)
  {
    DALI_LOG_INFO(gLogFilter, Debug::General, "TextLabel::OnRelayout IsAutoScrollEnabled[%s] [%p]\n", (mController->IsAutoScrollEnabled()) ? "true" : "false", static_cast<void*>(mController.Get()));

    // Update the visual
    TextVisual::EnableRendererUpdate(mVisual);

    // Calculate the size of the visual that can fit the text
    Size layoutSize = mController->GetTextModel()->GetLayoutSize();
    layoutSize.x    = contentSize.x;

    const Vector2& shadowOffset = mController->GetTextModel()->GetShadowOffset();
    if(shadowOffset.y > Math::MACHINE_EPSILON_1)
    {
      layoutSize.y += shadowOffset.y;
    }

    float outlineWidth = mController->GetTextModel()->GetOutlineWidth();
    layoutSize.y += outlineWidth * 2.0f;
    layoutSize.y = Min(layoutSize.y, contentSize.y);

    // Calculate the offset for vertical alignment only, as the layout engine will do the horizontal alignment.
    Vector2 alignmentOffset;
    alignmentOffset.x = 0.0f;
    alignmentOffset.y = isVerticalScroll ? 0.0f : (contentSize.y - layoutSize.y) * VERTICAL_ALIGNMENT_TABLE[mController->GetVerticalAlignment()];

    const int maxTextureSize = Dali::GetMaxTextureSize();
    if(layoutSize.width > maxTextureSize)
    {
      DALI_LOG_DEBUG_INFO("layoutSize(%f) > maxTextureSize(%d): To guarantee the behavior of Texture::New, layoutSize must not be bigger than maxTextureSize\n", layoutSize.width, maxTextureSize);
      layoutSize.width = maxTextureSize;
    }

    // This affects font rendering quality.
    // It need to be integerized.
    Vector2 visualTransformOffset;
    visualTransformOffset.x = roundf(padding.start + alignmentOffset.x);
    visualTransformOffset.y = roundf(padding.top + alignmentOffset.y);

    mController->SetLayoutAlignmentOffset(alignmentOffset);
    mController->SetLayoutOffsetWithPadding(visualTransformOffset);

    Vector2 visualTransformSize = isVerticalScroll ? contentSize : layoutSize;

    Property::Map visualTransform;
    visualTransform.Add(Toolkit::Visual::Transform::Property::SIZE, visualTransformSize)
      .Add(Toolkit::Visual::Transform::Property::SIZE_POLICY, Vector2(Toolkit::Visual::Transform::Policy::ABSOLUTE, Toolkit::Visual::Transform::Policy::ABSOLUTE))
      .Add(Toolkit::Visual::Transform::Property::OFFSET, visualTransformOffset)
      .Add(Toolkit::Visual::Transform::Property::OFFSET_POLICY, Vector2(Toolkit::Visual::Transform::Policy::ABSOLUTE, Toolkit::Visual::Transform::Policy::ABSOLUTE))
      .Add(Toolkit::Visual::Transform::Property::ORIGIN, Toolkit::Align::TOP_BEGIN)
      .Add(Toolkit::Visual::Transform::Property::PIVOT, Toolkit::Align::TOP_BEGIN);
    mVisual.SetTransformAndSize(visualTransform, size);

    if(mController->IsAutoScrollEnabled())
    {
      SetUpAutoScrolling(contentSize, originSize);
    }

    if(Dali::Integration::Accessibility::IsUp() && (mAnchorActors.empty() || mTextUpdateNeeded || sizeChanged))
    {
      CommonTextUtils::SynchronizeTextAnchorsInParent(Self(), mController, mAnchorActors);
    }

    mTextUpdateNeeded = false;
  }

  if(mController->IsTextFitChanged())
  {
    EmitTextFitChangedSignal();
    mController->SetTextFitChanged(false);
  }
}

void TextLabel::RequestTextRelayout()
{
  RelayoutRequest();
  // Signal that a Relayout may be needed
}

AsyncTextParameters TextLabel::GetAsyncTextParameters(const Async::RequestType requestType, const Vector2& contentSize, const Extents& padding, const Dali::LayoutDirection::Type layoutDirection)
{
  // Logically, all properties of the text label should be passed.

  std::string text;
  mController->GetRawText(text);

  AsyncTextParameters parameters;
  parameters.requestType     = requestType;
  parameters.textWidth       = contentSize.width;
  parameters.textHeight      = contentSize.height;
  parameters.padding         = padding;
  parameters.layoutDirection = layoutDirection;
  parameters.text            = text;
  parameters.textLanguage    = mController->GetTextLanguage();

  parameters.maxTextureSize         = Dali::GetMaxTextureSize();
  parameters.fontSize               = mController->GetDefaultFontSize(Text::Controller::POINT_SIZE);
  parameters.textColor              = mController->GetDefaultColor();
  parameters.fontFamily             = mController->GetDefaultFontFamily();
  parameters.fontWeight             = mController->GetDefaultFontWeight();
  parameters.fontWidth              = mController->GetDefaultFontWidth();
  parameters.fontSlant              = mController->GetDefaultFontSlant();
  parameters.isMultiLine            = mController->IsMultiLineEnabled();
  parameters.ellipsis               = mController->IsTextElideEnabled();
  parameters.enableMarkup           = mController->IsMarkupProcessorEnabled();
  parameters.removeFrontInset       = mController->IsRemoveFrontInset();
  parameters.removeBackInset        = mController->IsRemoveBackInset();
  parameters.minLineSize            = mController->GetDefaultLineSize();
  parameters.lineSpacing            = mController->GetDefaultLineSpacing();
  parameters.relativeLineSize       = mController->GetRelativeLineSize();
  parameters.characterSpacing       = mController->GetCharacterSpacing();
  parameters.fontSizeScale          = mController->IsFontSizeScaleEnabled() ? mController->GetFontSizeScale() : 1.f;
  parameters.horizontalAlignment    = mController->GetHorizontalAlignment();
  parameters.verticalAlignment      = mController->GetVerticalAlignment();
  parameters.verticalLineAlignment  = mController->GetVerticalLineAlignment();
  parameters.lineWrapMode           = mController->GetLineWrapMode();
  parameters.layoutDirectionPolicy  = mController->GetMatchLayoutDirection();
  parameters.ellipsisPosition       = mController->GetEllipsisPosition();
  parameters.isUnderlineEnabled     = mController->IsUnderlineEnabled();
  parameters.underlineType          = mController->GetUnderlineType();
  parameters.underlineColor         = mController->GetUnderlineColor();
  parameters.underlineHeight        = mController->GetUnderlineHeight();
  parameters.dashedUnderlineWidth   = mController->GetDashedUnderlineWidth();
  parameters.dashedUnderlineGap     = mController->GetDashedUnderlineGap();
  parameters.isStrikethroughEnabled = mController->IsStrikethroughEnabled();
  parameters.strikethroughColor     = mController->GetStrikethroughColor();
  parameters.strikethroughHeight    = mController->GetStrikethroughHeight();
  parameters.shadowBlurRadius       = mController->GetShadowBlurRadius();
  parameters.shadowColor            = mController->GetShadowColor();
  parameters.shadowOffset           = mController->GetShadowOffset();
  parameters.outlineWidth           = mController->GetOutlineWidth();
  parameters.outlineColor           = mController->GetOutlineColor();
  parameters.outlineBlurRadius      = mController->GetOutlineBlurRadius();
  parameters.outlineOffset          = mController->GetOutlineOffset();
  parameters.isTextFitEnabled       = mController->IsTextFitEnabled();
  parameters.textFitMinSize         = mController->GetTextFitMinSize();
  parameters.textFitMaxSize         = mController->GetTextFitMaxSize();
  parameters.textFitStepSize        = mController->GetTextFitStepSize();
  parameters.isTextFitArrayEnabled  = mController->IsTextFitArrayEnabled();
  parameters.textFitArray           = mController->GetTextFitArray();
  parameters.isAutoScrollEnabled    = mController->IsAutoScrollEnabled();
  parameters.ellipsisMode           = mController->GetEllipsisMode();
  if(parameters.isAutoScrollEnabled || parameters.ellipsisMode == DevelText::Ellipsize::AUTO_SCROLL)
  {
    parameters.autoScrollStopMode  = GetTextScroller()->GetStopMode();
    parameters.autoScrollSpeed     = GetTextScroller()->GetSpeed();
    parameters.autoScrollLoopCount = GetTextScroller()->GetLoopCount();
    parameters.autoScrollLoopDelay = GetTextScroller()->GetLoopDelay();
    parameters.autoScrollGap       = GetTextScroller()->GetGap();
    parameters.autoScrollDirection = GetTextScroller()->GetDirection();
  }
  parameters.cutout                      = mController->IsTextCutout();
  parameters.backgroundWithCutoutEnabled = mController->IsBackgroundWithCutoutEnabled();
  parameters.backgroundColorWithCutout   = mController->GetBackgroundColorWithCutout();
  Property::Map variationsMap;
  mController->GetVariationsMap(variationsMap);
  parameters.variationsMap     = variationsMap;
  parameters.renderScale       = mController->GetRenderScale();
  parameters.embossEnabled     = mController->IsEmbossEnabled();
  parameters.embossDirection   = mController->GetEmbossDirection();
  parameters.embossStrength    = mController->GetEmbossStrength();
  parameters.embossLightColor  = mController->GetEmbossLightColor();
  parameters.embossShadowColor = mController->GetEmbossShadowColor();

  return parameters;
}

void TextLabel::UpdateText(const std::string& text)
{
  mController->SetText(text);
  mTextUpdateNeeded = true;

  if(mController->HasAnchors())
  {
    mIsHasAnchors = true;
    Self().InterceptTouchEventSignal().Connect(this, &TextLabel::OnInterceptTouched);
  }
  else
  {
    mIsHasAnchors = false;
    Self().InterceptTouchEventSignal().Disconnect(this, &TextLabel::OnInterceptTouched);
  }
}

void TextLabel::UpdateAutoScrollState()
{
  if(mController->IsAutoScrollEnabled())
  {
    const Toolkit::TextLabel::AutoScrollStopMode::Type stopMode = GetTextScroller()->GetStopMode();
    mTextScroller->SetStopMode(Toolkit::TextLabel::AutoScrollStopMode::IMMEDIATE);
    mTextScroller->StopScrolling();
    mTextScroller->SetStopMode(stopMode);
    mController->SetAutoScrollEnabled(true, true, mTextScroller->GetDirection());
  }
}

void TextLabel::SetAutoScrollVisible(bool visible)
{
  if(mTextScroller)
  {
    if(visible)
    {
      if(mLastEllipsisMode == DevelText::Ellipsize::AUTO_SCROLL)
      {
        mController->SetEllipsisMode(mLastEllipsisMode);
        if(mTextScroller)
        {
          mTextScroller->SetStopMode(Toolkit::TextLabel::AutoScrollStopMode::IMMEDIATE);
          mTextScroller->StopScrolling();
        }
      }
      else
      {
        if(mController->IsAutoScrollEnabled() || mLastAutoScrollEnabled)
        {
          mController->SetAutoScrollEnabled(true, true, GetTextScroller()->GetDirection());
        }
      }
    }
    else
    {
      if(mController->GetEllipsisMode() == DevelText::Ellipsize::AUTO_SCROLL)
      {
        mLastEllipsisMode = DevelText::Ellipsize::AUTO_SCROLL;
        mController->SetEllipsisMode(DevelText::Ellipsize::TRUNCATE);
        if(mTextScroller)
        {
          mTextScroller->SetStopMode(Toolkit::TextLabel::AutoScrollStopMode::IMMEDIATE);
          mTextScroller->StopScrolling();
        }
      }
      else
      {
        if(mLastAutoScrollEnabled && !mController->IsAutoScrollEnabled())
        {
          mLastAutoScrollEnabled = false;
        }
        if(mTextScroller->IsScrolling())
        {
          const Toolkit::TextLabel::AutoScrollStopMode::Type stopMode = mTextScroller->GetStopMode();
          mTextScroller->SetStopMode(Toolkit::TextLabel::AutoScrollStopMode::IMMEDIATE);
          mTextScroller->StopScrolling();
          mTextScroller->SetStopMode(stopMode);
        }
      }
    }
  }
}

void TextLabel::SetUpAutoScrolling(const Size& contentSize, const Size& originSize)
{
  const Text::CharacterDirection direction = mController->GetAutoScrollTextDirection();

  float wrapGap        = 0.0f;
  Size  verifiedSize   = Size::ZERO;
  bool  actualellipsis = mController->IsTextElideEnabled();

  if(!mTextScroller)
  {
    DALI_LOG_INFO(gLogFilter, Debug::General, "TextLabel::SetUpAutoScrolling Creating default TextScoller\n");
    // If speed, loopCount or gap not set via property system then will need to create a TextScroller with defaults
    mTextScroller = Text::TextScroller::New(*this);
  }

  bool        isHorizontal   = mTextScroller->GetDirection() == DevelText::AutoScroll::HORIZONTAL;
  const Size& controlSize    = isHorizontal ? mController->GetView().GetControlSize() : contentSize;
  const int   maxTextureSize = Dali::GetMaxTextureSize();

  if(isHorizontal)
  {
    const Size textNaturalSize = mController->GetNaturalSize().GetVectorXY(); // As relayout of text may not be done at this point natural size is used to get size. Single line scrolling only.

    DALI_LOG_INFO(gLogFilter, Debug::General, "TextLabel::SetUpAutoScrolling textNaturalSize[%f,%f] controlSize[%f,%f]\n", textNaturalSize.x, textNaturalSize.y, controlSize.x, controlSize.y);

    // Calculate the actual gap before scrolling wraps.
    int textPadding     = Max(controlSize.x - textNaturalSize.x, 0.0f);
    wrapGap             = Max(mTextScroller->GetGap(), textPadding);
    Vector2 textureSize = textNaturalSize + Vector2(wrapGap, 0.0f); // Add the gap as a part of the texture

    // Create a texture of the text for scrolling
    verifiedSize = textureSize;

    //if the texture size width exceed maxTextureSize, modify the visual model size and enabled the ellipsis
    if(verifiedSize.width > maxTextureSize)
    {
      verifiedSize.width = maxTextureSize;
      if(textNaturalSize.width > maxTextureSize)
      {
        mController->SetTextElideEnabled(true);
        mController->SetAutoScrollMaxTextureExceeded(true);
      }
      float gap = static_cast<float>(mTextScroller->GetGap());
      mController->CalculateLayoutSize(verifiedSize.width - gap, controlSize.height, true);
      wrapGap = Max(maxTextureSize - textNaturalSize.width, gap);
    }
  }
  else // AutoScroll::VERTICAL
  {
    const float textHeight = mController->GetHeightForWidth(controlSize.width);

    // Calculate the actual gap before scrolling wraps.
    int textPadding = Max(controlSize.height - textHeight, 0.0f);
    wrapGap         = Max(mTextScroller->GetGap(), textPadding);
    Vector2 textureSize(controlSize.width, textHeight + wrapGap); // Add the gap as a part of the texture

    // Create a texture of the text for scrolling
    verifiedSize = textureSize;

    // if the texture size height exceed maxTextureSize, modify the visual model size and enabled the ellipsis
    if(verifiedSize.height > maxTextureSize)
    {
      verifiedSize.height = maxTextureSize;
      if(textHeight > maxTextureSize)
      {
        mController->SetAutoScrollEnabled(false, false, DevelText::AutoScroll::VERTICAL);
        mController->SetTextElideEnabled(true);
      }

      mController->CalculateLayoutSize(controlSize.width, maxTextureSize, true);
      wrapGap = Max(maxTextureSize - textHeight, 0.0f);
      if(!mController->IsAutoScrollEnabled())
      {
        mController->SetAutoScrollEnabled(true, false, DevelText::AutoScroll::VERTICAL);
      }
    }
  }

  Text::TypesetterPtr typesetter = Text::Typesetter::New(mController->GetTextModel());
  PixelData           data       = typesetter->Render(verifiedSize, mController->GetTextDirection(), Text::Typesetter::RENDER_TEXT_AND_STYLES, isHorizontal, Pixel::RGBA8888, originSize);
  Texture             texture    = Texture::New(Dali::TextureType::TEXTURE_2D, data.GetPixelFormat(), data.GetWidth(), data.GetHeight());

  if(DALI_UNLIKELY(Dali::Integration::IsGpuMemoryProfileEnabled()))
  {
    {
      std::string text;
      mController->GetText(text);
      Dali::Integration::TextureUploadWithContent(texture, data, ToDaliString(std::move(text)), Dali::Integration::TextureContextTypeHint::TEXT_SCROLL);
    }
  }
  else
  {
    texture.Upload(data);
  }

  TextureSet textureSet = TextureSet::New();
  textureSet.SetTexture(0u, texture);

  // Filter mode needs to be set to linear to produce better quality while scaling.
  Sampler sampler = Sampler::New();
  sampler.SetFilterMode(FilterMode::LINEAR, FilterMode::LINEAR);

  if(isHorizontal)
  {
    sampler.SetWrapMode(Dali::WrapMode::DEFAULT, Dali::WrapMode::REPEAT, Dali::WrapMode::DEFAULT); // Wrap the texture in the x direction
  }
  else
  {
    sampler.SetWrapMode(Dali::WrapMode::DEFAULT, Dali::WrapMode::DEFAULT, Dali::WrapMode::REPEAT); // Wrap the texture in the y direction
  }
  textureSet.SetSampler(0u, sampler);

  // Set parameters for scrolling
  Renderer renderer = static_cast<Internal::Visual::Base&>(GetImplementation(mVisual)).GetRenderer();
  mTextScroller->SetParameters(Self(), renderer, textureSet, controlSize, verifiedSize, wrapGap, direction, mController->GetHorizontalAlignment(), mController->GetVerticalAlignment(), mTextUpdateNeeded);
  mController->SetTextElideEnabled(actualellipsis);
  mController->SetAutoScrollMaxTextureExceeded(false);
}

void TextLabel::AsyncSetupAutoScroll(Text::AsyncTextRenderInfo renderInfo)
{
  // Pure Virtual from AsyncTextInterface

  // Check current state to prevent starting scroll when ENABLE_AUTO_SCROLL was set to false.
  if(!mController->IsAutoScrollEnabled() && mController->GetEllipsisMode() == DevelText::Ellipsize::TRUNCATE)
  {
    if(!mIsAsyncRenderNeeded)
    {
      DALI_LOG_ERROR("AsyncSetupAutoScroll was called, but auto-scroll was disabled and no next render was requested.\n");
    }
    // Auto scroll has been disabled since the async render was requested.
    // Do not start scrolling even though the render was completed with auto scroll enabled.
    // This issue occurs when ScrollingFinished and TextScroller::StartScrolling are called in the same loop.
    mIsAsyncRenderNeeded = true;
    return;
  }

  Size      verifiedSize = renderInfo.size;
  Size      controlSize  = renderInfo.controlSize;
  float     wrapGap      = renderInfo.autoScrollWrapGap;
  PixelData data         = renderInfo.autoScrollPixelData;
  Texture   texture      = Texture::New(Dali::TextureType::TEXTURE_2D, data.GetPixelFormat(), data.GetWidth(), data.GetHeight());

  if(DALI_UNLIKELY(Dali::Integration::IsGpuMemoryProfileEnabled()))
  {
    {
      std::string text;
      mController->GetText(text);
      Dali::Integration::TextureUploadWithContent(texture, data, ToDaliString(std::move(text)), Dali::Integration::TextureContextTypeHint::TEXT_SCROLL);
    }
  }
  else
  {
    texture.Upload(data);
  }

  TextureSet textureSet = TextureSet::New();
  textureSet.SetTexture(0u, texture);

  // Filter mode needs to be set to linear to produce better quality while scaling.
  Sampler sampler = Sampler::New();
  sampler.SetFilterMode(FilterMode::LINEAR, FilterMode::LINEAR);

  bool isHorizontal = mTextScroller->GetDirection() == DevelText::AutoScroll::HORIZONTAL;
  if(isHorizontal)
  {
    sampler.SetWrapMode(Dali::WrapMode::DEFAULT, Dali::WrapMode::REPEAT, Dali::WrapMode::DEFAULT); // Wrap the texture in the x direction
  }
  else
  {
    sampler.SetWrapMode(Dali::WrapMode::DEFAULT, Dali::WrapMode::DEFAULT, Dali::WrapMode::REPEAT); // Wrap the texture in the y direction
  }
  textureSet.SetSampler(0u, sampler);

  // Set parameters for scrolling
  Renderer renderer = static_cast<Internal::Visual::Base&>(GetImplementation(mVisual)).GetRenderer();
  mTextScroller->SetParameters(Self(), renderer, textureSet, controlSize, verifiedSize, wrapGap, renderInfo.isTextDirectionRTL, mController->GetHorizontalAlignment(), mController->GetVerticalAlignment(), true);
}

void TextLabel::ScrollingFinished()
{
  // Pure Virtual from TextScroller Interface
  DALI_LOG_INFO(gLogFilter, Debug::General, "TextLabel::ScrollingFinished\n");
  mController->SetAutoScrollEnabled(false);
  mIsAsyncRenderNeeded = true;
  RequestTextRelayout();
}

void TextLabel::AsyncTextFitChanged(float pointSize)
{
  // Pure Virtual from AsyncTextInterface
  DALI_LOG_INFO(gLogFilter, Debug::General, "TextLabel::AsyncTextFitChanged pointSize : %f\n", pointSize);
  if(mController->IsTextFitEnabled())
  {
    mController->SetTextFitPointSize(pointSize);
    EmitTextFitChangedSignal();
  }
}

void TextLabel::AsyncSizeComputed(Text::AsyncTextRenderInfo renderInfo)
{
  switch(renderInfo.requestType)
  {
    case Async::COMPUTE_NATURAL_SIZE:
    {
      DALI_LOG_RELEASE_INFO("Natural size : %f, %f, line count : %d [%p]\n", renderInfo.renderedSize.width, renderInfo.renderedSize.height, renderInfo.lineCount, static_cast<void*>(mController.Get()));
      mAsyncLineCount = renderInfo.lineCount;
      EmitAsyncNaturalSizeComputedSignal(renderInfo.renderedSize.width, renderInfo.renderedSize.height);
      break;
    }
    case Async::COMPUTE_HEIGHT_FOR_WIDTH:
    {
      DALI_LOG_RELEASE_INFO("Height for width : %f, %f, line count : %d [%p]\n", renderInfo.renderedSize.width, renderInfo.renderedSize.height, renderInfo.lineCount, static_cast<void*>(mController.Get()));
      mAsyncLineCount = renderInfo.lineCount;
      EmitAsyncHeightForWidthComputedSignal(renderInfo.renderedSize.width, renderInfo.renderedSize.height);
      break;
    }
    default:
    {
      DALI_LOG_ERROR("Unexpected request type recieved : %d\n", renderInfo.requestType);
      break;
    }
  }
}

void TextLabel::AsyncLoadComplete(Text::AsyncTextRenderInfo renderInfo)
{
  // Pure Virtual from AsyncTextInterface
  DALI_LOG_RELEASE_INFO("Rendered size : %f, %f, line count : %d [%p]\n", renderInfo.renderedSize.width, renderInfo.renderedSize.height, renderInfo.lineCount, static_cast<void*>(mController.Get()));

  // To avoid flickering issues, enable/disable the background visual when async load is completed.
  EnableControlBackground(!mController->IsTextCutout());

  Actor self = Self();

  Extents padding;
  GetExtents(self.GetProperty(Toolkit::Control::Property::PADDING), padding);

  if(mIsManualRender)
  {
    mIsManualRender   = false;
    mIsManualRendered = true;
  }

  mManualRendered = renderInfo.manualRendered;
  mAsyncLineCount = renderInfo.lineCount;

  if(renderInfo.isCutout)
  {
    EmitAsyncTextRenderedSignal(renderInfo.renderedSize.width, renderInfo.renderedSize.height);
  }
  else
  {
    EmitAsyncTextRenderedSignal(renderInfo.renderedSize.width + (padding.start + padding.end), renderInfo.renderedSize.height + (padding.top + padding.bottom));
  }
}

void TextLabel::OnControlEffectiveVisibilityChanged(Actor actor, bool visible)
{
  mIsVisible            = visible;
  mIsVisibleInitialized = true;

  if(visible)
  {
    mIsAsyncRenderNeeded = true;

    if(mController->GetRenderMode() == DevelTextLabel::Render::ASYNC_AUTO ||
       mController->GetRenderMode() == DevelTextLabel::Render::ASYNC_MANUAL)
    {
      RequestTextRelayout();
    }
  }
  else
  {
    mIsSizeChanged    = false;
    mIsManualRender   = false;
    mIsManualRendered = false;
  }
  SetAutoScrollVisible(visible);
}

void TextLabel::OnLayoutDirectionChanged(Actor actor, LayoutDirection::Type type)
{
  mController->ChangedLayoutDirection();
}

void TextLabel::OnLocaleChanged(std::string locale)
{
  mLocale = locale;
  mController->ResetFontAndStyleData();
}

std::string TextLabel::GetLocale()
{
  return mLocale;
}

void TextLabel::EmitTextFitChangedSignal()
{
  Dali::Toolkit::TextLabel handle(GetOwner());
  mTextFitChangedSignal.Emit(handle);
}

void TextLabel::EmitAsyncTextRenderedSignal(float width, float height)
{
  Dali::Toolkit::TextLabel handle(GetOwner());
  mAsyncTextRenderedSignal.Emit(handle, width, height);
}

void TextLabel::EmitAsyncNaturalSizeComputedSignal(float width, float height)
{
  Dali::Toolkit::TextLabel handle(GetOwner());
  Extents                  padding;
  GetExtents(Self().GetProperty(Toolkit::Control::Property::PADDING), padding);
  mAsyncNaturalSizeComputedSignal.Emit(handle, width + (padding.start + padding.end), height + (padding.top + padding.bottom));
}

void TextLabel::EmitAsyncHeightForWidthComputedSignal(float width, float height)
{
  Dali::Toolkit::TextLabel handle(GetOwner());
  Extents                  padding;
  GetExtents(Self().GetProperty(Toolkit::Control::Property::PADDING), padding);
  mAsyncHeightForWidthComputedSignal.Emit(handle, width, height + (padding.top + padding.bottom));
}

void TextLabel::OnAccessibilityStatusChanged()
{
  CommonTextUtils::SynchronizeTextAnchorsInParent(Self(), mController, mAnchorActors);
}

TextLabel::TextLabel(ControlBehaviour additionalBehaviour)
: ControlImpl(ControlBehaviour(CONTROL_BEHAVIOUR_DEFAULT | additionalBehaviour)),
  mLocale(std::string()),
  mSize(),
  mTouchPosition(),
  mLastEllipsisMode(DevelText::Ellipsize::TRUNCATE),
  mRenderingBackend(DEFAULT_RENDERING_BACKEND),
  mAsyncLineCount(0),
  mTextColorAnimatedCount(0),
  mTextUpdateNeeded(false),
  mLastAutoScrollEnabled(false),
  mControlBackgroundEnabled(true),
  mIsAsyncRenderNeeded(false),
  mIsSizeChanged(false),
  mIsManualRender(false),
  mIsManualRendered(false),
  mManualRendered(false),
  mIsIntercepted(false),
  mIsHasAnchors(false),
  mIsVisible(false),
  mIsVisibleInitialized(false)
{
  mLocale = Integration::LocaleContext::GetLocaleName();
}

TextLabel::~TextLabel()
{
  // This prevents access to the async text interface until the visual is actually destroyed.
  TextVisual::SetAsyncTextInterface(mVisual, nullptr);
  DiscardTextLabelVisual(mVisual);
}

Vector<Vector2> TextLabel::GetTextSize(const uint32_t startIndex, const uint32_t endIndex) const
{
  return mController->GetTextSize(startIndex, endIndex);
}

Vector<Vector2> TextLabel::GetTextPosition(const uint32_t startIndex, const uint32_t endIndex) const
{
  return mController->GetTextPosition(startIndex, endIndex);
}

Bounds TextLabel::GetLineBoundingRectangle(const uint32_t lineIndex) const
{
  return mController->GetLineBoundingRectangle(lineIndex);
}

Bounds TextLabel::GetCharacterBoundingRectangle(const uint32_t charIndex) const
{
  return mController->GetCharacterBoundingRectangle(charIndex);
}

int TextLabel::GetCharacterIndexAtPosition(float visualX, float visualY) const
{
  return mController->GetCharacterIndexAtPosition(visualX, visualY);
}

Bounds TextLabel::GetTextBoundingRectangle(uint32_t startIndex, uint32_t endIndex) const
{
  return mController->GetTextBoundingRectangle(startIndex, endIndex);
}

void TextLabel::SetSpannedText(const Text::Spanned& spannedText)
{
  mController->SetSpannedText(spannedText);
}

void TextLabel::SetTextFitArray(const bool enable, std::vector<Toolkit::DevelTextLabel::FitOption>& fitOptions)
{
  if(!enable)
  {
    // If TextFitArray is disabled, MinLineSize shoud be restored to its original size.
    mController->SetDefaultLineSize(mController->GetCurrentLineSize());
  }
  mController->SetTextFitArrayEnabled(enable);
  mController->SetTextFitArray(fitOptions);

  RequestTextRelayout();
  mIsAsyncRenderNeeded = true;
}

std::vector<Toolkit::DevelTextLabel::FitOption>& TextLabel::GetTextFitArray()
{
  return mController->GetTextFitArray();
}

bool TextLabel::IsTextFitArrayEnabled() const
{
  return mController->IsTextFitArrayEnabled();
}

void TextLabel::SetRemoveFrontInset(bool remove)
{
  mController->SetRemoveFrontInset(remove);
}

bool TextLabel::IsRemoveFrontInset() const
{
  return mController->IsRemoveFrontInset();
}

void TextLabel::SetRemoveBackInset(bool remove)
{
  mController->SetRemoveBackInset(remove);
}

bool TextLabel::IsRemoveBackInset() const
{
  return mController->IsRemoveBackInset();
}

void TextLabel::EnableControlBackground(const bool enable)
{
  // Avoid function calls if there is no change.
  if(!DevelControl::GetVisual(*this, Toolkit::Control::Property::BACKGROUND))
  {
    return;
  }

  if(mControlBackgroundEnabled != enable)
  {
    mControlBackgroundEnabled = enable;
    DevelControl::EnableVisual(*this, Toolkit::Control::Property::BACKGROUND, enable);
  }
}

int TextLabel::GetLineCount(float width)
{
  return mController->GetLineCount(width);
}

void TextLabel::RequestAsyncNaturalSize()
{
  Actor                       self = Self();
  Extents                     padding;
  Size                        contentSize     = Size::ZERO;
  Dali::LayoutDirection::Type layoutDirection = mController->GetLayoutDirection(self);

  AsyncTextParameters parameters = GetAsyncTextParameters(Async::COMPUTE_NATURAL_SIZE, contentSize, padding, layoutDirection);
  TextVisual::RequestAsyncSizeComputation(mVisual, parameters);
}

void TextLabel::RequestAsyncHeightForWidth(float width)
{
  Actor                       self = Self();
  Extents                     padding;
  Size                        contentSize(width, 0.0f);
  Dali::LayoutDirection::Type layoutDirection = mController->GetLayoutDirection(self);

  AsyncTextParameters parameters = GetAsyncTextParameters(Async::COMPUTE_HEIGHT_FOR_WIDTH, contentSize, padding, layoutDirection);
  TextVisual::RequestAsyncSizeComputation(mVisual, parameters);
}

void TextLabel::RequestAsyncRenderWithFixedSize(float width, float height)
{
  DALI_LOG_RELEASE_INFO("Request size : %f, %f [%p]\n", width, height, static_cast<void*>(mController.Get()));

  if(mController->GetRenderMode() == DevelTextLabel::Render::SYNC)
  {
    DALI_LOG_DEBUG_INFO("Render mode is sync, return\n");
    return;
  }

  Actor   self = Self();
  Extents padding;
  GetExtents(self.GetProperty(Toolkit::Control::Property::PADDING), padding);

  float contentWidth  = Max(width - (padding.start + padding.end), 0.0f);
  float contentHeight = Max(height - (padding.top + padding.bottom), 0.0f);
  Size  contentSize(contentWidth, contentHeight);

  Dali::LayoutDirection::Type layoutDirection = mController->GetLayoutDirection(self);
  if(Dali::LayoutDirection::RIGHT_TO_LEFT == layoutDirection)
  {
    std::swap(padding.start, padding.end);
  }

  AsyncTextParameters parameters = GetAsyncTextParameters(Async::RENDER_FIXED_SIZE, contentSize, padding, layoutDirection);
  parameters.manualRender        = true;

  mIsManualRender      = TextVisual::UpdateAsyncRenderer(mVisual, parameters);
  mTextUpdateNeeded    = false;
  mIsAsyncRenderNeeded = false;
}

void TextLabel::RequestAsyncRenderWithFixedWidth(float width, float heightConstraint)
{
  DALI_LOG_RELEASE_INFO("Request width : %f, height constraint : %f [%p]\n", width, heightConstraint, static_cast<void*>(mController.Get()));

  if(mController->GetRenderMode() == DevelTextLabel::Render::SYNC)
  {
    DALI_LOG_DEBUG_INFO("Render mode is sync, return\n");
    return;
  }

  Actor   self = Self();
  Extents padding;
  GetExtents(self.GetProperty(Toolkit::Control::Property::PADDING), padding);

  float contentWidth            = Max(width - (padding.start + padding.end), 0.0f);
  float contentHeightConstraint = Max(heightConstraint - (padding.top + padding.bottom), 0.0f);
  Size  contentSize(contentWidth, contentHeightConstraint);

  Dali::LayoutDirection::Type layoutDirection = mController->GetLayoutDirection(self);
  if(Dali::LayoutDirection::RIGHT_TO_LEFT == layoutDirection)
  {
    std::swap(padding.start, padding.end);
  }

  AsyncTextParameters parameters = GetAsyncTextParameters(Async::RENDER_FIXED_WIDTH, contentSize, padding, layoutDirection);
  parameters.manualRender        = true;

  mIsManualRender      = TextVisual::UpdateAsyncRenderer(mVisual, parameters);
  mTextUpdateNeeded    = false;
  mIsAsyncRenderNeeded = false;
}

void TextLabel::RequestAsyncRenderWithFixedHeight(float widthConstraint, float height)
{
  DALI_LOG_RELEASE_INFO("Request width constraint : %f, height : %f [%p]\n", widthConstraint, height, static_cast<void*>(mController.Get()));

  if(mController->GetRenderMode() == DevelTextLabel::Render::SYNC)
  {
    DALI_LOG_DEBUG_INFO("Render mode is sync, return\n");
    return;
  }

  Actor   self = Self();
  Extents padding;
  GetExtents(self.GetProperty(Toolkit::Control::Property::PADDING), padding);

  float contentWidthConstraint = Max(widthConstraint - (padding.start + padding.end), 0.0f);
  float contentHeight          = Max(height - (padding.top + padding.bottom), 0.0f);
  Size  contentSize(contentWidthConstraint, contentHeight);

  Dali::LayoutDirection::Type layoutDirection = mController->GetLayoutDirection(self);
  if(Dali::LayoutDirection::RIGHT_TO_LEFT == layoutDirection)
  {
    std::swap(padding.start, padding.end);
  }

  AsyncTextParameters parameters = GetAsyncTextParameters(Async::RENDER_FIXED_HEIGHT, contentSize, padding, layoutDirection);
  parameters.manualRender        = true;

  mIsManualRender      = TextVisual::UpdateAsyncRenderer(mVisual, parameters);
  mTextUpdateNeeded    = false;
  mIsAsyncRenderNeeded = false;
}

void TextLabel::RequestAsyncRenderWithConstraint(float widthConstraint, float heightConstraint)
{
  DALI_LOG_RELEASE_INFO("Request constraint : %f, %f [%p]\n", widthConstraint, heightConstraint, static_cast<void*>(mController.Get()));

  if(mController->GetRenderMode() == DevelTextLabel::Render::SYNC)
  {
    DALI_LOG_DEBUG_INFO("Render mode is sync, return\n");
    return;
  }

  Actor   self = Self();
  Extents padding;
  GetExtents(self.GetProperty(Toolkit::Control::Property::PADDING), padding);

  float contentWidthConstraint  = Max(widthConstraint - (padding.start + padding.end), 0.0f);
  float contentHeightConstraint = Max(heightConstraint - (padding.top + padding.bottom), 0.0f);
  Size  contentSize(contentWidthConstraint, contentHeightConstraint);

  Dali::LayoutDirection::Type layoutDirection = mController->GetLayoutDirection(self);
  if(Dali::LayoutDirection::RIGHT_TO_LEFT == layoutDirection)
  {
    std::swap(padding.start, padding.end);
  }

  AsyncTextParameters parameters = GetAsyncTextParameters(Async::RENDER_CONSTRAINT, contentSize, padding, layoutDirection);
  parameters.manualRender        = true;

  mIsManualRender      = TextVisual::UpdateAsyncRenderer(mVisual, parameters);
  mTextUpdateNeeded    = false;
  mIsAsyncRenderNeeded = false;
}

Dali::Property::Index TextLabel::RegisterFontVariationProperty(std::string tag)
{
  if(tag.length() != 4) // Variable tag must be 4-length string.
  {
    DALI_LOG_ERROR("Font Variation Register Failed. The length of tag is not 4.\n");
    return Property::INVALID_INDEX;
  }

  Actor self = Self();

  Property::Map variationsMap;
  mController->GetVariationsMap(variationsMap);

  float variationValue = 0.f;
  auto  tagPtr         = variationsMap.Find(ToDaliStringView(tag));

  if(tagPtr)
  {
    tagPtr->Get(variationValue);
  }

  Dali::Property::Index index = self.RegisterProperty(tag.data(), variationValue);
  if(mVariationIndexMap.find(index) == mVariationIndexMap.end())
  {
    PropertyNotification customFontVariationNotification = self.AddPropertyNotification(index, StepCondition(1.0f));
    // TODO: Make step value customizable by user.
    customFontVariationNotification.NotifySignal().Connect(this, &TextLabel::OnVariationPropertyNotify);

    mVariationIndexMap[index] = tag;
    // TODO: Make UnregisterProperty() to remove tag from mVariationIndexMap.
  }

  return index;
}

void TextLabel::OnVariationPropertyNotify(PropertyNotification source)
{
  Property::Map map;
  mController->GetVariationsMap(map);

  for(auto& [index, tag] : mVariationIndexMap)
  {
    if(Self().DoesCustomPropertyExist(index))
    {
      float floatVal = 0.f;
      Self().GetCurrentProperty(index).Get(floatVal);
      map[ToDaliStringView(tag)] = std::round(floatVal);
    }
  }

  // Full Variation Update.
  mController->SetVariationsMap(map);
  mIsAsyncRenderNeeded = true;
}

void TextLabel::SetMaskEffect(Toolkit::Control control)
{
  RemoveMaskEffect();

  Actor            self        = Self();
  Toolkit::Control selfControl = Toolkit::Control::DownCast(self);

  // Add control to this component
  self.Add(control);
  mMaskControl = control;

  MaskEffect maskEffect = MaskEffect::New(control);
  GetImplementation(maskEffect).SetReverseMaskDirection(true);
  selfControl.SetRenderEffect(maskEffect);
}

void TextLabel::RemoveMaskEffect()
{
  Actor            self        = Self();
  Toolkit::Control selfControl = Toolkit::Control::DownCast(self);

  Toolkit::Control control = mMaskControl.GetHandle();
  if(control)
  {
    self.Remove(control);
  }
  mMaskControl.Reset();
  selfControl.ClearRenderEffect();
}

void TextLabel::RequestUpdateManually()
{
  std::string text;
  mController->GetRawText(text);
  UpdateText(text);
  if(mTextUpdateNeeded)
  {
    RequestTextRelayout();
    mIsAsyncRenderNeeded = true;
  }
}

std::pair<std::string, bool> TextLabel::TextLabelAccessible::GetNameRaw() const
{
  return {GetWholeText(), false};
}

Property::Index TextLabel::TextLabelAccessible::GetNamePropertyIndex()
{
  return Toolkit::TextLabel::Property::TEXT;
}

const std::vector<Toolkit::TextAnchor>& TextLabel::TextLabelAccessible::GetTextAnchors() const
{
  auto self = Toolkit::TextLabel::DownCast(Self());

  return Toolkit::GetImpl(self).mAnchorActors;
}

Toolkit::Text::ControllerPtr TextLabel::TextLabelAccessible::GetTextController() const
{
  auto self = Toolkit::TextLabel::DownCast(Self());

  return Toolkit::GetImpl(self).GetTextController();
}

} // namespace Internal

} // namespace Toolkit

} //namespace DALI_NAMESPACE
