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

#include <dali-toolkit-test-suite-utils.h>
#include <dali-toolkit/internal/text/rendering/atlas/atlas-glyph-manager-impl.h>
#include <dali/integration-api/adaptor-framework/adaptor.h>

using namespace Dali;
using namespace Dali::Toolkit;

int UtcDaliAtlasGlyphManagerFullClearEmbeddedItemP(void)
{
  ToolkitTestApplication                               application;
  auto                                                 client  = TextAbstraction::FontClient::Get();
  auto                                                 manager = Toolkit::Internal::AtlasGlyphManager::New();
  manager->SetNewAtlasSize(128u, 128u, 32u, 32u);
  TextAbstraction::FontClient::EmbeddedItemDescription item{};
  item.width = item.height = 8u;
  Pixel::Format   format;
  auto            index  = client.CreateEmbeddedItem(item, format);
  auto            bitmap = client.CreateBitmap(0u, index, 0);
  Text::GlyphInfo glyph{};
  glyph.index = index;
  AtlasGlyphManager::GlyphStyle style;
  AtlasManager::AtlasSlot       oldSlot{}, found{};
  manager->Add(glyph, style, bitmap, oldSlot);
  DALI_TEST_CHECK(manager->IsCached(0u, index, style, found));
  auto texture = manager->GetTextures(oldSlot.mAtlasId).GetTexture(0u);

  client.ClearCache();
  item.width = item.height = 16u;
  auto reusedIndex         = client.CreateEmbeddedItem(item, format);
  auto replacement         = client.CreateBitmap(0u, reusedIndex, 0);
  DALI_TEST_EQUALS(reusedIndex, index, TEST_LOCATION);
  DALI_TEST_EQUALS(bitmap.GetWidth(), 8u, TEST_LOCATION);
  DALI_TEST_EQUALS(replacement.GetWidth(), 16u, TEST_LOCATION);
  DALI_TEST_CHECK(!manager->IsCached(0u, reusedIndex, style, found));
  DALI_TEST_EQUALS(manager->GetTextures(oldSlot.mAtlasId).GetTexture(0u), texture, TEST_LOCATION);

  AtlasManager::AtlasSlot newSlot{};
  manager->Add(glyph, style, replacement, newSlot);
  DALI_TEST_CHECK(newSlot.mImageId != oldSlot.mImageId);
  DALI_TEST_EQUALS(manager->GetMetrics().mGlyphCount, 2u, TEST_LOCATION);
  manager->AdjustReferenceCount(0u, oldSlot.mImageId, -1);
  DALI_TEST_EQUALS(manager->GetMetrics().mGlyphCount, 1u, TEST_LOCATION);
  DALI_TEST_CHECK(manager->IsCached(0u, reusedIndex, style, found));
  DALI_TEST_EQUALS(found.mImageId, newSlot.mImageId, TEST_LOCATION);
  client.ClearCache();
  DALI_TEST_CHECK(!manager->IsCached(0u, reusedIndex, style, found));
  manager->AdjustReferenceCount(0u, newSlot.mImageId, -1);
  DALI_TEST_EQUALS(manager->GetMetrics().mGlyphCount, 0u, TEST_LOCATION);
  END_TEST;
}

int UtcDaliAtlasGlyphManagerLocaleAndIndependentClientP(void)
{
  ToolkitTestApplication application;
  auto                   manager = Toolkit::Internal::AtlasGlyphManager::New();
  manager->EnsureLocaleChangedConnection();
  auto                                                 client = TextAbstraction::FontClient::Get();
  TextAbstraction::FontClient::EmbeddedItemDescription item{};
  item.width = item.height = 8u;
  Pixel::Format   format;
  Text::GlyphInfo glyph{};
  glyph.index                          = client.CreateEmbeddedItem(item, format);
  auto                          bitmap = client.CreateBitmap(0u, glyph.index, 0);
  AtlasGlyphManager::GlyphStyle style;
  for(const char* locale : {"ko_KR", "en_US", "ar_SA"})
  {
    AtlasManager::AtlasSlot slot{}, found{};
    manager->Add(glyph, style, bitmap, slot);
    TextAbstraction::FontClient::New().ClearCache();
    DALI_TEST_CHECK(manager->IsCached(0u, glyph.index, style, found));
    Adaptor::Get().LocaleChangedSignal().Emit(locale);
    DALI_TEST_CHECK(!manager->IsCached(0u, glyph.index, style, found));
    DALI_TEST_EQUALS(manager->GetMetrics().mGlyphCount, 1u, TEST_LOCATION);
    // A Full Clear following LocaleChanged must still leave the old image releasable.
    client.ClearCache();
    manager->AdjustReferenceCount(0u, slot.mImageId, -1);
    DALI_TEST_EQUALS(manager->GetMetrics().mGlyphCount, 0u, TEST_LOCATION);
  }
  END_TEST;
}

int UtcDaliAtlasGlyphManagerFullClearConnectionLifetimeP(void)
{
  ToolkitTestApplication application;
  auto                   client             = TextAbstraction::FontClient::Get();
  auto&                  signal             = client.FontCacheClearedSignal();
  auto                   initialConnections = signal.GetConnectionCount();
  for(unsigned i = 0u; i < 3u; ++i)
  {
    {
      auto manager = Toolkit::Internal::AtlasGlyphManager::New();
      DALI_TEST_EQUALS(signal.GetConnectionCount(), initialConnections + 1u, TEST_LOCATION);
      manager->EnsureLocaleChangedConnection();
      manager->EnsureLocaleChangedConnection();
      client.ClearCache();
    }
    DALI_TEST_EQUALS(signal.GetConnectionCount(), initialConnections, TEST_LOCATION);
    client.ClearCache();
  }
  auto manager     = AtlasGlyphManager::Get();
  auto connections = signal.GetConnectionCount();
  for(unsigned i = 0u; i < 3u; ++i)
  {
    DALI_TEST_CHECK(AtlasGlyphManager::Get() == manager);
    client.ClearCache();
  }
  DALI_TEST_EQUALS(signal.GetConnectionCount(), connections, TEST_LOCATION);
  END_TEST;
}
