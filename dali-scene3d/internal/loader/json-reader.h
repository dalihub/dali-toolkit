#ifndef DALI_SCENE3D_LOADER_JSON_READER_H_
#define DALI_SCENE3D_LOADER_JSON_READER_H_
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
#include <dali-toolkit/devel-api/builder/json-parser.h>
#include <dali/devel-api/common/vector-wrapper.h>
#include <algorithm>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
namespace json
{
using Node = Dali::Toolkit::TreeNode;

/**
 * Owns the parsed tree and the strings referenced by loader string views.
 * Keep this alive until the loader finishes using the parsed document.
 */
class Document
{
public:
  bool Parse(std::string_view source)
  {
    mParser = Dali::Toolkit::JsonParser::New();
    return mParser.Parse(std::string(source));
  }

  const Node* GetRoot() const
  {
    return mParser ? mParser.GetRoot() : nullptr;
  }

  std::string GetErrorDescription() const
  {
    return mParser ? mParser.GetErrorDescription() : std::string();
  }

  int GetErrorLineNumber() const
  {
    return mParser ? mParser.GetErrorLineNumber() : 0;
  }

  int GetErrorColumn() const
  {
    return mParser ? mParser.GetErrorColumn() : 0;
  }

private:
  Dali::Toolkit::JsonParser mParser;
};

void        Validate(const Node& node, Node::NodeType type);
const Node& Object(const Node& node);
const Node& Array(const Node& node);

/**
 * @brief Helper function to find a child element of @a obj mapped to @a key.
 * @return Pointer to the element, or nullptr if it could not be found.
 */
const Node* FindObjectChild(const std::string& key, const Node& object);

/**
 * @brief Helper functions for reading various value types.
 */
struct Read
{
  static bool Boolean(const Node& j)
  {
    if(j.GetType() == Node::BOOLEAN)
    {
      return j.GetBoolean();
    }
    else // try to interpret a numeric value.
    {
      return Number<int>(j) != 0;
    }
  }

  template<typename T>
  static T Number(const Node& j)
  {
    if(j.GetType() == Node::INTEGER)
    {
      return static_cast<T>(j.GetInteger());
    }
    if(j.GetType() == Node::FLOAT)
    {
      return static_cast<T>(j.GetFloat());
    }
    throw std::runtime_error("Invalid JSON number");
  }

  template<typename E>
  static E Enum(const Node& j)
  {
    uint32_t number = Number<uint32_t>(j);
    return static_cast<E>(number);
  }

  static std::string_view StringView(const char* string)
  {
    return string;
  }

  static std::string_view StringView(const Node& j)
  {
    Validate(j, Node::STRING);
    return j.GetString();
  }

  static std::string String(const Node& j)
  {
    return std::string(StringView(j));
  }

  template<typename T, T (*readElement)(const Node&)>
  static std::vector<T> Array(const Node& j)
  {
    auto&          ja = json::Array(j);
    std::vector<T> result;
    result.reserve(ja.Size());
    for(auto i = ja.CBegin(); i != ja.CEnd(); ++i)
    {
      result.push_back(readElement((*i).second));
    }
    return result;
  }
};

/**
 * @brief Core class for object properties.
 */
struct PropertyCore
{
protected:
  explicit PropertyCore(const std::string& key)
  : mKey(key)
  {
  }

  const std::string& GetKey() const
  {
    return mKey;
  }

private:
  std::string mKey;
};

/**
 * @brief Base class for the properties of a type T.
 */
template<typename T>
struct PropertyBase : PropertyCore
{
  using PropertyCore::GetKey;

  explicit PropertyBase(const std::string& key)
  : PropertyCore(key)
  {
  }

  virtual ~PropertyBase()
  {
  }

  virtual void Read(const Node& j, T& obj) = 0;
};

/**
 * @brief Concrete property of an object to read into from JSON with a given function.
 */
template<class T, typename U>
struct Property : PropertyBase<T>
{
  using ReadFn        = U (*)(const Node&);
  using MemberPtr     = U T::*;
  using SetterArgType = typename std::conditional<sizeof(U) <= sizeof(uintptr_t), U, const U&>::type;
  using Setter        = void (T::*)(SetterArgType);

  Property(const std::string& key, ReadFn read, MemberPtr ptr)
  : PropertyBase<T>(key),
    mRead(read),
    mAccessor(new DirectAccessor(ptr))
  {
  }

  Property(const std::string& key, ReadFn read, Setter setter)
  : PropertyBase<T>(key),
    mRead(read),
    mAccessor(new SetterAccessor(setter))
  {
  }

  ~Property()
  {
  }

  void Read(const Node& j, T& obj) override
  {
    mAccessor->Set(mRead(j), obj);
  }

private:
  struct AccessorBase
  {
    virtual ~AccessorBase()
    {
    }

    virtual void Set(U value, T& obj) const = 0;
  };

  struct DirectAccessor : AccessorBase
  {
    DirectAccessor(MemberPtr ptr)
    : mPointer(ptr)
    {
    }

    void Set(U value, T& obj) const override
    {
      obj.*mPointer = std::move(value);
    }

    MemberPtr mPointer;
  };

  struct SetterAccessor : AccessorBase
  {
    SetterAccessor(Setter setter)
    : mSetter(setter)
    {
    }

    void Set(U value, T& obj) const override
    {
      (obj.*mSetter)(value);
    }

    Setter mSetter;
  };

  ReadFn                        mRead;
  std::unique_ptr<AccessorBase> mAccessor;
};

/**
 * @brief Helper function to make a Property for a member of type U, of object of type T.
 */
template<class T, typename U>
Property<T, U>* MakeProperty(const std::string& key, typename Property<T, U>::ReadFn readFn, U T::* ptr)
{
  return new Property<T, U>(key, readFn, ptr);
}

/**
 * @brief Core class for an object Reader.
 */
struct ReaderCore
{
protected:
  std::vector<void*> mProperties;

  ReaderCore() = default;

  ReaderCore(const ReaderCore& other)            = delete;
  ReaderCore& operator=(const ReaderCore& other) = delete;

  ReaderCore(ReaderCore&& other)            = default;
  ReaderCore& operator=(ReaderCore&& other) = default;
};

/**
 * @brief Object Reader template for reading into an object of a given type,
 *  with properties registered for the various members.
 */
template<typename T>
class Reader : protected ReaderCore
{
public:
  Reader() = default;

  Reader(const Reader<T>& other)               = delete;
  Reader<T>& operator=(const Reader<T>& other) = delete;

  Reader(Reader<T>&& other)            = default;
  Reader<T>& operator=(Reader&& other) = default;

  ~Reader()
  {
    for(auto& p : mProperties)
    {
      delete Cast(p);
    }
  }

  Reader<T>& Register(PropertyBase<T>& prop)
  {
    auto iInsert = std::lower_bound(mProperties.begin(), mProperties.end(), &prop, SortPredicate);
    if(iInsert == mProperties.end() || Cast(*iInsert)->GetKey() != prop.GetKey())
    {
      mProperties.insert(iInsert, &prop);
    }
    else
    {
      delete Cast(*iInsert);
      *iInsert = &prop;
    }
    return *this;
  }

  void Read(const Node& jo, T& obj) const
  {
    json::Object(jo);
    for(auto i = jo.CBegin(); i != jo.CEnd(); ++i)
    {
      auto child = *i;
      auto iFind = std::lower_bound(mProperties.begin(), mProperties.end(), std::string_view(child.first), FindPredicate);
      if(iFind != mProperties.end())
      {
        auto prop = Cast(*iFind);
        if(child.first == prop->GetKey())
        {
          prop->Read(child.second, obj);
        }
      }
    }
  }

private:
  static inline PropertyBase<T>* Cast(void* p)
  {
    return static_cast<PropertyBase<T>*>(p);
  }

  static bool SortPredicate(void* p, PropertyBase<T>* prop)
  {
    const auto prop0 = Cast(p);
    return prop0->GetKey().compare(prop->GetKey()) < 0;
  }

  static bool FindPredicate(void* p, std::string_view key)
  {
    const auto prop = Cast(p);
    return std::string_view(prop->GetKey()) < key;
  }
};

/**
 * @brief Wraps a Reader<T> in a function usable as a Property<T>::ReadFn, i.e. to facilitate
 *  deserializing structures of nested objects.
 */
template<typename T>
struct ObjectReader
{
  static const Reader<T>* sReader;

  static T Read(const Node& j)
  {
    T     result;
    auto& jo = json::Object(j);
    sReader->Read(jo, result);
    return result;
  }
};

template<typename T>
const Reader<T>* ObjectReader<T>::sReader = nullptr;

template<typename T>
void SetObjectReader(const Reader<T>& r)
{
  ObjectReader<T>::sReader = &r;
}

} // namespace json

#endif //DALI_SCENE3D_LOADER_JSON_READER_H_
