#ifndef DALI_SCRIPT_TREE_NODE_H
#define DALI_SCRIPT_TREE_NODE_H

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
#include <dali-toolkit/public-api/dali-toolkit-common.h>
#include <cstdint>
#include <iterator>
#include <string>
#include <utility> // pair

namespace DALI_NAMESPACE
{
namespace Toolkit
{
namespace Internal DALI_INTERNAL
{
class TreeNodeManipulator;

} //namespace Internal DALI_INTERNAL

/*
 * TreeNode describes a tree of nodes.
 * TreeNode does not own its string data which is held by a container eg JsonParser
 * Modification operations should be done through a container.
 */
class DALI_TOOLKIT_API TreeNode
{
public:
  /*
   * enum typedef describing the node type
   */
  enum NodeType
  {
    IS_NULL,
    OBJECT,
    ARRAY,
    STRING,
    INTEGER,
    FLOAT,
    BOOLEAN
  };

  /*
   * Non virtual destructor; this class should not be inherited from.
   */
  ~TreeNode();

  typedef std::pair<const char*, const TreeNode&> KeyNodePair;

  /*
   * Iterator to iterate through children
   */
  class DALI_TOOLKIT_API ConstIterator
  {
  public:
    typedef KeyNodePair               value_type;
    typedef KeyNodePair*              pointer;
    typedef const KeyNodePair*        const_pointer;
    typedef KeyNodePair&              reference;
    typedef const KeyNodePair&        const_reference;
    typedef size_t                    size_type;
    typedef std::ptrdiff_t            difference_type;
    typedef std::forward_iterator_tag iterator_category;

    /*
     * constructor
     */
    explicit ConstIterator(TreeNode* v);

    /*
     * pre increment
     */
    ConstIterator& operator++();

    /*
     * post increment
     */
    ConstIterator operator++(int);

    /*
     * != test
     */
    bool operator!=(const ConstIterator& rhs) const;

    /*
     * pointer semantics
     */
    KeyNodePair operator*();

  private:
    TreeNode* mNode;
  };

  /*
   * Iterate begin() over the nodes children
   * @return a const interator
   */
  ConstIterator CBegin() const;

  /*
   * Iterate end()
   * @return a const interator
   */
  ConstIterator CEnd() const;

  /*
   * Size (number of children)
   * @return The number of children
   */
  size_t Size() const;

  /*
   * Count (the number of children of a sub child node)
   * @param childName The name of the child to find
   * @return the number of children in the found child
   */
  size_t Count(std::string_view childName) const;

  /*
   * Get the nodes name
   * @return The nodes name
   */
  const char* GetName() const;

  /*
   * Gets the nodes type
   * @return The nodes type
   */
  NodeType GetType() const;

  /*
   * Gets the nodes string value
   * Only valid if the type == TreeNode::STRING
   * @return The string value
   */
  const char* GetString() const;

  /*
   * Gets the nodes float value
   * Only valid if the type == TreeNode::FLOAT
   * @return The float value
   */
  float GetFloat() const;

  /*
   * Gets the nodes integer value
   * Only valid if the type == TreeNode::INTEGER
   * Positive JSON integers above INT_MAX and up to UINT32_MAX retain their
   * 32-bit pattern. Cast the result to uint32_t to recover the original value.
   * @return The integer value
   */
  int32_t GetInteger() const;

  /*
   * Gets the nodes boolean value
   * Only valid if the type == TreeNode::BOOLEAN
   * @return The boolean value
   */
  bool GetBoolean() const;

  /*
   * Gets the substituion flag
   * Only valid if the type == TreeNode::STRING
   * @return The substitution flag
   */
  bool HasSubstitution() const;

  /*
   * Gets a child of the node (using case sensitive matching)
   * @param name The name of the child.
   * @return The child if found, else NULL
   */
  const TreeNode* GetChild(std::string_view name) const;

  /*
   * Gets a child of the node (using case insensitive matching)
   * @param name The name of the child in lower case
   * @return The child if found, else NULL
   */
  const TreeNode* GetChildIgnoreCase(std::string_view name) const;

  /*
   * Recursively search for a child of the node
   * @param name The name of the child
   * @return The child if found, else NULL
   */
  const TreeNode* Find(std::string_view name) const;

private:
  friend class Internal::TreeNodeManipulator;

  /*
   * Constructor
   */
  DALI_INTERNAL TreeNode();

  // non copyable or assignable
  DALI_INTERNAL           TreeNode(TreeNode&);
  DALI_INTERNAL TreeNode& operator=(const TreeNode&);

  const char* mName; ///< The nodes name (if any)

  TreeNode* mParent;      ///< The nodes parent
  TreeNode* mNextSibling; ///< The nodes next sibling
  TreeNode* mFirstChild;  ///< The nodes first child
  TreeNode* mLastChild;   ///< The nodes last child

  union
  {
    const char* mStringValue; ///< The node string value
    int32_t     mIntValue;    ///< The node integer value
    float       mFloatValue;  ///< The node float value
  };

  NodeType mType;        ///< The nodes type
  bool     mSubstituion; ///< String substitution flag
};

} // namespace Toolkit

} //namespace DALI_NAMESPACE

#endif // DALI_SCRIPT_TREE_NODE_H
