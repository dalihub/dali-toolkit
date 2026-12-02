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

// FILE HEADER
#include <dali-toolkit/internal/text/markup-processor/markup-processor-anchor.h>

// EXTERNAL INCLUDES
#include <dali/public-api/common/dali-vector.h>
#include <memory.h>

// INTERNAL INCLUDES
#include <dali-toolkit/internal/text/anchor.h>
#include <dali-toolkit/internal/text/markup-processor/markup-processor-color.h>
#include <dali-toolkit/internal/text/markup-processor/markup-processor-helper-functions.h>
#include <dali-toolkit/internal/text/markup-processor/markup-processor-underline.h>
#include <dali-toolkit/internal/text/markup-tags-and-attributes.h>

namespace DALI_NAMESPACE
{
namespace Toolkit
{
namespace Text
{

void ProcessAnchorTag(const Tag&              tag,
                      Anchor&                 anchor,
                      ColorRun&               colorRun,
                      UnderlinedCharacterRun& underlinedCharacterRun)
{
  for(auto&& attribute : tag.attributes)
  {
    if(TokenComparison(MARKUP::ANCHOR_ATTRIBUTES::HREF, attribute.nameBuffer, attribute.nameLength))
    {
      Length hrefLength = attribute.valueLength + 1;
      auto*  href       = new char[hrefLength];
      memcpy(href, attribute.valueBuffer, attribute.valueLength);
      href[hrefLength - 1] = '\0';
      delete[] anchor.href;
      anchor.href = href;
      // The memory is freed when the font run is removed from the logical model.
    }
    else if(TokenComparison(MARKUP::ANCHOR_ATTRIBUTES::COLOR, attribute.nameBuffer, attribute.nameLength))
    {
      // The markup anchor color is set on the text and underline color runs.
      // This takes precedence over the anchor color property of the text-label.
      ProcessColor(attribute, colorRun);
      ProcessColorAttribute(attribute, underlinedCharacterRun);
      anchor.isMarkupColorSet = true;
    }
    else if(TokenComparison(MARKUP::ANCHOR_ATTRIBUTES::CLICKED_COLOR, attribute.nameBuffer, attribute.nameLength))
    {
      // The markup anchor clicked color is stored here.
      // This is later used when the anchor's click event occurs.
      ColorStringToVector4(attribute.valueBuffer, attribute.valueLength, anchor.markupClickedColor);
      anchor.isMarkupClickedColorSet = true;
    }
  }
}

} // namespace Text

} // namespace Toolkit

} //namespace DALI_NAMESPACE