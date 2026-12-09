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
#include <dali-scene3d/integration-api/loader/scene-definition.h>

// EXTERNAL INCLUDES
#include <dali/devel-api/common/map-wrapper.h>
#include <dali/integration-api/string-utils.h>
#include <dali/public-api/animation/constraints.h>
#include <dali/public-api/common/dali-utility.h>
#include <algorithm>
#include <locale>

// INTERNAL
#include <dali-scene3d/integration-api/loader/blend-shape-details.h>
#include <dali-scene3d/integration-api/loader/skinning-details.h>
#include <dali-scene3d/integration-api/loader/utils.h>
#include <dali-scene3d/internal/graphics/builtin-shader-extern-gen.h>
#include <dali-scene3d/internal/model-components/model-node-impl.h>

using Dali::Integration::ToDaliString;
using Dali::Integration::ToDaliStringView;
using Dali::Integration::ToStdString;

// #define DEBUG_SCENE_DEFINITION
// #define DEBUG_JOINTS

#if defined(DEBUG_SCENE_DEFINITION) || defined(DEBUG_JOINTS)
#define DEBUG_ONLY(x) x
#else
#define DEBUG_ONLY(x)
#endif

#define LOGD(x) DEBUG_ONLY(printf x; printf("\n"); fflush(stdout))

namespace DALI_NAMESPACE::Scene3D::Loader
{
namespace
{
const std::map<Property::Type, Constraint (*)(Actor&, Property::Index)>& GetConstraintFactory()
{
  static const std::map<Property::Type, Constraint (*)(Actor&, Property::Index)> sConstraintFactory = {
    {Property::Type::BOOLEAN,
     [](Actor& a, Property::Index i)
  {
    return Constraint::New<bool>(a, i, [](bool& current, const PropertyInputContainer& inputs)
    { current = inputs[0]->GetBoolean(); });
  }},
    {Property::Type::INTEGER,
     [](Actor& a, Property::Index i)
  {
    return Constraint::New<int>(a, i, [](int& current, const PropertyInputContainer& inputs)
    { current = inputs[0]->GetInteger(); });
  }},
    {Property::Type::FLOAT,
     [](Actor& a, Property::Index i)
  {
    return Constraint::New<float>(a, i, EqualToConstraint());
  }},
    {Property::Type::VECTOR2,
     [](Actor& a, Property::Index i)
  {
    return Constraint::New<Vector2>(a, i, EqualToConstraint());
  }},
    {Property::Type::VECTOR3,
     [](Actor& a, Property::Index i)
  {
    return Constraint::New<Vector3>(a, i, EqualToConstraint());
  }},
    {Property::Type::VECTOR4,
     [](Actor& a, Property::Index i)
  {
    return Constraint::New<Vector4>(a, i, EqualToConstraint());
  }},
    {Property::Type::MATRIX,
     [](Actor& a, Property::Index i)
  {
    return Constraint::New<Matrix>(a, i, EqualToConstraint());
  }},
    {Property::Type::MATRIX3,
     [](Actor& a, Property::Index i)
  {
    return Constraint::New<Matrix3>(a, i, EqualToConstraint());
  }},
    {Property::Type::ROTATION,
     [](Actor& a, Property::Index i)
  {
    return Constraint::New<Quaternion>(a, i, EqualToConstraint());
  }},
  };
  return sConstraintFactory;
}

struct ResourceReflector : IResourceReflector
{
  Index* iMesh   = nullptr;
  Index* iShader = nullptr;

  void Reflect(ResourceType::Value type, Index& id)
  {
    switch(type)
    {
      case ResourceType::Shader:
        DALI_ASSERT_ALWAYS(!iShader && "Shader index already assigned!");
        iShader = &id;
        break;

      case ResourceType::Mesh:
        DALI_ASSERT_ALWAYS(!iMesh && "Mesh index already assigned!");
        iMesh = &id;
        break;

      default: // Other resource types are not relevant to the problem at hand.
        break;
    }
  }
};

#ifdef DEBUG_JOINTS

Shader sJointDebugShader;
int    sNumScenes = 0;

void EnsureJointDebugShaderCreated()
{
  if(0 == sNumScenes)
  {
    sJointDebugShader = Shader::New(SHADER_SCENE3D_JOINT_DEBUG_VERT, SHADER_SCENE3D_JOINT_DEBUG_FRAG, Shader::Hint::NONE, "SCENE3D_JOINT_DEBUG");
  }
  ++sNumScenes;
}

void AddJointDebugVisual(Actor aJoint)
{
  Property::Map attribs;
  attribs["aPosition"] = Property::Type::VECTOR3;
  attribs["aColor"]    = Property::Type::FLOAT;

  PropertyBuffer vbo = PropertyBuffer::New(attribs);

  struct Vertex
  {
    Vector3 pos;
    float   color;
  } vertices[] = {
    {Vector3::ZERO, .999f + .999f * 256.f + .999f * 256.f * 256.f},
    {Vector3::XAXIS, .999f},
    {Vector3::YAXIS, .999f * 256.f},
    {Vector3::ZAXIS, .999f * 256.f * 256.f},
  };

  vbo.SetData(&vertices, std::extent<decltype(vertices)>::value);

  uint16_t indices[] = {0, 1, 0, 2, 0, 3};

  Geometry geo = Geometry::New();
  geo.AddVertexBuffer(vbo);
  geo.SetIndexBuffer(indices, std::extent<decltype(indices)>::value);
  geo.SetType(Geometry::LINES);

  Renderer r = Renderer::New(geo, sJointDebugShader);
  aJoint.AddRenderer(r);

  aJoint.SetVisible(true);
}
#endif // DEBUG_JOINTS

class ActorCreatorVisitor : public NodeDefinition::IVisitor
{
public:
  ActorCreatorVisitor(NodeDefinition::CreateParams& params)
  : mCreationContext(params)
  {
  }

  virtual ~ActorCreatorVisitor()
  {
  }

  void Start(NodeDefinition& n) override
  {
    mCreationContext.mXforms.modelStack.Push(n.GetLocalSpace());

    ModelNode a = n.CreateModelNode(mCreationContext);
    if(!mActorStack.empty())
    {
      mActorStack.back().Add(a);
    }
    else
    {
      mRoot = a;
    }
    mActorStack.push_back(a);
  }

  void Finish(NodeDefinition& n) override
  {
    mActorStack.pop_back();
    mCreationContext.mXforms.modelStack.Pop();
  }

  ModelNode GetRoot() const
  {
    return mRoot;
  }

private:
  NodeDefinition::CreateParams& mCreationContext;
  std::vector<ModelNode>        mActorStack;
  ModelNode                     mRoot;
};

template<typename RequestType>
void SortAndDeduplicateRequests(Dali::Vector<RequestType>& requests)
{
  // Sort requests by shaders and primitives.
  std::sort(requests.begin(), requests.end());

  // Remove duplicates.
  auto iter    = requests.begin();
  auto iterEnd = requests.end();

  Shader         shader         = iter->mShader;
  ModelPrimitive modelPrimitive = iter->mPrimitive;
  ++iter;
  do
  {
    // Multiple identical shader and primitive instances are removed.
    while(iter != iterEnd && iter->mShader == shader && iter->mPrimitive == modelPrimitive)
    {
      // Mark as removed
      iter->mShader = Shader();
      ++iter;
    }

    if(iter == iterEnd)
    {
      break;
    }
    shader         = iter->mShader;
    modelPrimitive = iter->mPrimitive;
    ++iter;
  } while(true);

  requests.Erase(std::remove_if(requests.begin(), requests.end(), [](const RequestType& sscr)
  { return !sscr.mShader; }),
                 requests.end());
}

void ConfigureBoneMatrix(const Matrix& ibm, ModelNode joint, ModelPrimitive primitive, Index& boneIdx)
{
  // Register bone transform on shader.
  Internal::GetImplementation(joint).SetBoneMatrix(ibm, primitive, boneIdx);
  ++boneIdx;
}

template<class Visitor, class SceneDefinition>
void VisitInternal(Index iNode, const Customization::Choices& choices, Visitor& v, SceneDefinition& sd)
{
  auto& node = *sd.GetNode(iNode);
  v.Start(node);

  if(node.mCustomization)
  {
    if(!node.mChildren.Empty())
    {
      auto  choice = choices.Get(node.mCustomization->mTag);
      Index i      = Min(choice != Customization::NONE ? choice : 0, static_cast<Index>(node.mChildren.Size() - 1));
      sd.Visit(node.mChildren[i], choices, v);
    }
  }
  else
  {
    for(auto i : node.mChildren)
    {
      sd.Visit(i, choices, v);
    }
  }

  v.Finish(node);
}

} // namespace

SceneDefinition::SceneDefinition()
{
  mNodes.Reserve(128);

#ifdef DEBUG_JOINTS
  EnsureJointDebugShaderCreated();
#endif
}

SceneDefinition::SceneDefinition(SceneDefinition&& other)
: mNodes(std::move(other.mNodes)),
  mRootNodeIds(std::move(other.mRootNodeIds))
{
#ifdef DEBUG_JOINTS
  EnsureJointDebugShaderCreated();
#endif
}

SceneDefinition::~SceneDefinition()
{
#ifdef DEBUG_JOINTS
  --sNumScenes;
  if(sNumScenes == 0)
  {
    sJointDebugShader = Shader();
  }
#endif
}

uint32_t Dali::Scene3D::Loader::SceneDefinition::AddRootNode(Index iNode)
{
  if(iNode < mNodes.Count())
  {
    uint32_t result = mRootNodeIds.Count();
    mRootNodeIds.PushBack(iNode);
    return result;
  }
  else
  {
    ExceptionFlinger(ASSERT_LOCATION) << "Failed to add new root with node " << iNode << " -- index out of bounds.";
    return -1;
  }
}

const Dali::Vector<Index>& SceneDefinition::GetRoots() const
{
  return mRootNodeIds;
}

void SceneDefinition::RemoveRootNode(Index iRoot)
{
  if(iRoot < mRootNodeIds.Count())
  {
    mRootNodeIds.Erase(mRootNodeIds.Begin() + iRoot);
  }
  else
  {
    ExceptionFlinger(ASSERT_LOCATION) << "Failed to remove root " << iRoot << " -- index out of bounds.";
  }
}

uint32_t SceneDefinition::GetNodeCount() const
{
  return mNodes.Count();
}

const NodeDefinition* SceneDefinition::GetNode(Index iNode) const
{
  return mNodes[iNode].Get();
}

NodeDefinition* SceneDefinition::GetNode(Index iNode)
{
  if(iNode != Scene3D::Loader::INVALID_INDEX && iNode < mNodes.Count())
  {
    return mNodes[iNode].Get();
  }
  return nullptr;
}

void SceneDefinition::Visit(Index iNode, const Customization::Choices& choices, NodeDefinition::IVisitor& v)
{
  VisitInternal(iNode, choices, v, *this);
}

void SceneDefinition::Visit(Index iNode, const Customization::Choices& choices, NodeDefinition::IConstVisitor& v) const
{
  VisitInternal(iNode, choices, v, *this);
}

void SceneDefinition::CountResourceRefs(Index iNode, const Customization::Choices& choices, ResourceRefCounts& refCounts) const
{
  struct RefCounter : IResourceReceiver
  {
    ResourceRefCounts* refCounts;

    void Register(ResourceType::Value type, Index id)
    {
      if((!(*refCounts)[type].Empty()) && ((*refCounts)[type].Size() > id))
      {
        ++(*refCounts)[type][id];
      }
    }
  };

  struct RefCounterVisitor : NodeDefinition::IConstVisitor
  {
    virtual ~RefCounterVisitor() = default;

    RefCounter counter;

    void Start(const NodeDefinition& n) override
    {
      for(auto& renderable : n.mRenderables)
      {
        renderable->RegisterResources(counter);
      }
    }

    void Finish(const NodeDefinition& n) override
    {
    }

  } refCounterVisitor;
  refCounterVisitor.counter.refCounts = &refCounts;

  Visit(iNode, choices, refCounterVisitor);
}

ModelNode SceneDefinition::CreateNodes(Index iNode, const Customization::Choices& choices, NodeDefinition::CreateParams& params)
{
  ActorCreatorVisitor actorCreatorVisitor(params);

  Visit(iNode, choices, actorCreatorVisitor);

  return actorCreatorVisitor.GetRoot();
}

void SceneDefinition::GetCustomizationOptions(const Customization::Choices& choices,
                                              Customization::Map&           outCustomizationOptions,
                                              Customization::Choices*       outMissingChoices) const
{
  struct CustomizationRegistrationVisitor : NodeDefinition::IConstVisitor
  {
    virtual ~CustomizationRegistrationVisitor() = default;

    const Customization::Choices* choices;        // choices that we know about.
    Customization::Map*           options;        // tags are registered here. NO OWNERSHIP.
    Customization::Choices*       missingChoices; // tags will be registered with the default 0. NO OWNERSHIP.

    void Start(const NodeDefinition& n) override
    {
      if(n.mCustomization)
      {
        const auto& tag = n.mCustomization->mTag;
        if(missingChoices != nullptr && choices->Get(tag) == Customization::NONE)
        {
          missingChoices->Set(tag, 0);
        }

        auto customization = options->Get(tag);
        if(!customization)
        {
          customization = options->Set(tag, {});
        }
        customization->nodes.PushBack(n.mName);
        customization->numOptions = Max(customization->numOptions,
                                        static_cast<uint32_t>(n.mChildren.Size()));
      }
    }

    void Finish(const NodeDefinition& n) override
    {
    }

  } customizationRegistrationVisitor;
  customizationRegistrationVisitor.choices        = &choices;
  customizationRegistrationVisitor.options        = &outCustomizationOptions;
  customizationRegistrationVisitor.missingChoices = outMissingChoices;

  for(auto i : mRootNodeIds)
  {
    Visit(i, choices, customizationRegistrationVisitor);
  }
}

NodeDefinition* SceneDefinition::AddNode(UniquePtr<NodeDefinition>&& nodeDef)
{
  // add next index (to which we're about to push) as a child to the designated parent, if any.
  if(nodeDef->mParentIdx != INVALID_INDEX)
  {
    mNodes[nodeDef->mParentIdx]->mChildren.PushBack(mNodes.Count());
  }

  mNodes.PushBack(std::move(nodeDef));

  return mNodes.Back().Get();
}

bool SceneDefinition::ReparentNode(const Dali::String& name, const Dali::String& newParentName, Index siblingOrder)
{
  LOGD(("reparenting %s to %s @ %d", name.CStr(), newParentName.CStr(), siblingOrder));

  UniquePtr<NodeDefinition>* nodePtr      = nullptr;
  UniquePtr<NodeDefinition>* newParentPtr = nullptr;
  if(!FindNode(name, &nodePtr) || !FindNode(newParentName, &newParentPtr))
  {
    return false;
  }

  auto& node  = *nodePtr;
  auto  iNode = std::distance(mNodes.Data(), nodePtr);

  DEBUG_ONLY(auto dumpNode = [](NodeDefinition const& n)
  {
    std::ostringstream stream;
    stream.imbue(std::locale::classic());
    stream << n.mName.CStr() << " (" << n.mParentIdx << "):";
    for(auto i : n.mChildren)
    {
      stream << i << ", ";
    }
    LOGD(("%s", stream.str().c_str())); };)

  // Remove node from children of previous parent (if any).
  if(node->mParentIdx != INVALID_INDEX)
  {
    LOGD(("old parent:"));
    DEBUG_ONLY(dumpNode(*mNodes[node->mParentIdx]);)

    auto& children = mNodes[node->mParentIdx]->mChildren;
    children.Erase(std::remove(children.begin(), children.end(), iNode), children.end());

    DEBUG_ONLY(dumpNode(*mNodes[node->mParentIdx]);)
  }

  // Register node to new parent.
  LOGD(("new parent:"));
  DEBUG_ONLY(dumpNode(**newParentPtr);)
  auto& children = (*newParentPtr)->mChildren;
  if(siblingOrder > children.Size())
  {
    siblingOrder = children.Size();
  }
  uint32_t iNodeU = static_cast<uint32_t>(iNode);
  children.Insert(children.Begin() + siblingOrder, &iNodeU, &iNodeU + 1);
  DEBUG_ONLY(dumpNode(**newParentPtr);)

  // Update parent index.
  LOGD(("node:"));
  DEBUG_ONLY(dumpNode(*node);)
  auto iParent     = std::distance(mNodes.Data(), newParentPtr);
  node->mParentIdx = iParent;
  DEBUG_ONLY(dumpNode(*node);)
  return true;
}

bool SceneDefinition::RemoveNode(const Dali::String& name)
{
  UniquePtr<NodeDefinition>* node = nullptr;
  if(!FindNode(name, &node))
  {
    return false;
  }

  // Reset node def pointers recursively.
  auto&                                           thisNodes = mNodes;
  unsigned int                                    numReset  = 0;
  std::function<void(UniquePtr<NodeDefinition>&)> resetFn =
    [&thisNodes, &resetFn, &numReset](UniquePtr<NodeDefinition>& nd)
  {
    LOGD(("resetting %d", &nd - thisNodes.Data()));
    for(auto i : nd->mChildren)
    {
      resetFn(thisNodes[i]);
    }
    nd.Reset();
    ++numReset;
  };

  resetFn(*node);

  // Gather indices of dead nodes into a vector which we sort on insertion.
  std::vector<Index> offsets;
  offsets.reserve(numReset);
  for(auto& n : mNodes)
  {
    if(!n)
    {
      offsets.push_back(std::distance(mNodes.Data(), &n));
    }
  }

  // Erase dead nodes as they don't have to be processed anymore.
  {
    uint32_t writeIdx = 0;
    for(uint32_t readIdx = 0; readIdx < mNodes.Count(); ++readIdx)
    {
      if(mNodes[readIdx])
      {
        if(writeIdx != readIdx)
        {
          mNodes[writeIdx] = std::move(mNodes[readIdx]);
        }
        ++writeIdx;
      }
    }
    // Resize to remove the null elements at the end
    while(mNodes.Count() > writeIdx)
    {
      mNodes.Erase(mNodes.End() - 1);
    }
  }

  // Offset all indices (parent and child) by the index they'd sort into in offsets.
  enum
  {
    INDEX_FOR_REMOVAL = INVALID_INDEX
  };
  auto offsetter = [&offsets](Index& i)
  {
    auto iFind = std::lower_bound(offsets.begin(), offsets.end(), i);
    if(iFind != offsets.end() && *iFind == i)
    {
      LOGD(("marking %d for removal.", i));
      i = INDEX_FOR_REMOVAL;
      return false;
    }
    else
    {
      auto distance = std::distance(offsets.begin(), iFind);
      if(distance > 0)
      {
        LOGD(("offsetting %d by %d.", i, distance));
        i -= distance;
      }
      return true;
    }
  };

  for(auto& nd : mNodes)
  {
    bool parentOffsetResult = offsetter(nd->mParentIdx);
    DALI_ASSERT_ALWAYS(parentOffsetResult); // since nodes were recursively removed, we should not be finding invalid parents at this point.

    auto& children = nd->mChildren;
    for(auto i0 = children.begin(), i1 = children.end(); i0 != i1; ++i0)
    {
      offsetter(*i0);
    }

    children.Erase(std::remove(children.begin(), children.end(), INDEX_FOR_REMOVAL), children.end());
  }

  return true;
}

void SceneDefinition::GetNodeModelStack(Index index, MatrixStack& model) const
{
  auto&                    thisNodes  = mNodes;
  std::function<void(int)> buildStack = [&model, &thisNodes, &buildStack](int i)
  {
    auto node = thisNodes[i].Get();
    if(node->mParentIdx != INVALID_INDEX)
    {
      buildStack(node->mParentIdx);
    }
    model.Push(node->GetLocalSpace());
  };
  buildStack(index);
}

NodeDefinition* SceneDefinition::FindNode(const Dali::String& name, Index* outIndex)
{
  auto iBegin = mNodes.begin();
  auto iEnd   = mNodes.end();
  auto iFind  = std::find_if(iBegin, iEnd, [&name](const UniquePtr<NodeDefinition>& nd)
   { return nd->mName == name; });

  auto result = iFind != iEnd ? iFind->Get() : nullptr;
  if(result && outIndex)
  {
    *outIndex = std::distance(iBegin, iFind);
  }
  return result;
}

const NodeDefinition* SceneDefinition::FindNode(const Dali::String& name, Index* outIndex) const
{
  auto iBegin = mNodes.begin();
  auto iEnd   = mNodes.end();
  auto iFind  = std::find_if(iBegin, iEnd, [&name](const UniquePtr<NodeDefinition>& nd)
   { return nd->mName == name; });

  auto result = iFind != iEnd ? iFind->Get() : nullptr;
  if(result && outIndex)
  {
    *outIndex = std::distance(iBegin, iFind);
  }
  return result;
}

Index SceneDefinition::FindNodeIndex(const NodeDefinition& node) const
{
  auto iBegin = mNodes.begin();
  auto iEnd   = mNodes.end();
  auto iFind  = std::find_if(iBegin, iEnd, [&node](const UniquePtr<NodeDefinition>& n)
   { return n.Get() == &node; });
  return iFind != iEnd ? std::distance(iBegin, iFind) : INVALID_INDEX;
}

void SceneDefinition::FindNodes(NodePredicate predicate, NodeConsumer consumer, unsigned int limit)
{
  unsigned int n = 0;
  for(auto& defp : mNodes)
  {
    if(predicate(*defp))
    {
      consumer(*defp);
      ++n;
      if(n == limit)
      {
        break;
      }
    }
  }
}

void SceneDefinition::FindNodes(NodePredicate predicate, ConstNodeConsumer consumer, unsigned int limit) const
{
  unsigned int n = 0;
  for(auto& defp : mNodes)
  {
    if(predicate(*defp))
    {
      consumer(*defp);
      ++n;
      if(n == limit)
      {
        break;
      }
    }
  }
}

void SceneDefinition::ApplyConstraints(Actor&                            root,
                                       Dali::Vector<ConstraintRequest>&& constrainables,
                                       StringCallback                    onError) const
{
  for(auto& cr : constrainables)
  {
    auto&           nodeDef    = mNodes[cr.mConstraint->mSourceIdx];
    auto            sourceName = nodeDef->mName.CStr();
    Property::Index iTarget    = cr.mTarget.GetPropertyIndex(cr.mConstraint->mProperty);
    if(iTarget != Property::INVALID_INDEX)
    {
      auto propertyType = cr.mTarget.GetPropertyType(iTarget);
      auto iFind        = GetConstraintFactory().find(propertyType);
      if(iFind == GetConstraintFactory().end())
      {
        onError(ToStdString(FormatString("node '%s': Property '%s' has unsupported type '%s'; ignored.",
                                         sourceName,
                                         cr.mConstraint->mProperty.CStr(),
                                         PropertyTypes::GetName(propertyType))));
        continue;
      }

      Constraint constraint = iFind->second(cr.mTarget, iTarget);

      Actor source = root.FindChildByName(nodeDef->mName);
      if(!source)
      {
        auto targetName = ToStdString(cr.mTarget.GetProperty(Actor::Property::NAME));
        onError(ToStdString(FormatString("node '%s': Failed to locate constraint source %s@%s; ignored.",
                                         sourceName,
                                         cr.mConstraint->mProperty.CStr(),
                                         targetName.c_str())));
        continue;
      }
      else if(source == cr.mTarget)
      {
        onError(ToStdString(FormatString("node '%s': Cyclic constraint definition for property '%s'; ignored.",
                                         sourceName,
                                         cr.mConstraint->mProperty.CStr())));
        continue;
      }

      Property::Index iSource = source.GetPropertyIndex(cr.mConstraint->mProperty);
      constraint.AddSource(Source{source, iSource});
      constraint.Apply();
    }
    else
    {
      auto targetName = ToStdString(cr.mTarget.GetProperty(Actor::Property::NAME));
      onError(ToStdString(FormatString("node '%s': Failed to create constraint for property %s@%s; ignored.",
                                       sourceName,
                                       cr.mConstraint->mProperty.CStr(),
                                       targetName.c_str())));
    }
  }
}

void SceneDefinition::EnsureUniqueSkinningShaderInstances(ResourceBundle& resources)
{
  std::map<Index, std::map<Index, std::vector<Index*>>> skinningShaderUsers;
  for(auto& node : mNodes)
  {
    for(auto& renderable : node->mRenderables)
    {
      ResourceReflector reflector;
      renderable->ReflectResources(reflector);

      if(reflector.iMesh)
      {
        auto& mesh = resources.mMeshes[*reflector.iMesh].first;
        if(mesh.IsSkinned())
        {
          skinningShaderUsers[*reflector.iShader][mesh.mSkeletonIdx].push_back(reflector.iShader);
        }
      }
    }
  }

  // For each shader, and each skeleton using the same shader as the first skeleton,
  // update the shader references (from nodes with skinned meshes) with a new copy of
  // the shader definition from the node using the first skeleton.
  for(auto& users : skinningShaderUsers)
  {
    auto& skeletons    = users.second;
    auto  iterSkeleton = skeletons.begin();
    // skipping the first skeleton.
    ++iterSkeleton;

    resources.mShaders.Reserve(resources.mShaders.Size() + std::distance(iterSkeleton, skeletons.end()));
    const ShaderDefinition& shaderDef = resources.mShaders[users.first].first;

    while(iterSkeleton != skeletons.end())
    {
      Index iShader = resources.mShaders.Size();
      resources.mShaders.PushBack({shaderDef, Shader()});

      for(auto& i : iterSkeleton->second)
      {
        *i = iShader;
      }
      ++iterSkeleton;
    }
  }
}

void SceneDefinition::ConfigureSkinningShaders(const ResourceBundle&                              resources,
                                               Actor                                              rootActor,
                                               Dali::Vector<SkinningShaderConfigurationRequest>&& requests) const
{
  if(requests.Empty())
  {
    return;
  }

  SortAndDeduplicateRequests(requests);

  for(auto& request : requests)
  {
    auto& skeleton = resources.mSkeletons[request.mSkeletonIdx];
    if(skeleton.mJoints.Empty())
    {
      LOGD(("Skeleton %d has no joints.", request.mSkeletonIdx));
      continue;
    }

    Index boneIdx = 0;
    for(auto& joint : skeleton.mJoints)
    {
      if(joint.mNodeIdx >= GetNodeCount())
      {
        continue;
      }
      auto      node      = GetNode(joint.mNodeIdx);
      ModelNode modelNode = ModelNode::DownCast(rootActor.FindChildByName(node->mName));
      if(!modelNode)
      {
        continue;
      }
      ConfigureBoneMatrix(joint.mInverseBindMatrix, modelNode, request.mPrimitive, boneIdx);
    }
  }
}

bool SceneDefinition::ConfigureBlendshapeShaders(const ResourceBundle&                                resources,
                                                 Actor                                                rootActor,
                                                 Dali::Vector<BlendshapeShaderConfigurationRequest>&& requests,
                                                 StringCallback                                       onError) const
{
  if(requests.Empty())
  {
    return true;
  }

  SortAndDeduplicateRequests(requests);

  // Configure the rest.
  bool ok = true;

  for(auto& request : requests)
  {
    Index iNode;
    if(FindNode(request.mNodeName, &iNode))
    {
      const auto& node = GetNode(iNode);

      const auto& mesh = resources.mMeshes[request.mMeshIdx];

      if(mesh.first.HasBlendShapes())
      {
        Actor              actor     = rootActor.FindChildByName(node->mName);
        Scene3D::ModelNode modelNode = Scene3D::ModelNode::DownCast(actor);
        if(!modelNode)
        {
          continue;
        }
        BlendShapes::BlendShapeData data;
        data.components = 0x0;
        for(auto&& blendShape : mesh.first.mBlendShapes)
        {
          data.names.PushBack(blendShape.name);
          data.weights.PushBack(blendShape.weight);
          data.components |= (blendShape.deltas.IsDefined() * BlendShapes::Component::POSITIONS) |
                             (blendShape.normals.IsDefined() * BlendShapes::Component::NORMALS) | (blendShape.tangents.IsDefined() * BlendShapes::Component::TANGENTS);
        }
        for(auto&& factor : mesh.second.blendShapeUnnormalizeFactor)
        {
          data.unnormalizeFactors.PushBack(factor);
        }
        data.version      = mesh.first.mBlendShapeVersion;
        data.bufferOffset = mesh.second.blendShapeBufferOffset;
        data.mActor       = actor;
        Internal::GetImplementation(modelNode).SetBlendShapeData(std::move(data), request.mPrimitive);
      }
    }
  }

  return ok;
}

void SceneDefinition::EnsureUniqueBlendShapeShaderInstances(ResourceBundle& resources)
{
  std::map<Index, std::map<Dali::String, std::vector<Index*>>> blendShapeShaderUsers;
  for(auto& node : mNodes)
  {
    for(auto& renderable : node->mRenderables)
    {
      ResourceReflector reflector;
      renderable->ReflectResources(reflector);

      if(reflector.iMesh)
      {
        auto& mesh = resources.mMeshes[*reflector.iMesh].first;
        if(mesh.HasBlendShapes())
        {
          blendShapeShaderUsers[*reflector.iShader][node->mName].push_back(reflector.iShader);
        }
      }
    }
  }

  for(auto& users : blendShapeShaderUsers)
  {
    resources.mShaders.Reserve(resources.mShaders.Size() + users.second.size() - 1u);
    const ShaderDefinition& shaderDef = resources.mShaders[users.first].first;

    auto nodesIt    = users.second.begin();
    auto nodesEndIt = users.second.end();
    // skipping the first node.
    ++nodesIt;
    while(nodesIt != nodesEndIt)
    {
      Index iShader = resources.mShaders.Size();
      resources.mShaders.PushBack({shaderDef, Shader()});

      auto& nodes = *nodesIt;
      for(auto& shader : nodes.second)
      {
        *shader = iShader;
      }
      ++nodesIt;
    }
  }
}

SceneDefinition& SceneDefinition::operator=(SceneDefinition&& other)
{
  SceneDefinition temp(std::move(other));
  std::swap(mNodes, temp.mNodes);
  std::swap(mRootNodeIds, temp.mRootNodeIds);
  return *this;
}

bool SceneDefinition::FindNode(const Dali::String& name, UniquePtr<NodeDefinition>** result)
{
  // We're searching from the end assuming a higher probability of operations targeting
  // recently added nodes. (conf., root, which is immovable, cannot be removed, and was
  // the first to be added, is index 0.)
  const uint32_t count = mNodes.Count();
  for(int32_t i = static_cast<int32_t>(count) - 1; i >= 0; --i)
  {
    if(mNodes[i]->mName == name)
    {
      if(result)
      {
        *result = &mNodes[i];
      }
      return true;
    }
  }
  return false;
}

} //namespace DALI_NAMESPACE::Scene3D::Loader
