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
#include <dali-test-suite-utils.h>
#include <cstdint>
#include <stdexcept>

// INTERNAL INCLUDES
#include <dali-scene3d/internal/loader/json-reader.h>

using namespace Dali;

int UtcDaliJsonReaderValidateThrow(void)
{
  json::Document document;
  DALI_TEST_CHECK(document.Parse("{\"items\": [1, 2]}"));
  const json::Node& array = *document.GetRoot()->GetChild("items");
  DALI_TEST_THROWS(json::Validate(array, json::Node::OBJECT), std::runtime_error);
  json::Validate(array, json::Node::ARRAY);

  END_TEST;
}

int UtcDaliJsonReaderFindObjectChild(void)
{
  json::Document document;
  DALI_TEST_CHECK(document.Parse("{\"fudgeFactor\": 5.2}"));
  const json::Node& object = *document.GetRoot();

  DALI_TEST_EQUAL(json::FindObjectChild("fudgeFactor", object), object.GetChild("fudgeFactor"));
  DALI_TEST_EQUAL(json::FindObjectChild("fudgeFactory", object), static_cast<const json::Node*>(nullptr));

  END_TEST;
}

int UtcDaliJsonReaderUnsignedNumber(void)
{
  struct Item
  {
    uint32_t index{0u};
  };

  json::Document document;
  DALI_TEST_CHECK(document.Parse("{\"index\": 4294967295}"));
  const json::Node& integer = *document.GetRoot()->GetChild("index");
  DALI_TEST_EQUAL(json::Read::Number<uint32_t>(integer), 4294967295u);

  json::Reader<Item> reader;
  reader.Register(*json::MakeProperty("index", json::Read::Number<uint32_t>, &Item::index));
  Item item;
  reader.Read(*document.GetRoot(), item);
  DALI_TEST_EQUAL(item.index, 4294967295u);

  END_TEST;
}
