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
#include <dali-scene3d/internal/loader/json-reader.h>

namespace json
{
void Validate(const Node& node, Node::NodeType type)
{
  if(node.GetType() != type)
  {
    throw std::runtime_error("Invalid JSON node type");
  }
}

const Node& Object(const Node& node)
{
  Validate(node, Node::OBJECT);
  return node;
}

const Node& Array(const Node& node)
{
  Validate(node, Node::ARRAY);
  return node;
}

const Node* FindObjectChild(const std::string& key, const Node& object)
{
  return Object(object).GetChild(key);
}

} // namespace json
