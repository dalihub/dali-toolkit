/*
 * Copyright (c) 2014 Samsung Electronics Co., Ltd.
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
#include <dali-toolkit/internal/builder/json-parser-state.h>

// EXTERNAL INCLUDES
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <locale>
#include <sstream>
#include <string>

namespace DALI_NAMESPACE
{
namespace Toolkit
{
namespace Internal
{
namespace
{
// true if character represent a digit
inline bool IsDigit(char c)
{
  return (c >= '0' && c <= '9');
}

// convert string to integer
bool StringToInteger(const char* first, const char* last, int32_t& out)
{
  bool negative = false;
  if(first != last)
  {
    if(*first == '-')
    {
      negative = true;
      ++first;
    }
    else if(*first == '+')
    {
      ++first;
    }
  }

  // json error for int without digit or starting with zero
  if(first == last || (0 == (*first - '0') && (first + 1 != last)))
  {
    return false;
  }

  uint32_t result = 0;
  for(; first != last && IsDigit(*first); ++first)
  {
    const uint32_t digit = static_cast<uint32_t>(*first - '0');
    const uint32_t limit = negative ? static_cast<uint32_t>(std::numeric_limits<int32_t>::max()) + 1u : std::numeric_limits<uint32_t>::max();
    if(result > (limit - digit) / 10u)
    {
      return false;
    }
    result = 10u * result + digit;
  }

  if(first != last)
  {
    return false;
  }

  if(negative)
  {
    out = result == static_cast<uint32_t>(std::numeric_limits<int32_t>::max()) + 1u ? std::numeric_limits<int32_t>::min() : -static_cast<int32_t>(result);
  }
  else
  {
    // Preserve the uint32_t bit pattern for callers that cast GetInteger() back to uint32_t.
    out = static_cast<int32_t>(result);
  }
  return true;
}

// convert hexadecimal string to unsigned integer
bool HexStringToUnsignedInteger(const char* first, const char* last, unsigned int& out)
{
  unsigned int result = 0;
  for(; first != last; ++first)
  {
    int digit;
    if(IsDigit(*first))
    {
      digit = *first - '0';
    }
    else if(*first >= 'a' && *first <= 'f')
    {
      digit = *first - 'a' + 10;
    }
    else if(*first >= 'A' && *first <= 'F')
    {
      digit = *first - 'A' + 10;
    }
    else
    {
      break;
    }
    result = 16 * result + digit;
  }
  out = result;

  if(first != last)
  {
    return false;
  }
  else
  {
    return true;
  }
}

// convert string to floating point
bool StringToFloat(const char* first, const char* last, float& out)
{
  const char* token = first;
  // sign
  float sign = 1;
  if(first != last)
  {
    if(*first == '-')
    {
      sign = -1;
      ++first;
    }
    else if(*first == '+')
    {
      ++first;
    }
  }

  // integer part
  float result = 0;
  for(; first != last && IsDigit(*first); ++first)
  {
    result = 10 * result + (*first - '0');
  }

  // fraction part
  if(first != last && *first == '.')
  {
    ++first;

    float inv_base = 0.1f;
    for(; first != last && IsDigit(*first); ++first)
    {
      result += (*first - '0') * inv_base;
      inv_base *= 0.1f;
    }
  }

  // result w\o exponent
  result *= sign;

  // exponent
  bool exponent_negative = false;
  int  exponent          = 0;
  if(first != last && (*first == 'e' || *first == 'E'))
  {
    ++first;

    if(first != last)
    {
      if(*first == '-')
      {
        exponent_negative = true;
        ++first;
      }
      else if(*first == '+')
      {
        ++first;
      }
    }

    if(first == last || !IsDigit(*first))
    {
      return false;
    }

    for(; first != last && IsDigit(*first); ++first)
    {
      const int      digit       = *first - '0';
      constexpr auto maxExponent = std::numeric_limits<int>::max();
      exponent                   = exponent > (maxExponent - digit) / 10 ? maxExponent : 10 * exponent + digit;
    }
  }

  if(first != last)
  {
    return false;
  }
  if(exponent > std::numeric_limits<float>::max_exponent10 || (exponent && !std::isfinite(result)))
  {
    // Convert the whole token when the intermediate float scale or significand would overflow.
    std::istringstream number(std::string(token, last));
    number.imbue(std::locale::classic());
    if(!(number >> result))
    {
      result = sign * std::numeric_limits<float>::infinity();
    }
  }
  else if(exponent)
  {
    float power_of_ten = 10;
    for(; exponent > 1; exponent--)
    {
      power_of_ten *= 10;
    }

    if(exponent_negative)
    {
      result /= power_of_ten;
    }
    else
    {
      result *= power_of_ten;
    }
  }

  out = result;
  return true;
}

bool IsNumber(char c)
{
  bool ret = false;
  switch(c)
  {
    case '0':
    case '1':
    case '2':
    case '3':
    case '4':
    case '5':
    case '6':
    case '7':
    case '8':
    case '9':
    {
      ret = true;
      break;
    }
    default:
    {
      ret = false;
    }
  }
  return ret;
}

} // namespace

JsonParserState::JsonParserState(TreeNode* _root)
: mRoot(_root),
  mCurrent(_root),
  mErrorDescription(nullptr),
  mErrorNewLine(0),
  mErrorColumn(0),
  mErrorPosition(0),
  mNumberOfParsedChars(0),
  mNumberOfCreatedNodes(0),
  mFirstParse(false),
  mState(STATE_START)
{
  if(_root == nullptr)
  {
    mFirstParse = true;
  }
}

TreeNode* JsonParserState::CreateNewNode(const char* name, TreeNode::NodeType type)
{
  TreeNode* node = nullptr;

  node = TreeNodeManipulator::NewTreeNode();
  TreeNodeManipulator modifyNew(node);
  modifyNew.SetType(type);
  modifyNew.SetName(name);
  if(mRoot == nullptr)
  {
    mRoot    = node;
    mCurrent = TreeNodeManipulator(mRoot);
  }
  else
  {
    mCurrent.AddChild(node);
    mCurrent = modifyNew;
  }

  ++mNumberOfCreatedNodes;

  return node;
}

TreeNode* JsonParserState::NewNode(const char* name, TreeNode::NodeType type)
{
  TreeNode* node = nullptr;

  if(mFirstParse)
  {
    node = CreateNewNode(name, type);
  }
  else
  {
    // a merging parse

    if(name)
    {
      const TreeNode* found = mCurrent.GetChild(name);
      if(nullptr != found)
      {
        node = const_cast<TreeNode*>(found);
      }
    }
    else
    {
      // if root node
      if(mCurrent.GetParent() == nullptr)
      {
        node = mRoot;
      }
    }

    if(node)
    {
      // walk tree and deallocate children as were replacing this node
      TreeNodeManipulator modify(node);

      modify.SetName(name);

      // Set the type of the existing node.
      // Where the new type is different, then any children of this node will
      // be deleted.
      // When the type is an array of numbers, then this will also remove any children
      // When the type is an object or other array, then the children will not be removed,
      // but will instead follow these replace rules.
      modify.SetType(type);

      mCurrent = modify;
    }
    else
    {
      // if not found then create new
      node = CreateNewNode(name, type);
    }
  }

  return node;
}

TreeNode* JsonParserState::GetRoot()
{
  return mRoot;
}

bool JsonParserState::Error(const char* description)
{
  mErrorDescription = description;
  return false;
}

bool JsonParserState::ParseWhiteSpace()
{
  bool c_comment   = false;
  bool cpp_comment = false;

  if(mIter == mEnd)
  {
    return true;
  }

  // skip white space
  char nextChar = 0;
  while(1)
  {
    char c = Char();

    if(c == '\xA')
    {
      NewLine();
    }

    if(AtLeast(2))
    {
      nextChar = mIter[1];
    }
    else
    {
      nextChar = 0;
    }

    if(cpp_comment)
    {
      if('\n' == c)
      {
        cpp_comment = false;
        Advance(1);
        continue; // rather than carry on as comments may be back to back
      }
    }
    else if(!c_comment && (c == '/' && nextChar == '/'))
    {
      cpp_comment = true;
    }

    if(c_comment)
    {
      if(c == '*' && nextChar == '/')
      {
        c_comment = false;
        Advance(2);
        continue;
      }
    }
    else if(!cpp_comment && (c == '/' && nextChar == '*'))
    {
      c_comment = true;
    }

    if(!(c_comment || cpp_comment))
    {
      if(!(c == '\x20' || c == '\x9' || c == '\xD' || c == '\xA'))
      {
        break;
      }
    }

    if(AdvanceEnded(1))
    {
      break;
    }

  } // while(1)

  return true;
} // ParseWhiteSpace

bool JsonParserState::ParseSymbol(const std::string& symbol)
{
  if(AtLeast(symbol.size()))
  {
    for(int i = 0; i < static_cast<int>(symbol.size()); ++i)
    {
      if(*mIter != symbol[i])
      {
        return false;
      }
      Advance(1);
    }
    return true;
  }
  else
  {
    return false;
  }
}

bool JsonParserState::ParseTrue()
{
  if(ParseSymbol("true"))
  {
    mCurrent.SetInteger(1);
    mCurrent.SetType(TreeNode::BOOLEAN);
    return true;
  }
  else
  {
    return Error("Unexpected character; expected symbol ie 'true'");
  }
}

bool JsonParserState::ParseFalse()
{
  if(ParseSymbol("false"))
  {
    mCurrent.SetInteger(0);
    mCurrent.SetType(TreeNode::BOOLEAN);
    return true;
  }
  else
  {
    return Error("Unexpected character; expected symbol ie 'false'");
  }
}

bool JsonParserState::ParseNULL()
{
  if(ParseSymbol("null"))
  {
    mCurrent.SetType(TreeNode::IS_NULL);
    return true;
  }
  else
  {
    return Error("Unexpected character; expected symbol ie 'null'");
  }
}

bool JsonParserState::ParseNumber()
{
  mCurrent.SetType(TreeNode::INTEGER);

  VectorCharIter first = mIter;
  char           c     = Char();

  if(!(c == '-' || IsNumber(c)))
  {
    return Error("Number must start with '-' or 0-9");
  }

  while(IsNumber(c) || c == '.' || c == 'e' || c == 'E' || c == '+' || c == '-')
  {
    if(c == '.' || c == 'e' || c == 'E')
    {
      mCurrent.SetType(TreeNode::FLOAT);
    }
    Advance(1);
    c = Char();
  }

  // mIter can be the end of the buffer, so don't dereference it
  const char* numberBegin = &(*first);
  const char* numberEnd   = numberBegin + (mIter - first);

  if(mCurrent.GetType() == TreeNode::INTEGER)
  {
    int32_t i = 0;
    if(StringToInteger(numberBegin, numberEnd, i))
    {
      mCurrent.SetInteger(i);
    }
    else
    {
      return Error("Bad integer number");
    }
  }

  if(mCurrent.GetType() == TreeNode::FLOAT)
  {
    float f = 0.f;
    if(StringToFloat(numberBegin, numberEnd, f))
    {
      mCurrent.SetFloat(f);
    }
    else
    {
      return Error("Bad float number");
    }
  }

  return (mCurrent.GetType() == TreeNode::INTEGER) || (mCurrent.GetType() == TreeNode::FLOAT);
}

char* JsonParserState::EncodeString()
{
  int            substitution = 0;
  VectorCharIter first        = mIter;
  VectorCharIter last         = mIter;

  while(DALI_LIKELY(!AtEnd()) && *mIter)
  {
    if(static_cast<unsigned char>(*mIter) < '\x20')
    {
      static_cast<void>(Error("Control characters not allowed in strings"));
      return nullptr;
    }
    else if(*mIter == '\\' && AtLeast(2))
    {
      switch(*(mIter + 1))
      {
        case '"':
        {
          *last = '"';
          break;
        }
        case '\\':
        {
          *last = '\\';
          break;
        }
        case '/':
        {
          *last = '/';
          break;
        }
        case 'b':
        {
          *last = '\b';
          break;
        }
        case 'f':
        {
          *last = '\f';
          break;
        }
        case 'n':
        {
          *last = '\n';
          break;
        }
        case 'r':
        {
          *last = '\r';
          break;
        }
        case 't':
        {
          *last = '\t';
          break;
        }
        case 'u':
        {
          unsigned int codepoint;
          if(!AtLeast(6))
          {
            static_cast<void>(Error("Bad unicode codepoint; not enough characters"));
            return nullptr;
          }
          if(!HexStringToUnsignedInteger(&(*(mIter + 2)), &(*(mIter + 6)), codepoint))
          {
            static_cast<void>(Error("Bad unicode codepoint"));
            return nullptr;
          }

          if(codepoint <= 0x7F)
          {
            *last = (char)codepoint;
          }
          else if(codepoint <= 0x7FF)
          {
            *last++ = (char)(0xC0 | (codepoint >> 6));
            *last   = (char)(0x80 | (codepoint & 0x3F));
          }
          else if(codepoint <= 0xFFFF)
          {
            *last++ = (char)(0xE0 | (codepoint >> 12));
            *last++ = (char)(0x80 | ((codepoint >> 6) & 0x3F));
            *last   = (char)(0x80 | (codepoint & 0x3F));
          }

          Advance(4);
          break;
        } // case 'u' unicode

        default:
        {
          static_cast<void>(Error("Unrecognized escape sequence"));
          return nullptr;
        }
      }

      ++last;
      Advance(2);
    }
    else if(*mIter == '{')
    {
      if((0 == substitution) && (*last != '\\'))
      {
        substitution = 1;
      }
      *last++ = *mIter;
      Advance(1);
    }
    else if(*mIter == '}')
    {
      if(substitution)
      {
        substitution++;
      }
      *last++ = *mIter;
      Advance(1);
    }
    else if(*mIter == '"')
    {
      *last = 0;
      Advance(1);
      break;
    }
    else
    {
      *last++ = *mIter;
      Advance(1);
    }

  } // while(*mIter)

  if(DALI_UNLIKELY(last == mEnd || *last))
  {
    static_cast<void>(Error("Strings is not null-terminated!"));
    return nullptr;
  }

  mNumberOfParsedChars += last - first;
  mNumberOfParsedChars += 1; // null terminator

  mCurrent.SetSubstitution(substitution > 1);

  // return true;
  return &(*first);

} // ParseString()

bool JsonParserState::HandleStartState(const char* name, const char currentChar)
{
  if('{' == currentChar)
  {
    NewNode(name, TreeNode::OBJECT);
    mState = STATE_OBJECT;
  }
  else if('[' == currentChar)
  {
    NewNode(name, TreeNode::ARRAY);
    mState = STATE_VALUE;
  }
  else
  {
    return Error("Json must start with object {} or array []");
  }

  AdvanceSkipWhiteSpace(1);
  return true;
}

bool JsonParserState::HandleObjectState(const char currentChar, const char lastCharacter)
{
  if('}' == currentChar)
  {
    if(',' == lastCharacter)
    {
      return Error("Unexpected comma");
    }

    if(mCurrent.GetParent() == nullptr)
    {
      mState = STATE_END;
    }
    else if(!UpToParent())
    {
      return false;
    }
    else
    {
      mState = STATE_VALUE;
    }
  }
  else if('"' == currentChar)
  {
    mState = STATE_KEY;
  }
  else
  {
    return Error("Unexpected character");
  }

  AdvanceSkipWhiteSpace(1);
  return true;
}

bool JsonParserState::HandleKeyState(char*& name)
{
  name = EncodeString();
  if(nullptr == name)
  {
    return false;
  }
  if(!ParseWhiteSpace())
  {
    return false;
  }
  if(DALI_UNLIKELY(':' != Char()))
  {
    return Error("Expected ':'");
  }
  if(!ParseWhiteSpace())
  {
    return false;
  }
  mState = STATE_VALUE;

  AdvanceSkipWhiteSpace(1);
  return true;
}

bool JsonParserState::HandleCharacterQuote(char*& name)
{
  Advance(1);
  NewNode(name, TreeNode::STRING);
  if(char* value = EncodeString())
  {
    mCurrent.SetString(value);
  }
  else
  {
    return false;
  }
  if(!UpToParent())
  {
    return false;
  }
  AdvanceSkipWhiteSpace(0);
  return true;
}

bool JsonParserState::HandleCharacterNumberOrHyphen(const char* name)
{
  NewNode(name, TreeNode::IS_NULL);
  if(!ParseNumber())
  {
    return false;
  }
  if(!UpToParent())
  {
    return false;
  }
  AdvanceSkipWhiteSpace(0);
  return true;
}

bool JsonParserState::HandleValueState(char*& name, const char currentChar, const char lastCharacter)
{
  bool handled = true;

  if('"' == currentChar)
  {
    handled = HandleCharacterQuote(name);
  }
  else if(IsNumber(currentChar) || currentChar == '-')
  {
    handled = HandleCharacterNumberOrHyphen(name);
  }
  else if('{' == currentChar)
  {
    handled = HandleCharacterBracesStart(name, lastCharacter);
  }
  else if('}' == currentChar)
  {
    handled = HandleCharacterBracesEnd(lastCharacter);
  }
  else if('[' == currentChar)
  {
    handled = HandleCharacterSquareBracketStart(name);
  }
  else if(']' == currentChar)
  {
    handled = HandleCharacterSquareBracketEnd(lastCharacter);
  }
  else if('t' == currentChar)
  {
    handled = HandleCharacterLowercaseT(name);
  }
  else if('n' == currentChar)
  {
    handled = HandleCharacterLowercaseN(name);
  }
  else if('f' == currentChar)
  {
    handled = HandleCharacterLowercaseF(name);
  }
  else if(',' == currentChar)
  {
    handled = HandleCharacterComma(name);
  }
  else
  {
    handled = Error("Unexpected character");
  }

  if(handled)
  {
    name = nullptr;
  }

  return handled;
}

bool JsonParserState::ParseJson(VectorChar& source)
{
  Reset();

  if(0 == source.size())
  {
    return Error("Empty source buffer to parse");
  }

  mIter = source.begin();
  mEnd  = source.end();

  char* name          = nullptr;
  char  currentChar   = 0;
  char  lastCharacter = 0;

  if(!ParseWhiteSpace())
  {
    return false;
  }

  while(!AtEnd())
  {
    lastCharacter = currentChar;
    currentChar   = Char();

    switch(mState)
    {
      case STATE_START:
      {
        if(!HandleStartState(name, currentChar))
        {
          return false;
        }
        break;
      }
      case STATE_OBJECT:
      {
        if(!HandleObjectState(currentChar, lastCharacter))
        {
          return false;
        }
        break;
      }
      case STATE_KEY:
      {
        if(!HandleKeyState(name))
        {
          return false;
        }
        break;
      }
      case STATE_VALUE:
      {
        if(!HandleValueState(name, currentChar, lastCharacter))
        {
          return false;
        }
        break;
      } // case STATE_VALUE
      case STATE_END:
      {
        return Error("Unexpected character. Json must have one object or array at its root");
        break;
      }
    } // switch(mState)

  } // while(1)

  //
  if(mState != STATE_END)
  {
    return Error("Unexpected termination character");
  }

  mIter = source.end();

  return true;

} // ParseJson

void JsonParserState::Reset()
{
  mCurrent = TreeNodeManipulator(mRoot);

  mErrorDescription = nullptr;
  mErrorNewLine     = 0;
  mErrorColumn      = 0;
  mErrorPosition    = 0;
}

bool JsonParserState::CheckContainerDepth()
{
  constexpr unsigned int maxDepth = 256u;
  unsigned int           depth    = 1u;
  for(auto* parent = mCurrent.GetParent(); parent; parent = TreeNodeManipulator(parent).GetParent())
  {
    if(++depth == maxDepth)
    {
      return Error("JSON container nesting limit exceeded");
    }
  }
  return true;
}

bool JsonParserState::HandleCharacterBracesStart(const char* name, const char lastCharacter)
{
  if('}' == lastCharacter)
  {
    return Error("Expected a comma");
  }
  else
  {
    if(!CheckContainerDepth())
    {
      return false;
    }
    NewNode(name, TreeNode::OBJECT);
    mState = STATE_OBJECT;
    AdvanceSkipWhiteSpace(1);
  }
  return true;
}

bool JsonParserState::HandleCharacterBracesEnd(const char lastCharacter)
{
  if(',' == lastCharacter)
  {
    return Error("Expected another value");
  }

  if(mCurrent.GetType() != TreeNode::OBJECT)
  {
    return Error("Mismatched array definition");
  }

  if(mCurrent.GetParent() == nullptr)
  {
    mState = STATE_END;
  }
  else
  {
    if(!UpToParent())
    {
      return false;
    }
  }
  AdvanceSkipWhiteSpace(1);
  return true;
}

bool JsonParserState::HandleCharacterSquareBracketStart(const char* name)
{
  if(!CheckContainerDepth())
  {
    return false;
  }
  NewNode(name, TreeNode::ARRAY);
  mState = STATE_VALUE;
  AdvanceSkipWhiteSpace(1);
  return true;
}

bool JsonParserState::HandleCharacterSquareBracketEnd(const char lastCharacter)
{
  if(',' == lastCharacter)
  {
    return Error("Expected a value");
  }

  if(mCurrent.GetType() != TreeNode::ARRAY)
  {
    return Error("Mismatched braces in object definition");
  }

  if(mCurrent.GetParent() == nullptr)
  {
    mState = STATE_END;
  }
  else
  {
    if(!UpToParent())
    {
      return false;
    }
  }
  AdvanceSkipWhiteSpace(1);
  return true;
}

bool JsonParserState::HandleCharacterLowercaseT(const char* name)
{
  NewNode(name, TreeNode::BOOLEAN);
  if(!ParseTrue())
  {
    return false;
  }
  if(!UpToParent())
  {
    return false;
  }
  AdvanceSkipWhiteSpace(0);
  return true;
}

bool JsonParserState::HandleCharacterLowercaseN(const char* name)
{
  NewNode(name, TreeNode::IS_NULL);
  if(!ParseNULL())
  {
    return false;
  }
  if(!UpToParent())
  {
    return false;
  }
  AdvanceSkipWhiteSpace(0);
  return true;
}

bool JsonParserState::HandleCharacterLowercaseF(const char* name)
{
  NewNode(name, TreeNode::BOOLEAN);
  if(!ParseFalse())
  {
    return false;
  }
  if(!UpToParent())
  {
    return false;
  }
  AdvanceSkipWhiteSpace(0);
  return true;
}

bool JsonParserState::HandleCharacterComma(const char* name)
{
  if(0 == mCurrent.Size())
  {
    return Error("Missing Value");
  }

  if(mCurrent.GetType() == TreeNode::OBJECT)
  {
    mState = STATE_OBJECT; // to get '"' in '"key":val'
  }
  else if(mCurrent.GetType() == TreeNode::ARRAY)
  {
    mState = STATE_VALUE; // array so just get next value
  }
  else
  {
    return Error("Unexpected character");
  }
  AdvanceSkipWhiteSpace(1);
  return true;
}

} // namespace Internal

} // namespace Toolkit

} //namespace DALI_NAMESPACE
