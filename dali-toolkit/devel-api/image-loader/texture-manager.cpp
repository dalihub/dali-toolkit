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
 */

// CLASS HEADER
#include <dali-toolkit/devel-api/image-loader/texture-manager.h>

// INTERNAL INCLUDES
#include <dali-toolkit/internal/visuals/visual-factory-impl.h>
#include <dali/integration-api/string-utils.h>
#include <dali/integration-api/texture-integ.h>

using Dali::Integration::ToDaliString;
using Dali::Integration::ToStdString;

namespace DALI_NAMESPACE
{
namespace Toolkit
{
namespace TextureManager
{
String AddTexture(Texture& texture, bool preMultiplied)
{
  TextureSet set = TextureSet::New();
  set.SetTexture(0u, texture);
  return AddTexture(set, preMultiplied);
}

String AddTexture(TextureSet& textureSet, bool preMultiplied)
{
  if(preMultiplied && textureSet && textureSet.GetTextureCount() > 0u)
  {
    // Visuals ask the image texture whether it is pre-multiplied, so the declaration is recorded on it.
    Texture texture = textureSet.GetTexture(0u);
    if(texture)
    {
      Dali::Integration::SetTextureAlphaPreMultiplied(texture, true);
    }
  }

  auto  visualFactory = Toolkit::VisualFactory::Get();
  auto& textureMgr    = GetImplementation(visualFactory).GetTextureManager();
  return ToDaliString(textureMgr.AddExternalTexture(textureSet));
}

TextureSet RemoveTexture(const String& textureUrl)
{
  auto  visualFactory = Toolkit::VisualFactory::Get();
  auto& textureMgr    = GetImplementation(visualFactory).GetTextureManager();
  return textureMgr.RemoveExternalTextureByUrl(ToStdString(textureUrl));
}

} // namespace TextureManager

} // namespace Toolkit

} //namespace DALI_NAMESPACE
