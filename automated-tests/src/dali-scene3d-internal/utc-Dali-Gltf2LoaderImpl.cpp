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

// Enable debug log for test coverage
#define DEBUG_ENABLED 1

#include <dali-scene3d/integration-api/loader/load-result.h>
#include <dali-scene3d/integration-api/loader/resource-bundle.h>
#include <dali-scene3d/integration-api/loader/scene-definition.h>
#include <dali-scene3d/integration-api/loader/shader-manager.h>
#include <dali-scene3d/internal/loader/gltf2-loader-impl.h>
#include <dali-scene3d/internal/loader/gltf2-util.h>
#include <dali-test-suite-utils.h>
#include <dali-toolkit-test-suite-utils.h>
#include <dali/devel-api/animation/key-frames-devel.h>
#include <dali/integration-api/string-utils.h>
#include <cmath>
#include <string_view>

using namespace Dali;
using namespace Dali::Scene3D::Loader;
using Dali::Integration::ToDaliString;

#define DALI_TEST_THROW(expression, exception, predicate) \
  {                                                       \
    bool daliTestThrowSuccess__ = false;                  \
    try                                                   \
    {                                                     \
      do                                                  \
      {                                                   \
        expression;                                       \
      } while(0);                                         \
      printf("No exception was thrown.\n");               \
    }                                                     \
    catch(std::decay<exception>::type & ex)               \
    {                                                     \
      daliTestThrowSuccess__ = predicate(ex);             \
    }                                                     \
    catch(...)                                            \
    {                                                     \
      printf("Wrong type of exception thrown.\n");        \
    }                                                     \
    DALI_TEST_CHECK(daliTestThrowSuccess__);              \
  }

namespace
{
struct Context
{
  ResourceBundle::PathProvider pathProvider = [](ResourceType::Value type)
  {
    return TEST_RESOURCE_DIR "/";
  };

  ResourceBundle  resources;
  SceneDefinition scene;
  SceneMetadata   metaData;

  Dali::Vector<AnimationDefinition>      animations;
  Dali::Vector<AnimationGroupDefinition> animationGroups;
  Dali::Vector<CameraParameters>         cameras;
  Dali::Vector<LightParameters>          lights;

  LoadResult loadResult{
    resources,
    scene,
    metaData,
    animations,
    animationGroups,
    cameras,
    lights};

  Dali::Scene3D::Loader::Internal::Gltf2LoaderImpl loader;
};

Property::Value ReadKeyFrame(const AnimationDefinition& animation, Index propertyIndex, uint32_t keyIndex)
{
  float           time;
  Property::Value value;
  DevelKeyFrames::GetKeyFrame(animation.GetPropertyAt(propertyIndex).mKeyFrames, keyIndex, time, value);
  return value;
}

struct ExceptionMessageStartsWith
{
  const std::string_view expected;

  bool operator()(const std::runtime_error& e)
  {
    const bool success = (0 == strncmp(e.what(), expected.data(), expected.size()));
    if(!success)
    {
      printf("Expected: %s, got: %s.\n", expected.data(), e.what());
    }
    return success;
  }
};

} // namespace

int UtcDaliGltfLoaderFailedToLoad1(void)
{
  Context ctx;

  DALI_TEST_EQUAL(ctx.loader.LoadModel("non-existent.gltf", ctx.loadResult), false);

  DALI_TEST_EQUAL(0, ctx.scene.GetRoots().Size());
  DALI_TEST_EQUAL(0, ctx.scene.GetNodeCount());

  DALI_TEST_EQUAL(0, ctx.resources.mEnvironmentMaps.Size());
  DALI_TEST_EQUAL(0, ctx.resources.mMaterials.Size());
  DALI_TEST_EQUAL(0, ctx.resources.mMeshes.Size());
  DALI_TEST_EQUAL(0, ctx.resources.mShaders.Size());
  DALI_TEST_EQUAL(0, ctx.resources.mSkeletons.Size());

  DALI_TEST_EQUAL(0, ctx.cameras.Size());
  DALI_TEST_EQUAL(0, ctx.lights.Size());
  DALI_TEST_EQUAL(0, ctx.animations.Size());
  DALI_TEST_EQUAL(0, ctx.animationGroups.Size());

  END_TEST;
}

int UtcDaliGltfLoaderFailedToLoad2(void)
{
  Context ctx;

  try
  {
    DALI_TEST_EQUAL(ctx.loader.LoadModel(TEST_RESOURCE_DIR "/UnsupportedExtension.gltf", ctx.loadResult), false);
  }
  catch(...)
  {
    printf("Unsupported glTF extension required.\n");
  }

  DALI_TEST_EQUAL(0, ctx.scene.GetRoots().Size());
  DALI_TEST_EQUAL(0, ctx.scene.GetNodeCount());

  DALI_TEST_EQUAL(0, ctx.resources.mEnvironmentMaps.Size());
  DALI_TEST_EQUAL(0, ctx.resources.mMaterials.Size());
  DALI_TEST_EQUAL(0, ctx.resources.mMeshes.Size());
  DALI_TEST_EQUAL(0, ctx.resources.mShaders.Size());
  DALI_TEST_EQUAL(0, ctx.resources.mSkeletons.Size());

  DALI_TEST_EQUAL(0, ctx.cameras.Size());
  DALI_TEST_EQUAL(0, ctx.lights.Size());
  DALI_TEST_EQUAL(0, ctx.animations.Size());
  DALI_TEST_EQUAL(0, ctx.animationGroups.Size());

  END_TEST;
}

int UtcDaliGltfLoaderFailedToParse(void)
{
  Context ctx;

  DALI_TEST_EQUAL(ctx.loader.LoadModel(TEST_RESOURCE_DIR "/invalid.gltf", ctx.loadResult), false);

  DALI_TEST_EQUAL(0, ctx.scene.GetRoots().Size());
  DALI_TEST_EQUAL(0, ctx.scene.GetNodeCount());

  DALI_TEST_EQUAL(0, ctx.resources.mEnvironmentMaps.Size());
  DALI_TEST_EQUAL(0, ctx.resources.mMaterials.Size());
  DALI_TEST_EQUAL(0, ctx.resources.mMeshes.Size());
  DALI_TEST_EQUAL(0, ctx.resources.mSkeletons.Size());

  DALI_TEST_EQUAL(0, ctx.cameras.Size());
  DALI_TEST_EQUAL(0, ctx.lights.Size());
  DALI_TEST_EQUAL(0, ctx.animations.Size());
  DALI_TEST_EQUAL(0, ctx.animationGroups.Size());

  END_TEST;
}

int UtcDaliGltfLoaderSuccess1(void)
{
  Context ctx;

  LoadSceneMetadata(TEST_RESOURCE_DIR "/AnimatedCube.metadata", ctx.metaData);

  std::unordered_map<std::string, ImageMetadata> imageMetadataGroundTruth;
  imageMetadataGroundTruth["AnimatedCube_BaseColor.png"]         = ImageMetadata{ImageDimensions(256, 256), Dali::SamplingMode::BOX_THEN_NEAREST};
  imageMetadataGroundTruth["AnimatedCube_MetallicRoughness.png"] = ImageMetadata{ImageDimensions(256, 256), Dali::SamplingMode::NEAREST};

  ctx.metaData.mImageMetadata.ForEach([&](const Dali::String& key, const ImageMetadata& value)
  {
    auto it = imageMetadataGroundTruth.find(std::string(key.CStr()));
    DALI_TEST_CHECK(it != imageMetadataGroundTruth.end());
    if(it != imageMetadataGroundTruth.end())
    {
      DALI_TEST_EQUAL(it->second.mMinSize, value.mMinSize);
      DALI_TEST_EQUAL(it->second.mSamplingMode, value.mSamplingMode);
    }
  });

  ctx.loader.LoadModel(TEST_RESOURCE_DIR "/AnimatedCube.gltf", ctx.loadResult);

  DALI_TEST_EQUAL(1u, ctx.scene.GetRoots().Size());
  DALI_TEST_EQUAL(9u, ctx.scene.GetNodeCount());

  // Default envmap is used
  DALI_TEST_EQUAL(1u, ctx.resources.mEnvironmentMaps.Size());

  ToolkitTestApplication app;

  Customization::Choices choices;
  for(auto iRoot : ctx.scene.GetRoots())
  {
    auto resourceRefs = ctx.resources.CreateRefCounter();
    ctx.scene.CountResourceRefs(iRoot, choices, resourceRefs);
    ctx.resources.mReferenceCounts = std::move(resourceRefs);
    ctx.resources.CountEnvironmentReferences();
    ctx.resources.LoadResources(ctx.pathProvider);
  }

  auto& materials = ctx.resources.mMaterials;
  DALI_TEST_EQUAL(2u, materials.Size());

  // Helper function to create a TextureStage
  auto makeTextureStage = [](uint32_t semantic, const char* uri, SamplerFlags::Type samplerFlags, ImageDimensions dims, SamplingMode::Type samplingMode)
  {
    MaterialDefinition::TextureStage stage;
    stage.mSemantic                    = semantic;
    stage.mTexture.mImageUri           = uri;
    stage.mTexture.mSamplerFlags       = samplerFlags;
    stage.mTexture.mMinImageDimensions = dims;
    stage.mTexture.mSamplingMode       = samplingMode;
    return stage;
  };

  // Helper function to create MaterialDefinition with texture stages
  auto makeMaterial = [&](uint32_t flags, Index envIdx, const Vector4& color, float metallic, float roughness,
                          const Vector4& baseColorFactor, float normalScale, float occlusionStrength,
                          const Vector3& emissiveFactor, float ior, float dielectricSpecular,
                          float specularFactor, const Vector3& specularColorFactor,
                          bool needAlbedo, bool needMetallicRoughness, bool needMetallic, bool needRoughness,
                          bool needNormal, bool doubleSided, Scene3D::Material::AlphaModeType alphaMode,
                          bool isOpaque, bool isMask, bool shadowAvailable,
                          std::vector<std::pair<uint32_t, std::tuple<const char*, SamplerFlags::Type, ImageDimensions, SamplingMode::Type>>> textureStages)
  {
    MaterialDefinition m;
    m.mFlags                        = flags;
    m.mEnvironmentIdx               = envIdx;
    m.mColor                        = color;
    m.mMetallic                     = metallic;
    m.mRoughness                    = roughness;
    m.mBaseColorFactor              = baseColorFactor;
    m.mNormalScale                  = normalScale;
    m.mOcclusionStrength            = occlusionStrength;
    m.mEmissiveFactor               = emissiveFactor;
    m.mIor                          = ior;
    m.mDielectricSpecular           = dielectricSpecular;
    m.mSpecularFactor               = specularFactor;
    m.mSpecularColorFactor          = specularColorFactor;
    m.mNeedAlbedoTexture            = needAlbedo;
    m.mNeedMetallicRoughnessTexture = needMetallicRoughness;
    m.mNeedMetallicTexture          = needMetallic;
    m.mNeedRoughnessTexture         = needRoughness;
    m.mNeedNormalTexture            = needNormal;
    m.mDoubleSided                  = doubleSided;
    m.mAlphaModeType                = alphaMode;
    m.mIsOpaque                     = isOpaque;
    m.mIsMask                       = isMask;
    m.mShadowAvailable              = shadowAvailable;
    for(auto& ts : textureStages)
    {
      m.mTextureStages.PushBack(makeTextureStage(ts.first, std::get<0>(ts.second), std::get<1>(ts.second), std::get<2>(ts.second), std::get<3>(ts.second)));
    }
    return m;
  };

  const auto sampler1 = SamplerFlags::Encode(FilterMode::LINEAR_MIPMAP_LINEAR, FilterMode::LINEAR, WrapMode::CLAMP_TO_EDGE, WrapMode::REPEAT);
  const auto sampler2 = SamplerFlags::Encode(FilterMode::NEAREST_MIPMAP_LINEAR, FilterMode::NEAREST, WrapMode::CLAMP_TO_EDGE, WrapMode::MIRRORED_REPEAT);
  const auto dims     = ImageDimensions(256, 256);

  std::vector<MaterialDefinition> materialGroundTruth;
  materialGroundTruth.push_back(makeMaterial(
    MaterialDefinition::ALBEDO | MaterialDefinition::EMISSIVE | MaterialDefinition::OCCLUSION |
      MaterialDefinition::NORMAL | MaterialDefinition::SPECULAR | MaterialDefinition::SPECULAR_COLOR |
      MaterialDefinition::GLTF_CHANNELS | (0x80 << MaterialDefinition::ALPHA_CUTOFF_SHIFT),
    0, Color::WHITE, 1.f, 0.f, Vector4(1.000, 0.766, 0.336, 1.0), 1.f, 1.f, Vector3(0.2, 0.1, 0.0),
    1.0f, 0.0f, 0.5f, Vector3(0, 0, 1), true, false, false, false, true, false,
    Scene3D::Material::AlphaModeType::MASK, true, true, true,
    {
      {MaterialDefinition::ALBEDO, {"AnimatedCube_BaseColor.png", sampler1, dims, SamplingMode::BOX_THEN_NEAREST}},
      {MaterialDefinition::NORMAL, {"AnimatedCube_BaseColor.png", sampler1, dims, SamplingMode::BOX_THEN_NEAREST}},
      {MaterialDefinition::OCCLUSION, {"AnimatedCube_BaseColor.png", sampler1, dims, SamplingMode::BOX_THEN_NEAREST}},
      {MaterialDefinition::EMISSIVE, {"AnimatedCube_BaseColor.png", sampler1, dims, SamplingMode::BOX_THEN_NEAREST}},
      {MaterialDefinition::SPECULAR, {"AnimatedCube_BaseColor.png", sampler1, dims, SamplingMode::BOX_THEN_NEAREST}},
      {MaterialDefinition::SPECULAR_COLOR, {"AnimatedCube_BaseColor.png", sampler1, dims, SamplingMode::BOX_THEN_NEAREST}},
    }));

  materialGroundTruth.push_back(makeMaterial(
    MaterialDefinition::ALBEDO | MaterialDefinition::METALLIC | MaterialDefinition::ROUGHNESS |
      MaterialDefinition::EMISSIVE | MaterialDefinition::OCCLUSION | MaterialDefinition::NORMAL |
      MaterialDefinition::GLTF_CHANNELS,
    0, Color::WHITE, 1.f, 0.f, Vector4(1.000, 0.766, 0.336, 1.0), 1.f, 1.f, Vector3(0.2, 0.1, 0.0),
    -1.0f, 0.04f, 1.0f, Vector3::ONE, true, true, false, false, true, false,
    Scene3D::Material::AlphaModeType::OPAQUE, true, false, true,
    {
      {MaterialDefinition::ALBEDO, {"AnimatedCube_BaseColor.png", sampler1, dims, SamplingMode::BOX_THEN_NEAREST}},
      {MaterialDefinition::METALLIC | MaterialDefinition::ROUGHNESS, {"AnimatedCube_MetallicRoughness.png", sampler2, dims, SamplingMode::NEAREST}},
      {MaterialDefinition::NORMAL, {"AnimatedCube_BaseColor.png", sampler1, dims, SamplingMode::BOX_THEN_NEAREST}},
      {MaterialDefinition::OCCLUSION, {"AnimatedCube_BaseColor.png", sampler1, dims, SamplingMode::BOX_THEN_NEAREST}},
      {MaterialDefinition::EMISSIVE, {"AnimatedCube_BaseColor.png", sampler1, dims, SamplingMode::BOX_THEN_NEAREST}},
    }));

  auto iMaterial = materials.begin();
  for(auto& m : materialGroundTruth)
  {
    printf("material %ld\n", iMaterial - materials.begin());
    auto& md = iMaterial->first;
    DALI_TEST_EQUAL(md.mFlags, m.mFlags);
    DALI_TEST_EQUAL(md.mEnvironmentIdx, m.mEnvironmentIdx);
    DALI_TEST_EQUAL(md.mColor, m.mColor);
    DALI_TEST_EQUAL(md.mMetallic, m.mMetallic);
    DALI_TEST_EQUAL(md.mRoughness, m.mRoughness);
    DALI_TEST_EQUAL(md.mBaseColorFactor, m.mBaseColorFactor);
    DALI_TEST_EQUAL(md.mNormalScale, m.mNormalScale);
    DALI_TEST_EQUAL(md.mOcclusionStrength, m.mOcclusionStrength);
    DALI_TEST_EQUAL(md.mEmissiveFactor, m.mEmissiveFactor);
    DALI_TEST_EQUAL(md.mIor, m.mIor);
    DALI_TEST_EQUAL(md.mDielectricSpecular, m.mDielectricSpecular);
    DALI_TEST_EQUAL(md.mSpecularFactor, m.mSpecularFactor);
    DALI_TEST_EQUAL(md.mSpecularColorFactor, m.mSpecularColorFactor);
    DALI_TEST_EQUAL(md.mNeedAlbedoTexture, m.mNeedAlbedoTexture);
    DALI_TEST_EQUAL(md.mNeedMetallicRoughnessTexture, m.mNeedMetallicRoughnessTexture);
    DALI_TEST_EQUAL(md.mNeedMetallicTexture, m.mNeedMetallicTexture);
    DALI_TEST_EQUAL(md.mNeedRoughnessTexture, m.mNeedRoughnessTexture);
    DALI_TEST_EQUAL(md.mNeedNormalTexture, m.mNeedNormalTexture);
    DALI_TEST_EQUAL(md.mAlphaModeType, m.mAlphaModeType);
    DALI_TEST_EQUAL(md.mIsOpaque, m.mIsOpaque);
    DALI_TEST_EQUAL(md.mIsMask, m.mIsMask);

    DALI_TEST_EQUAL(md.mTextureStages.Size(), m.mTextureStages.Size());
    auto iTexture = md.mTextureStages.begin();
    for(auto& ts : m.mTextureStages)
    {
      printf("texture %ld\n", iTexture - md.mTextureStages.begin());
      DALI_TEST_EQUAL(iTexture->mSemantic, ts.mSemantic);
      DALI_TEST_EQUAL(iTexture->mTexture.mImageUri, ts.mTexture.mImageUri);
      DALI_TEST_EQUAL(uint32_t(iTexture->mTexture.mSamplerFlags), uint32_t(ts.mTexture.mSamplerFlags)); // don't interpret it as a character
      DALI_TEST_EQUAL(iTexture->mTexture.mMinImageDimensions, ts.mTexture.mMinImageDimensions);
      DALI_TEST_EQUAL(iTexture->mTexture.mSamplingMode, ts.mTexture.mSamplingMode);

      ++iTexture;
    }
    ++iMaterial;
  }

  auto& meshes = ctx.resources.mMeshes;
  DALI_TEST_EQUAL(2u, meshes.Size());

  using Blob     = MeshDefinition::Blob;
  using Accessor = MeshDefinition::Accessor;
  MeshDefinition meshGroundTruth[]{
    {
      {},
      0,
      Geometry::TRIANGLES,
      "AnimatedCube.bin",
      Accessor{Blob{0, 0}, {}},
      Accessor{Blob{0, 0}, {}},
      Accessor{Blob{0, 0}, {}},
      Accessor{Blob{0, 0}, {}},
    },
    {
      {},
      0,
      Geometry::TRIANGLES,
      "AnimatedCube.bin",
      Accessor{Blob{0, 0}, {}},
      Accessor{Blob{0, 0}, {}},
      Accessor{Blob{0, 0}, {}},
      Accessor{Blob{0, 0}, {}},
    },
  };
  meshGroundTruth[0].mColors.PushBack(Accessor{Blob{0, 0}, {}});
  meshGroundTruth[0].mTexCoords.PushBack(Accessor{Blob{0, 0}, {}});
  meshGroundTruth[1].mColors.PushBack(Accessor{Blob{0, 0}, {}});
  meshGroundTruth[1].mTexCoords.PushBack(Accessor{Blob{0, 0}, {}});

  auto iMesh = meshes.begin();
  for(auto& m : meshGroundTruth)
  {
    printf("mesh %ld\n", iMesh - meshes.begin());

    auto& md = iMesh->first;
    DALI_TEST_EQUAL(md.mFlags, m.mFlags);
    DALI_TEST_EQUAL(md.mPrimitiveType, m.mPrimitiveType);

    DALI_TEST_EQUAL((md.mIndices).IsDefined(), (m.mIndices).IsDefined());
    DALI_TEST_EQUAL((md.mIndices).mBlob.IsDefined(), (m.mIndices).mBlob.IsDefined());

    DALI_TEST_EQUAL((md.mPositions).IsDefined(), (m.mPositions).IsDefined());
    DALI_TEST_EQUAL((md.mPositions).mBlob.IsDefined(), (m.mPositions).mBlob.IsDefined());

    DALI_TEST_EQUAL((md.mNormals).IsDefined(), (m.mNormals).IsDefined());
    DALI_TEST_EQUAL((md.mNormals).mBlob.IsDefined(), (m.mNormals).mBlob.IsDefined());

    DALI_TEST_EQUAL((md.mTangents).IsDefined(), (m.mTangents).IsDefined());
    DALI_TEST_EQUAL((md.mTangents).mBlob.IsDefined(), (m.mTangents).mBlob.IsDefined());

    DALI_TEST_EQUAL(md.mTexCoords.Empty(), m.mTexCoords.Empty());
    DALI_TEST_EQUAL(md.mColors.Empty(), m.mColors.Empty());

    DALI_TEST_EQUAL(md.mJoints.Empty(), (m.mJoints.Empty()));
    DALI_TEST_EQUAL(md.mWeights.Empty(), (m.mWeights.Empty()));

    DALI_TEST_EQUAL(md.mBlendShapeHeader.IsDefined(), m.mBlendShapeHeader.IsDefined());

    ++iMesh;
  }

  DALI_TEST_EQUAL(0u, ctx.resources.mSkeletons.Size());

  DALI_TEST_EQUAL(6u, ctx.cameras.Size());
  DALI_TEST_EQUAL(0u, ctx.lights.Size());
  DALI_TEST_EQUAL(1u, ctx.animations.Size());
  DALI_TEST_EQUAL(0u, ctx.animationGroups.Size());

  END_TEST;
}

int UtcDaliGltfLoaderSuccess2(void)
{
  Context ctx;

  ctx.loader.LoadModel(TEST_RESOURCE_DIR "/AnimatedCubeStride.gltf", ctx.loadResult);

  DALI_TEST_EQUAL(1u, ctx.scene.GetRoots().Size());
  DALI_TEST_EQUAL(1u, ctx.scene.GetNodeCount());

  ToolkitTestApplication app;

  Customization::Choices choices;
  for(auto iRoot : ctx.scene.GetRoots())
  {
    auto resourceRefs = ctx.resources.CreateRefCounter();
    ctx.scene.CountResourceRefs(iRoot, choices, resourceRefs);
    ctx.resources.mReferenceCounts = std::move(resourceRefs);
    ctx.resources.LoadResources(ctx.pathProvider);
  }

  DALI_TEST_EQUAL(true, ctx.resources.mMeshes[0u].first.mPositions.IsDefined());
  DALI_TEST_EQUAL(432, ctx.resources.mMeshes[0u].first.mPositions.mBlob.mLength);

  END_TEST;
}

int UtcDaliGltfLoaderSuccessShort(void)
{
  ToolkitTestApplication app;

  const std::string resourcePath = TEST_RESOURCE_DIR "/";
  auto              pathProvider = [resourcePath](ResourceType::Value)
  {
    return resourcePath;
  };

  Customization::Choices choices;
  for(auto modelName : {
        "2CylinderEngine",
        "AnimatedMorphCube",
        "AnimatedMorphCubeAnimateNonZeroFrame",
        "AnimatedMorphSphere",
        "AnimatedTriangle",
        "BoxAnimated",
        "CesiumMan",
        "CesiumMilkTruck",
        "EnvironmentTest",
        "MetalRoughSpheres",
        "MorphPrimitivesTest",
        "MRendererTest",
        "SimpleSparseAccessor",
        "TextureTransformMultiTest",
        "AnimatedCube",
        /**
         * For the Avocado glTF file and its Assets
         * Donated by Microsoft for glTF testing
         * Take from https://github.com/KhronosGroup/glTF-Sample-Models/blob/master/2.0/Avocado/glTF-Quantized
         */
        "AvocadoQuantized",
        /**
         * For the AnimatedMorphCube glTF file and its Assets
         * Donated by Microsoft for glTF testing
         * Take from https://github.com/KhronosGroup/glTF-Sample-Models/blob/master/2.0/AnimatedMorphCube/glTF-Quantized
         */
        "AnimatedMorphCubeQuantized",
        /**
         * For the MorphPrimitivesTest glTF file and its Assets
         * Created by @ft-lab
         * Licensed under the terms of the CC BY 4.0 license: https://creativecommons.org/licenses/by/4.0/
         * Take from https://github.com/KhronosGroup/glTF-Sample-Models/tree/master/2.0/MorphPrimitivesTest/glTF
         * Modified using gltfpack 0.18.
         */
        "MorphPrimitivesTestQuantized",
        /**
         * For the CesiumMilkTruck glTF file and its Assets
         * Donated by Cesium for glTF testing
         * Licensed under the terms of the CC BY 4.0 license: http://creativecommons.org/licenses/by/4.0/
         * Take from https://github.com/KhronosGroup/glTF-Sample-Models/tree/master/2.0/CesiumMilkTruck/glTF
         * Modified using gltfpack 0.18.
         */
        "CesiumMilkTruckQuantized",
      })
  {
    Context ctx;

    auto& resources = ctx.resources;
    resources.mEnvironmentMaps.PushBack({});

    printf("%s\n", modelName);
    ctx.loader.LoadModel(ToDaliString(resourcePath + modelName + ".gltf"), ctx.loadResult);
    DALI_TEST_CHECK(ctx.scene.GetNodeCount() > 0);

    auto& scene = ctx.scene;
    for(auto iRoot : scene.GetRoots())
    {
      struct Visitor : NodeDefinition::IVisitor
      {
        struct ResourceReceiver : IResourceReceiver
        {
          std::vector<bool> mCounts;

          void Register(ResourceType::Value type, Index id) override
          {
            if(type == ResourceType::Mesh)
            {
              mCounts[id] = true;
            }
          }
        } receiver;

        void Start(NodeDefinition& n) override
        {
          for(auto& renderable : n.mRenderables)
          {
            renderable->RegisterResources(receiver);
          }
        }

        void Finish(NodeDefinition& n) override
        {
        }
      } visitor;
      visitor.receiver.mCounts.resize(resources.mMeshes.Size(), false);

      scene.Visit(iRoot, choices, visitor);
      for(uint32_t i0 = 0, i1 = resources.mMeshes.Size(); i0 < i1; ++i0)
      {
        if(visitor.receiver.mCounts[i0])
        {
          auto raw = resources.mMeshes[i0].first.LoadRaw(ToDaliString(resourcePath), resources.mBuffers);
          DALI_TEST_CHECK(!raw.mAttribs.Empty());

          resources.mMeshes[i0].second = resources.mMeshes[i0].first.Load(std::move(raw));
          DALI_TEST_CHECK(resources.mMeshes[i0].second.geometry);
        }
      }
    }
  }

  END_TEST;
}

int UtcDaliGltfLoaderMRendererTest(void)
{
  Context ctx;
  auto&   resources = ctx.resources;

  ctx.loader.LoadModel(TEST_RESOURCE_DIR "/MRendererTest.gltf", ctx.loadResult);

  auto& scene = ctx.scene;
  auto& roots = scene.GetRoots();
  DALI_TEST_EQUAL(roots.Size(), 1u);
  DALI_TEST_EQUAL(scene.GetNode(roots[0])->mName, "RootNode");
  DALI_TEST_EQUAL(scene.GetNode(roots[0])->mScale, Vector3(1.0f, 1.0f, 1.0f));

  DALI_TEST_EQUAL(scene.GetNodeCount(), 1u);

  Scene3D::Loader::ShaderManagerPtr shaderManager = Scene3D::Loader::ShaderManager::New();
  ViewProjection                    viewProjection;
  Transforms                        xforms{
    MatrixStack{},
    viewProjection};
  NodeDefinition::CreateParams nodeParams{
    resources,
    xforms,
    shaderManager,
  };

  Customization::Choices choices;

  ToolkitTestApplication app;

  Actor root = Actor::New();
  SetActorCentered(root);
  for(auto iRoot : roots)
  {
    auto resourceRefs = resources.CreateRefCounter();
    scene.CountResourceRefs(iRoot, choices, resourceRefs);
    ctx.resources.mReferenceCounts = std::move(resourceRefs);
    ctx.resources.CountEnvironmentReferences();
    ctx.resources.LoadResources(ctx.pathProvider);
    if(auto actor = scene.CreateNodes(iRoot, choices, nodeParams))
    {
      scene.ConfigureSkinningShaders(resources, actor, std::move(nodeParams.mSkinnables));
      scene.ApplyConstraints(actor, std::move(nodeParams.mConstrainables));
      root.Add(actor);
    }
  }

  DALI_TEST_EQUAL(root.GetChildCount(), 1u);
  Actor child = root.GetChildAt(0);

  DALI_TEST_EQUAL(child.GetProperty(Actor::Property::NAME).Get<Dali::String>(), Dali::String("RootNode"));
  DALI_TEST_EQUAL(child.GetProperty(Actor::Property::SCALE).Get<Vector3>(), Vector3(1.0f, 1.0f, 1.0f));
  DALI_TEST_EQUAL(child.GetRendererCount(), 1u);
  DALI_TEST_EQUAL(child.GetRendererAt(0).GetTextures().GetTextureCount(), 5u);

  DALI_TEST_EQUAL(child.GetRendererCount(), 1u);
  DALI_TEST_EQUAL(child.GetRendererAt(0u).GetProperty<decltype(BlendMode::ON)>(Renderer::Property::BLEND_MODE), BlendMode::ON);

  END_TEST;
}

int UtcDaliGltfLoaderAnimationLoadingTest(void)
{
  ToolkitTestApplication app;
  Context                ctx;

  auto& resources = ctx.resources;

  ctx.loader.LoadModel(TEST_RESOURCE_DIR "/CesiumMan_e.gltf", ctx.loadResult);

  auto& scene = ctx.scene;
  auto& roots = scene.GetRoots();
  DALI_TEST_EQUAL(roots.Size(), 1u);

  Scene3D::Loader::ShaderManagerPtr shaderManager = Scene3D::Loader::ShaderManager::New();
  ViewProjection                    viewProjection;
  Transforms                        xforms{
    MatrixStack{},
    viewProjection};
  NodeDefinition::CreateParams nodeParams{
    resources,
    xforms,
    shaderManager,
  };

  Customization::Choices choices;

  Actor root = Actor::New();
  SetActorCentered(root);
  for(auto iRoot : roots)
  {
    auto resourceRefs = resources.CreateRefCounter();
    scene.CountResourceRefs(iRoot, choices, resourceRefs);
    resources.mReferenceCounts = std::move(resourceRefs);
    resources.CountEnvironmentReferences();
    resources.LoadResources(ctx.pathProvider);
    if(auto actor = scene.CreateNodes(iRoot, choices, nodeParams))
    {
      scene.ConfigureSkinningShaders(resources, actor, std::move(nodeParams.mSkinnables));
      scene.ApplyConstraints(actor, std::move(nodeParams.mConstrainables));
      root.Add(actor);
    }
  }

  DALI_TEST_EQUAL(ctx.loadResult.mAnimationDefinitions.Size(), 1u);
  DALI_TEST_EQUAL(ctx.loadResult.mAnimationDefinitions[0].GetPropertyCount(), 57u);

  uint32_t id = ctx.loadResult.mScene.GetNode(ctx.loadResult.mAnimationDefinitions[0].GetPropertyAt(0).mNodeIndex)->mNodeId;
  DALI_TEST_EQUAL(id, root.FindChildByName("Skeleton_torso_joint_1").GetProperty<int32_t>(Dali::Actor::Property::ID));

  END_TEST;
}

int UtcDaliGltfLoaderImageFromBufferView(void)
{
  Context ctx;

  auto& resources = ctx.resources;

  ctx.loader.LoadModel(TEST_RESOURCE_DIR "/EnvironmentTest_b.gltf", ctx.loadResult);

  auto& scene = ctx.scene;
  auto& roots = scene.GetRoots();
  DALI_TEST_EQUAL(roots.Size(), 1u);

  Scene3D::Loader::ShaderManagerPtr shaderManager = Scene3D::Loader::ShaderManager::New();
  ViewProjection                    viewProjection;
  Transforms                        xforms{
    MatrixStack{},
    viewProjection};
  NodeDefinition::CreateParams nodeParams{
    resources,
    xforms,
    shaderManager,
  };

  Customization::Choices choices;

  ToolkitTestApplication app;

  Actor root = Actor::New();
  SetActorCentered(root);
  for(auto iRoot : roots)
  {
    auto resourceRefs = resources.CreateRefCounter();
    scene.CountResourceRefs(iRoot, choices, resourceRefs);
    resources.mReferenceCounts = std::move(resourceRefs);
    resources.CountEnvironmentReferences();
    resources.LoadResources(ctx.pathProvider);
    if(auto actor = scene.CreateNodes(iRoot, choices, nodeParams))
    {
      scene.ConfigureSkinningShaders(resources, actor, std::move(nodeParams.mSkinnables));
      scene.ApplyConstraints(actor, std::move(nodeParams.mConstrainables));
      root.Add(actor);
    }
  }

  DALI_TEST_CHECK(resources.mMaterials[0].second.GetTextureCount() > 1);
  DALI_TEST_EQUAL(resources.mMaterials[0].second.GetTexture(0).GetWidth(), 256);
  DALI_TEST_EQUAL(resources.mMaterials[0].second.GetTexture(0).GetHeight(), 256);

  END_TEST;
}

int UtcDaliGltfLoaderUint8Indices(void)
{
  Context ctx;

  auto& resources = ctx.resources;

  ctx.loader.LoadModel(TEST_RESOURCE_DIR "/AlphaBlendModeTest.gltf", ctx.loadResult);

  auto& scene = ctx.scene;
  auto& roots = scene.GetRoots();
  DALI_TEST_EQUAL(roots.Size(), 1u);

  Scene3D::Loader::ShaderManagerPtr shaderManager = Scene3D::Loader::ShaderManager::New();
  ViewProjection                    viewProjection;
  Transforms                        xforms{
    MatrixStack{},
    viewProjection};
  NodeDefinition::CreateParams nodeParams{
    resources,
    xforms,
    shaderManager,
  };

  Customization::Choices choices;

  ToolkitTestApplication app;

  Actor root = Actor::New();
  SetActorCentered(root);
  for(auto iRoot : roots)
  {
    auto resourceRefs = resources.CreateRefCounter();
    scene.CountResourceRefs(iRoot, choices, resourceRefs);
    resources.mReferenceCounts = std::move(resourceRefs);
    resources.CountEnvironmentReferences();
    resources.LoadResources(ctx.pathProvider);
    if(auto actor = scene.CreateNodes(iRoot, choices, nodeParams))
    {
      scene.ConfigureSkinningShaders(resources, actor, std::move(nodeParams.mSkinnables));
      scene.ApplyConstraints(actor, std::move(nodeParams.mConstrainables));
      root.Add(actor);
    }
  }

  DALI_TEST_CHECK(root.FindChildByName("Bed"));
  DALI_TEST_CHECK(root.FindChildByName("DecalBlend"));
  DALI_TEST_CHECK(root.FindChildByName("DecalOpaque"));

  END_TEST;
}

int UtcDaliGltfLoaderQuantizedMesh(void)
{
  Context ctx;

  auto& resources = ctx.resources;

  /**
   * For the Avocado glTF file and its Assets
   * Donated by Microsoft for glTF testing
   * Take from https://github.com/KhronosGroup/glTF-Sample-Models/blob/master/2.0/Avocado/glTF-Quantized
   */
  ctx.loader.LoadModel(TEST_RESOURCE_DIR "/AvocadoQuantized.gltf", ctx.loadResult);

  auto& scene = ctx.scene;
  DALI_TEST_EQUAL(1u, scene.GetRoots().Size());
  DALI_TEST_EQUAL(1u, scene.GetNodeCount());

  auto& roots = scene.GetRoots();
  DALI_TEST_EQUAL(roots.Size(), 1u);

  Scene3D::Loader::ShaderManagerPtr shaderManager = Scene3D::Loader::ShaderManager::New();
  ViewProjection                    viewProjection;
  Transforms                        xforms{
    MatrixStack{},
    viewProjection};
  NodeDefinition::CreateParams nodeParams{
    resources,
    xforms,
    shaderManager,
  };

  Customization::Choices choices;

  ToolkitTestApplication app;

  Actor root = Actor::New();
  SetActorCentered(root);
  for(auto iRoot : roots)
  {
    auto resourceRefs = resources.CreateRefCounter();
    scene.CountResourceRefs(iRoot, choices, resourceRefs);
    resources.mReferenceCounts = std::move(resourceRefs);
    resources.CountEnvironmentReferences();
    resources.LoadResources(ctx.pathProvider);
    if(auto actor = scene.CreateNodes(iRoot, choices, nodeParams))
    {
      scene.ConfigureSkinningShaders(resources, actor, std::move(nodeParams.mSkinnables));
      scene.ApplyConstraints(actor, std::move(nodeParams.mConstrainables));
      root.Add(actor);
    }
  }

  auto& meshes = ctx.resources.mMeshes;
  DALI_TEST_EQUAL(1u, meshes.Size());

  auto& md = meshes[0u].first;

  DALI_TEST_EQUAL(MeshDefinition::Flags::U16_POSITION | MeshDefinition::Flags::S8_NORMAL | MeshDefinition::Flags::S8_TANGENT | MeshDefinition::Flags::U16_TEXCOORD, md.mFlags);

  DALI_TEST_EQUAL(true, md.mPositions.IsDefined());
  DALI_TEST_EQUAL(false, md.mPositions.mNormalized);
  DALI_TEST_EQUAL(sizeof(uint16_t) * 3, md.mPositions.mBlob.mElementSizeHint);
  DALI_TEST_EQUAL(true, md.mPositions.mBlob.IsDefined());
  DALI_TEST_EQUAL(2436, md.mPositions.mBlob.mLength);
  DALI_TEST_EQUAL(3u, md.mPositions.mBlob.mMin.Size());
  DALI_TEST_EQUAL(0.0f, md.mPositions.mBlob.mMin[0]);
  DALI_TEST_EQUAL(0.0f, md.mPositions.mBlob.mMin[1]);
  DALI_TEST_EQUAL(0.0f, md.mPositions.mBlob.mMin[2]);
  DALI_TEST_EQUAL(3u, md.mPositions.mBlob.mMax.Size());
  DALI_TEST_EQUAL(11086.0f, md.mPositions.mBlob.mMax[0]);
  DALI_TEST_EQUAL(16383.0f, md.mPositions.mBlob.mMax[1]);
  DALI_TEST_EQUAL(7194.0f, md.mPositions.mBlob.mMax[2]);

  DALI_TEST_EQUAL(true, md.mNormals.IsDefined());
  DALI_TEST_EQUAL(true, md.mNormals.mNormalized);
  DALI_TEST_EQUAL(sizeof(int8_t) * 3, md.mNormals.mBlob.mElementSizeHint);
  DALI_TEST_EQUAL(true, md.mNormals.mBlob.IsDefined());
  DALI_TEST_EQUAL(1218, md.mNormals.mBlob.mLength);
  DALI_TEST_EQUAL(0u, md.mNormals.mBlob.mMin.Size());
  DALI_TEST_EQUAL(0u, md.mNormals.mBlob.mMax.Size());

  DALI_TEST_EQUAL(true, md.mTangents.IsDefined());
  DALI_TEST_EQUAL(true, md.mTangents.mNormalized);
  DALI_TEST_EQUAL(Property::VECTOR4, md.mTangentType);
  DALI_TEST_EQUAL(sizeof(int8_t) * 4, md.mTangents.mBlob.mElementSizeHint);
  DALI_TEST_EQUAL(true, md.mTangents.mBlob.IsDefined());
  DALI_TEST_EQUAL(1624, md.mTangents.mBlob.mLength);
  DALI_TEST_EQUAL(0u, md.mTangents.mBlob.mMin.Size());
  DALI_TEST_EQUAL(0u, md.mTangents.mBlob.mMax.Size());

  DALI_TEST_EQUAL(false, md.mTexCoords.Empty());
  DALI_TEST_EQUAL(true, md.mTexCoords[0].IsDefined());
  DALI_TEST_EQUAL(false, md.mTexCoords[0].mNormalized);
  DALI_TEST_EQUAL(sizeof(uint16_t) * 2, md.mTexCoords[0].mBlob.mElementSizeHint);
  DALI_TEST_EQUAL(true, md.mTexCoords[0].mBlob.IsDefined());
  DALI_TEST_EQUAL(1624, md.mTexCoords[0].mBlob.mLength);
  DALI_TEST_EQUAL(0u, md.mTexCoords[0].mBlob.mMin.Size());
  DALI_TEST_EQUAL(0u, md.mTexCoords[0].mBlob.mMax.Size());

  END_TEST;
}

int UtcDaliGltfLoaderTextureTransform(void)
{
  Context ctx;

  auto& resources = ctx.resources;

  /**
   * For the Avocado glTF file and its Assets
   * Donated by Microsoft for glTF testing
   * Take from https://github.com/KhronosGroup/glTF-Sample-Models/blob/master/2.0/Avocado/glTF-Quantized
   */
  ctx.loader.LoadModel(TEST_RESOURCE_DIR "/AvocadoQuantized.gltf", ctx.loadResult);

  auto& scene = ctx.scene;
  DALI_TEST_EQUAL(1u, scene.GetRoots().Size());
  DALI_TEST_EQUAL(1u, scene.GetNodeCount());

  ToolkitTestApplication app;

  Customization::Choices choices;
  for(auto iRoot : scene.GetRoots())
  {
    auto resourceRefs = resources.CreateRefCounter();
    scene.CountResourceRefs(iRoot, choices, resourceRefs);
    resources.mReferenceCounts = std::move(resourceRefs);
    resources.CountEnvironmentReferences();
    resources.LoadResources(ctx.pathProvider);
  }

  auto& materials = resources.mMaterials;
  DALI_TEST_EQUAL(1u, materials.Size());

  auto  iMaterial = materials.begin();
  auto& md        = iMaterial->first;

  DALI_TEST_EQUAL(3u, md.mTextureStages.Size());

  Matrix3 textureTransformGroundTruth(0.000238f, 0.0f, 0.0f, 0.0f, 0.000242f, 0.0f, 0.00678f, 0.002982f, 1.0f);
  DALI_TEST_EQUALS(md.mTextureStages[0].mTexture.mTransform, textureTransformGroundTruth, 0.01f, TEST_LOCATION);
  DALI_TEST_EQUALS(md.mTextureStages[1].mTexture.mTransform, textureTransformGroundTruth, 0.01f, TEST_LOCATION);
  DALI_TEST_EQUALS(md.mTextureStages[2].mTexture.mTransform, textureTransformGroundTruth, 0.01f, TEST_LOCATION);

  END_TEST;
}

int UtcDaliGltfDocumentRejectsIncompleteReferences(void)
{
  namespace Gltf          = Dali::Scene3D::Loader::Internal::Gltf2Util;
  const char* documents[] = {
    "[]",
    "{}",
    R"({"asset":{"version":"2.0"},"scenes":[{}],"scene":1})",
    R"({"asset":{"version":"2.0"},"meshes":[{"primitives":[{"mode":8,"attributes":{}}]}]})",
    R"({"asset":{"version":"2.0"},"meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}]})",
    R"({"asset":{"version":"2.0"},"meshes":[{"weights":[0],"primitives":[{"attributes":{},"targets":[{},{}]}]}]})",
    R"({"asset":{"version":"2.0"},"accessors":[{"componentType":5126,"count":3,"type":"VEC3"},{"componentType":5126,"count":2,"type":"VEC3"}],"meshes":[{"primitives":[{"attributes":{"POSITION":0},"targets":[{"POSITION":1}]}]}]})",
    R"({"asset":{"version":"2.0"},"animations":[{"samplers":[],"channels":[{"sampler":0,"target":{"node":0,"path":"translation"}}]}]})",
    R"({"asset":{"version":"2.0"},"nodes":[{}],"skins":[{"joints":[1]}]})",
  };

  for(const char* source : documents)
  {
    tet_infoline(source);
    json::Document root;
    DALI_TEST_CHECK(root.Parse(source));
    gltf2::Document document;
    bool            rendererModel = false;
    DALI_TEST_CHECK(!Gltf::GenerateDocument(root, document, rendererModel));
  }
  END_TEST;
}

int UtcDaliGltfAnimationUsesIndependentBuffers(void)
{
  ToolkitTestApplication application;
  namespace Gltf = Dali::Scene3D::Loader::Internal::Gltf2Util;

  // Buffer 0 holds timestamps (0 and 2). Buffer 1 holds two Vector3 translations.
  // Only the translation channel has complete samples within both views.
  const char source[] = R"({
    "asset":{"version":"2.0"},
    "scene":0,
    "scenes":[{"nodes":[0]}],
    "nodes":[{"name":"animated"}],
    "buffers":[
      {"uri":"data:application/octet-stream;base64,AAAAAAAAAEA=","byteLength":8},
      {"uri":"data:application/octet-stream;base64,AACAPwAAAAAAAAAAAABAQAAAAAAAAAAA","byteLength":24},
      {"uri":"unavailable-animation-buffer.bin","byteLength":24},
      {"uri":"data:application/octet-stream;base64,AA==","byteLength":24}
    ],
    "bufferViews":[{"buffer":0,"byteLength":8},{"buffer":1,"byteLength":24},
                   {"buffer":2,"byteLength":24},{"buffer":3,"byteLength":24},
                   {"buffer":0,"byteLength":4},{"buffer":1,"byteLength":20}],
    "accessors":[
      {"bufferView":0,"componentType":5126,"count":2,"type":"SCALAR"},
      {"bufferView":1,"componentType":5126,"count":2,"type":"VEC3"},
      {"bufferView":2,"componentType":5126,"count":2,"type":"VEC3"},
      {"bufferView":3,"componentType":5126,"count":2,"type":"VEC3"},
      {"bufferView":1,"componentType":5126,"count":1,"type":"VEC3"},
      {"bufferView":4,"componentType":5126,"count":2,"type":"SCALAR"},
      {"bufferView":5,"componentType":5126,"count":2,"type":"VEC3"}
    ],
    "animations":[{"name":"Move",
      "samplers":[{"input":0,"output":2},{"input":0,"output":3},{"input":0,"output":4},
                  {"input":5,"output":1},{"input":0,"output":6},{"input":0,"output":1}],
      "channels":[{"sampler":0,"target":{"node":0,"path":"scale"}},
                  {"sampler":1,"target":{"node":0,"path":"scale"}},
                  {"sampler":2,"target":{"node":0,"path":"scale"}},
                  {"sampler":3,"target":{"node":0,"path":"scale"}},
                  {"sampler":4,"target":{"node":0,"path":"scale"}},
                  {"sampler":5,"target":{"node":0,"path":"translation"}}]
    }]
  })";

  json::Document root;
  DALI_TEST_CHECK(root.Parse(source));
  gltf2::Document document;
  bool            rendererModel = false;
  DALI_TEST_CHECK(Gltf::GenerateDocument(root, document, rendererModel));
  Context                 context;
  Gltf::ConversionContext conversion{context.loadResult, "", INVALID_INDEX, {}, {}};
  Gltf::ConvertGltfToContext(document, conversion, rendererModel);
  DALI_TEST_EQUALS(context.scene.GetNodeCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(context.animations.Count(), 1u, TEST_LOCATION);
  const auto& animation = context.animations[0];
  DALI_TEST_EQUALS(animation.GetPropertyCount(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(animation.GetDuration(), 2.0f, TEST_LOCATION);
  END_TEST;
}

int UtcDaliGltfAnimationValidatesChannelAccessors(void)
{
  ToolkitTestApplication application;
  namespace Gltf = Dali::Scene3D::Loader::Internal::Gltf2Util;
  using Channel  = gltf2::Animation::Channel;

  auto propertyCount = [](const char* model, auto changeFirstChannel)
  {
    const std::string path   = std::string(TEST_RESOURCE_DIR) + "/" + model;
    const auto        source = LoadTextFile(path.c_str());
    json::Document    root;
    DALI_TEST_CHECK(root.Parse(std::string_view(source.CStr(), source.Size())));
    gltf2::Document document;
    bool            rendererModel = false;
    if(!Gltf::GenerateDocument(root, document, rendererModel))
    {
      return INVALID_INDEX;
    }
    changeFirstChannel(document.mAnimations.at(0).mChannels.at(0));
    Context                 context;
    Gltf::ConversionContext conversion{context.loadResult, TEST_RESOURCE_DIR "/", INVALID_INDEX, {}, {}};
    Gltf::ConvertGltfToContext(document, conversion, rendererModel);
    return context.animations[0].GetPropertyCount();
  };

  const char* rotation  = "AnimatedTriangle.gltf";
  const char* wheels    = "CesiumMilkTruckQuantized.gltf";
  const char* weights   = "AnimatedMorphCubeQuantized.gltf";
  auto        unchanged = [](Channel&) {};
  DALI_TEST_EQUALS(propertyCount(rotation, unchanged), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(propertyCount(wheels, unchanged), 2u, TEST_LOCATION);
  DALI_TEST_EQUALS(propertyCount(weights, unchanged), 2u, TEST_LOCATION);

  using Component = gltf2::Component;
  using Shape     = gltf2::AccessorType;
  using Target    = Channel::Target;
  DALI_TEST_EQUALS(propertyCount(rotation, [](Channel& c)
  { c.mSampler->mInput->mComponentType = Component::UNSIGNED_INT; }),
                   0u, TEST_LOCATION);
  DALI_TEST_EQUALS(propertyCount(rotation, [](Channel& c)
  { c.mSampler->mInput->mType = Shape::VEC2; }),
                   0u, TEST_LOCATION);
  DALI_TEST_EQUALS(propertyCount(rotation, [](Channel& c)
  { c.mSampler->mOutput->mNormalized = true; }),
                   0u, TEST_LOCATION);
  DALI_TEST_EQUALS(propertyCount(rotation, [](Channel& c)
  { c.mSampler->mOutput->mType = Shape::SCALAR; }),
                   0u, TEST_LOCATION);
  DALI_TEST_EQUALS(propertyCount(rotation, [](Channel& c)
  { c.mTarget.mPath = Target::INVALID; }),
                   0u, TEST_LOCATION);
  DALI_TEST_EQUALS(propertyCount(rotation, [](Channel& c)
  {
    c.mSampler->mInterpolation = gltf2::Animation::Sampler::Interpolation::CUBICSPLINE;
  }),
                   0u, TEST_LOCATION);

  // The other wheel still animates when the first wheel's integer output is unnormalized.
  DALI_TEST_EQUALS(propertyCount(wheels, [](Channel& c)
  { c.mSampler->mOutput->mNormalized = false; }),
                   1u, TEST_LOCATION);
  DALI_TEST_EQUALS(propertyCount(weights, [](Channel& c)
  { c.mSampler->mOutput->mCount = c.mSampler->mInput->mCount; }),
                   0u, TEST_LOCATION);
  DALI_TEST_EQUALS(propertyCount(weights, [](Channel& c)
  { --c.mSampler->mOutput->mCount; }),
                   0u, TEST_LOCATION);
  // A mesh without morph targets cannot use a weights channel.
  DALI_TEST_EQUALS(propertyCount(rotation, [](Channel& c)
  {
    c.mTarget.mPath            = Target::WEIGHTS;
    c.mSampler->mOutput->mType = Shape::SCALAR;
  }),
                   0u, TEST_LOCATION);
  END_TEST;
}

int UtcDaliGltfAnimationNormalizedKeyFrameValues(void)
{
  ToolkitTestApplication application;
  Context                wheels;
  DALI_TEST_CHECK(wheels.loader.LoadModel(TEST_RESOURCE_DIR "/CesiumMilkTruckQuantized.gltf", wheels.loadResult));
  const auto wheel = ReadKeyFrame(wheels.animations[0], 0u, 0u).Get<Quaternion>();
  // The first wheel key stores the signed shorts (0, -2899, 0, 32638).
  DALI_TEST_EQUALS(wheel.AsVector(), Vector4(0.0f, -0.08847452f, 0.0f, 0.99607844f), 0.00001f, TEST_LOCATION);

  Context morph;
  DALI_TEST_CHECK(morph.loader.LoadModel(TEST_RESOURCE_DIR "/AnimatedMorphCubeQuantized.gltf", morph.loadResult));
  // Frame 80 stores the two weights as unsigned bytes (85, 170).
  DALI_TEST_EQUALS(ReadKeyFrame(morph.animations[0], 0u, 80u).Get<float>(), 1.0f / 3.0f, 0.00001f, TEST_LOCATION);
  DALI_TEST_EQUALS(ReadKeyFrame(morph.animations[0], 1u, 80u).Get<float>(), 2.0f / 3.0f, 0.00001f, TEST_LOCATION);
  END_TEST;
}

int UtcDaliGltfAnimationSmallQuantizedRotation(void)
{
  ToolkitTestApplication application;
  namespace Gltf = Dali::Scene3D::Loader::Internal::Gltf2Util;
  // The first key is the same small X rotation encoded as (1,0,0,127),
  // (258,0,0,32767), or a unit float quaternion. The final key is identity.
  const char     source[] = R"({
    "asset":{"version":"2.0"},"scenes":[{"nodes":[0,1,2]}],"nodes":[{},{},{}],
    "buffers":[{"byteLength":64,"uri":"data:application/octet-stream;base64,AACAPgAAgD8BAAB/AAAAfwIBAAAAAP9/AAAAAAAA/3/+AAE8AAAAAAAAAAD4/X8/AAAAAAAAAAAAAAAAAACAPw=="}],
    "bufferViews":[{"buffer":0,"byteLength":8},{"buffer":0,"byteOffset":8,"byteLength":8},
                   {"buffer":0,"byteOffset":16,"byteLength":16},{"buffer":0,"byteOffset":32,"byteLength":32}],
    "accessors":[{"bufferView":0,"componentType":5126,"type":"SCALAR","count":2,"min":[0.25],"max":[1]},
                 {"bufferView":1,"componentType":5120,"type":"VEC4","count":2,"normalized":true},
                 {"bufferView":2,"componentType":5122,"type":"VEC4","count":2,"normalized":true},
                 {"bufferView":3,"componentType":5126,"type":"VEC4","count":2}],
    "animations":[{"samplers":[{"input":0,"output":1},{"input":0,"output":2},{"input":0,"output":3}],
                   "channels":[{"sampler":0,"target":{"node":0,"path":"rotation"}},
                               {"sampler":1,"target":{"node":1,"path":"rotation"}},
                               {"sampler":2,"target":{"node":2,"path":"rotation"}}]}]
  })";
  json::Document root;
  DALI_TEST_CHECK(root.Parse(source));
  gltf2::Document document;
  bool            rendererModel = false;
  DALI_TEST_CHECK(Gltf::GenerateDocument(root, document, rendererModel));
  Context                 context;
  Gltf::ConversionContext conversion{context.loadResult, "", INVALID_INDEX, {}, {}};
  Gltf::ConvertGltfToContext(document, conversion, rendererModel);
  const auto& animation = context.animations[0];
  DALI_TEST_EQUALS(animation.GetPropertyCount(), 3u, TEST_LOCATION);
  const auto reference = ReadKeyFrame(animation, 2u, 1u).Get<Quaternion>();
  DALI_TEST_EQUALS(reference.AsVector(), Vector4(0.00787377f, 0.0f, 0.0f, 0.999969f), 0.00001f, TEST_LOCATION);
  for(uint32_t property = 0u; property < 2u; ++property)
  {
    // Both the inserted key at zero and the first source key at 0.25 must retain the rotation.
    DALI_TEST_EQUALS(DevelKeyFrames::GetKeyFrameCount(animation.GetPropertyAt(property).mKeyFrames), 3u, TEST_LOCATION);
    for(uint32_t key = 0u; key < 2u; ++key)
    {
      const auto rotation = ReadKeyFrame(animation, property, key).Get<Quaternion>();
      DALI_TEST_EQUALS(rotation.AsVector(), reference.AsVector(), 0.00001f, TEST_LOCATION);
    }
    DALI_TEST_EQUALS(ReadKeyFrame(animation, property, 2u).Get<Quaternion>(), Quaternion::IDENTITY, TEST_LOCATION);
  }
  END_TEST;
}

int UtcDaliGltfAnimationPlaysStepChannels(void)
{
  ToolkitTestApplication application;
  namespace Gltf = Dali::Scene3D::Loader::Internal::Gltf2Util;
  // Keys at 0.25, 0.5 and 1 second. Translation and scale share values
  // (2, 6, 10) but use different interpolation; weights are normalized bytes.
  const char     source[] = R"({
    "asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0}],
    "meshes":[{"primitives":[{"attributes":{"POSITION":3},"targets":[{"POSITION":3},{"POSITION":3}]}]}],
    "buffers":[{"byteLength":92,"uri":"data:application/octet-stream;base64,AACAPgAAAD8AAIA/AAAAQAAAAEAAAABAAADAQAAAwEAAAMBAAAAgQQAAIEEAACBBAP//AIBAAAAAAAAAAAAAAAAAAAAAAIA/AAAAAAAAAAAAAAAAAACAPwAAAAA="}],
    "bufferViews":[{"buffer":0,"byteLength":12},{"buffer":0,"byteOffset":12,"byteLength":36},
                   {"buffer":0,"byteOffset":48,"byteLength":6},{"buffer":0,"byteOffset":56,"byteLength":36,"target":34962}],
    "accessors":[{"bufferView":0,"componentType":5126,"type":"SCALAR","count":3,"min":[0.25],"max":[1]},
                 {"bufferView":1,"componentType":5126,"type":"VEC3","count":3},
                 {"bufferView":2,"componentType":5121,"type":"SCALAR","count":6,"normalized":true},
                 {"bufferView":3,"componentType":5126,"type":"VEC3","count":3,"min":[0,0,0],"max":[1,1,0]}],
    "animations":[{"samplers":[{"input":0,"output":2,"interpolation":"STEP"},
                               {"input":0,"output":1,"interpolation":"STEP"},{"input":0,"output":1}],
                   "channels":[{"sampler":0,"target":{"node":0,"path":"weights"}},
                               {"sampler":1,"target":{"node":0,"path":"translation"}},
                               {"sampler":2,"target":{"node":0,"path":"scale"}}]}]
  })";
  json::Document root;
  DALI_TEST_CHECK(root.Parse(source));
  gltf2::Document document;
  bool            rendererModel = false;
  DALI_TEST_CHECK(Gltf::GenerateDocument(root, document, rendererModel));
  Context                 context;
  Gltf::ConversionContext conversion{context.loadResult, "", INVALID_INDEX, {}, {}};
  Gltf::ConvertGltfToContext(document, conversion, rendererModel);
  DALI_TEST_EQUALS(context.animations.Count(), 1u, TEST_LOCATION);
  auto& definition = context.animations[0];

  Actor actor = Actor::New();
  application.GetScene().Add(actor);
  auto weight0   = actor.RegisterProperty("uBlendShapeWeight[0]", -1.0f);
  auto weight1   = actor.RegisterProperty("uBlendShapeWeight[1]", -1.0f);
  auto animation = definition.ReAnimate([&](const AnimatedProperty&)
  { return actor; });
  animation.Play();
  auto check = [&](float progress, float step, float linear, float firstWeight, float secondWeight)
  {
    animation.SetCurrentProgress(progress);
    application.SendNotification();
    application.Render(0);
    DALI_TEST_EQUALS(actor.GetCurrentProperty<Vector3>(Actor::Property::POSITION).x, step, 0.00001f, TEST_LOCATION);
    DALI_TEST_EQUALS(actor.GetCurrentProperty<Vector3>(Actor::Property::SCALE).x, linear, 0.00001f, TEST_LOCATION);
    DALI_TEST_EQUALS(actor.GetCurrentProperty<float>(weight0), firstWeight, 0.00001f, TEST_LOCATION);
    DALI_TEST_EQUALS(actor.GetCurrentProperty<float>(weight1), secondWeight, 0.00001f, TEST_LOCATION);
  };
  check(0.0f, 2.0f, 2.0f, 0.0f, 1.0f);
  check(0.375f, 2.0f, 4.0f, 0.0f, 1.0f);
  check(std::nextafter(0.5f, 0.0f), 2.0f, 6.0f, 0.0f, 1.0f);
  check(0.5f, 6.0f, 6.0f, 1.0f, 0.0f);
  check(0.75f, 6.0f, 8.0f, 1.0f, 0.0f);
  check(1.0f, 10.0f, 10.0f, 128.0f / 255.0f, 64.0f / 255.0f);
  DALI_TEST_EQUALS(definition.GetPropertyCount(), 4u, TEST_LOCATION);
  END_TEST;
}

int UtcDaliGltfAnimationSkipsCubicChannel(void)
{
  ToolkitTestApplication application;
  namespace Gltf = Dali::Scene3D::Loader::Internal::Gltf2Util;
  // Two rotation tracks use normalized bytes and unsigned shorts. A third
  // track contains two complete cubic translation keys including tangents.
  const char     source[] = R"({
    "asset":{"version":"2.0"},"scenes":[{"nodes":[0,1]}],"nodes":[{},{}],
    "buffers":[{"byteLength":104,"uri":"data:application/octet-stream;base64,AAAAAAAAgD+AAAAAAAAAfwAAAAAAAP//AAAAAJmZzMwAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA="}],
    "bufferViews":[{"buffer":0,"byteLength":8},{"buffer":0,"byteOffset":8,"byteLength":8},
                   {"buffer":0,"byteOffset":16,"byteLength":16},{"buffer":0,"byteOffset":32,"byteLength":72}],
    "accessors":[{"bufferView":0,"componentType":5126,"type":"SCALAR","count":2,"min":[0],"max":[1]},
                 {"bufferView":1,"componentType":5120,"type":"VEC4","count":2,"normalized":true},
                 {"bufferView":2,"componentType":5123,"type":"VEC4","count":2,"normalized":true,"min":[0,0,0,52428],"max":[0,0,39321,65535]},
                 {"bufferView":3,"componentType":5126,"type":"VEC3","count":6}],
    "animations":[{"samplers":[{"input":0,"output":3,"interpolation":"CUBICSPLINE"},
                               {"input":0,"output":1},{"input":0,"output":2}],
                   "channels":[{"sampler":0,"target":{"node":0,"path":"translation"}},
                               {"sampler":1,"target":{"node":0,"path":"rotation"}},
                               {"sampler":2,"target":{"node":1,"path":"rotation"}}]}]
  })";
  json::Document root;
  DALI_TEST_CHECK(root.Parse(source));
  gltf2::Document document;
  bool            rendererModel = false;
  DALI_TEST_CHECK(Gltf::GenerateDocument(root, document, rendererModel));
  Context                 context;
  Gltf::ConversionContext conversion{context.loadResult, "", INVALID_INDEX, {}, {}};
  Gltf::ConvertGltfToContext(document, conversion, rendererModel);
  const auto& animation = context.animations[0];
  DALI_TEST_EQUALS(animation.GetPropertyCount(), 2u, TEST_LOCATION);
  DALI_TEST_EQUALS(animation.GetDuration(), 1.0f, TEST_LOCATION);
  DALI_TEST_EQUALS(animation.GetPropertyAt(0).mPropertyName, Dali::String("orientation"), TEST_LOCATION);
  DALI_TEST_EQUALS(animation.GetPropertyAt(1).mPropertyName, Dali::String("orientation"), TEST_LOCATION);
  const auto signedRotation   = ReadKeyFrame(animation, 0u, 0u).Get<Quaternion>();
  const auto unsignedRotation = ReadKeyFrame(animation, 1u, 1u).Get<Quaternion>();
  DALI_TEST_EQUALS(signedRotation.AsVector(), Vector4(-1.0f, 0.0f, 0.0f, 0.0f), 0.0001f, TEST_LOCATION);
  DALI_TEST_EQUALS(unsignedRotation.AsVector(), Vector4(0.0f, 0.0f, 0.6f, 0.8f), 0.0001f, TEST_LOCATION);
  END_TEST;
}
