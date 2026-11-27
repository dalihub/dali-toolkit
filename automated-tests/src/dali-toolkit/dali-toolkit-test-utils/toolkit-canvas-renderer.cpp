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

#include <dali/integration-api/texture-integ.h>
#include <dali/public-api/adaptor-framework/canvas-renderer/canvas-renderer-drawable.h>
#include <dali/public-api/adaptor-framework/canvas-renderer/canvas-renderer.h>
#include <dali/public-api/object/base-object.h>
#include <dali/public-api/rendering/renderer.h>
#include <sys/stat.h>
#include <toolkit-event-thread-callback.h>
#include <toolkit-test-application.h>

#include <atomic>
#include <cstring>
#include <memory>
#include <set>

namespace
{
std::atomic_uint32_t gRasterizeCalledCount = 0u;
std::atomic_uint32_t gRasterizeResult      = true; ///< Default rasterization result as success
} // namespace
namespace DALI_NAMESPACE
{
namespace Internal
{
namespace Adaptor
{
class CanvasRenderer : public Dali::BaseObject
{
public:
  CanvasRenderer(const Vector2& size)
  : mDrawableSet(),
    mTexture(Dali::Texture::New(Dali::TextureType::TEXTURE_2D, Pixel::RGBA8888, size.width, size.height)),
    mSize(size),
    mViewBox(size)
  {
    // The real renderer rasterizes pre-multiplied colors and declares it on its texture.
    Dali::Integration::SetTextureAlphaPreMultiplied(mTexture, true);
  }

  ~CanvasRenderer()
  {
  }

  bool Commit()
  {
    return true;
  }

  bool IsCanvasChanged() const
  {
    return true;
  }

  Dali::Texture GetRasterizedTexture()
  {
    return mTexture;
  }

  bool Rasterize()
  {
    ++gRasterizeCalledCount;
    return gRasterizeResult;
  }

  bool AddDrawable(Dali::CanvasRenderer::Drawable& drawable)
  {
    if(!drawable)
    {
      return false;
    }
    if(mDrawableSet.find(drawable) != mDrawableSet.end())
    {
      return false;
    }
    mDrawableSet.insert(drawable);
    return true;
  }

  bool RemoveDrawable(Dali::CanvasRenderer::Drawable& drawable)
  {
    if(!drawable)
    {
      return false;
    }
    auto iter = mDrawableSet.find(drawable);
    if(iter == mDrawableSet.end())
    {
      return false;
    }
    mDrawableSet.erase(iter);
    return true;
  }

  bool RemoveAllDrawables()
  {
    if(mDrawableSet.empty())
    {
      return false;
    }
    mDrawableSet.clear();
    return true;
  }

  bool SetSize(Vector2 size)
  {
    mSize = size;
    // For negative test
    if(size.width == -999 && size.height == -999)
    {
      return false;
    }
    return true;
  }

  Vector2 GetSize() const
  {
    return Vector2(200, 200);
  }

  bool SetViewBox(const Vector2& viewBox)
  {
    mViewBox = viewBox;
    // For negative test
    if(viewBox.width == -999 && viewBox.height == -999)
    {
      return false;
    }
    return true;
  }

  const Vector2& GetViewBox() const
  {
    return mViewBox;
  }

public:
  std::set<Dali::CanvasRenderer::Drawable> mDrawableSet;
  Dali::Texture                            mTexture;
  Vector2                                  mSize;
  Vector2                                  mViewBox;
};

inline CanvasRenderer& GetImplementation(Dali::CanvasRenderer& renderer)
{
  DALI_ASSERT_ALWAYS(renderer && "CanvasRenderer handle is empty.");
  BaseObject& handle = renderer.GetBaseObject();
  return static_cast<Internal::Adaptor::CanvasRenderer&>(handle);
}

inline const CanvasRenderer& GetImplementation(const Dali::CanvasRenderer& renderer)
{
  DALI_ASSERT_ALWAYS(renderer && "CanvasRenderer handle is empty.");
  const BaseObject& handle = renderer.GetBaseObject();
  return static_cast<const Internal::Adaptor::CanvasRenderer&>(handle);
}

} // namespace Adaptor

} // namespace Internal

/********************************************************************************/
/*********************************  PUBLIC CLASS  *******************************/
/********************************************************************************/

CanvasRenderer CanvasRenderer::New(const Vector2& size)
{
  Internal::Adaptor::CanvasRenderer* imageRenderer = new Internal::Adaptor::CanvasRenderer(size);

  return CanvasRenderer(imageRenderer);
}

CanvasRenderer::CanvasRenderer()
{
}

CanvasRenderer::~CanvasRenderer()
{
}

CanvasRenderer::CanvasRenderer(Internal::Adaptor::CanvasRenderer* internal)
: BaseHandle(internal)
{
}

bool CanvasRenderer::Commit()
{
  return Internal::Adaptor::GetImplementation(*this).Commit();
}

bool CanvasRenderer::IsCanvasChanged() const
{
  return Internal::Adaptor::GetImplementation(*this).IsCanvasChanged();
}

bool CanvasRenderer::Rasterize()
{
  return Internal::Adaptor::GetImplementation(*this).Rasterize();
}

Dali::Texture CanvasRenderer::GetRasterizedTexture()
{
  return Internal::Adaptor::GetImplementation(*this).GetRasterizedTexture();
}

bool CanvasRenderer::AddDrawable(Dali::CanvasRenderer::Drawable drawable)
{
  return Internal::Adaptor::GetImplementation(*this).AddDrawable(drawable);
}

bool CanvasRenderer::RemoveDrawable(Dali::CanvasRenderer::Drawable drawable)
{
  return Internal::Adaptor::GetImplementation(*this).RemoveDrawable(drawable);
}

bool CanvasRenderer::RemoveAllDrawables()
{
  return Internal::Adaptor::GetImplementation(*this).RemoveAllDrawables();
}

bool CanvasRenderer::SetSize(const Vector2& size)
{
  return Internal::Adaptor::GetImplementation(*this).SetSize(size);
}

Vector2 CanvasRenderer::GetSize() const
{
  return Internal::Adaptor::GetImplementation(*this).GetSize();
}

bool CanvasRenderer::SetViewBox(const Vector2& viewBox)
{
  return Internal::Adaptor::GetImplementation(*this).SetViewBox(viewBox);
}

Vector2 CanvasRenderer::GetViewBox() const
{
  return Internal::Adaptor::GetImplementation(*this).GetViewBox();
}

} //namespace DALI_NAMESPACE

namespace Test::CanvasRenderer
{
void MarkRasterizationResult(bool result)
{
  gRasterizeResult.store(result ? 1u : 0u);
}

void ReduceRasterizationFlagCount()
{
  --gRasterizeCalledCount;
}

void ResetRasterizationFlag()
{
  gRasterizeCalledCount.store(0u);
}

bool IsRasterizationCalled()
{
  return gRasterizeCalledCount.load();
}
} // namespace Test::CanvasRenderer