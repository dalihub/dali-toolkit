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

#include <dali-scene3d/internal/loader/glb-loader-impl.h>
#include <dali-scene3d/integration-api/loader/load-result.h>
#include <dali-scene3d/integration-api/loader/resource-bundle.h>
#include <dali-scene3d/integration-api/loader/scene-definition.h>
#include <dali-scene3d/integration-api/loader/shader-manager.h>
#include <dali-test-suite-utils.h>
#include <dali-toolkit-test-suite-utils.h>
#include <cstring>
#include <fstream>
#include <string>
#include <string_view>
#include <unistd.h>

using namespace Dali;
using namespace Dali::Scene3D::Loader;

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

  Dali::Scene3D::Loader::Internal::GlbLoaderImpl loader;
};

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

int UtcDaliGlbLoaderFailedToLoad(void)
{
  Context ctx;

  DALI_TEST_EQUAL(ctx.loader.LoadModel("non-existent.glb", ctx.loadResult), false);

  DALI_TEST_EQUAL(0, ctx.scene.GetRoots().Size());
  DALI_TEST_EQUAL(0, ctx.scene.GetNodeCount());

  DALI_TEST_EQUAL(0, ctx.resources.mEnvironmentMaps.Size());
  DALI_TEST_EQUAL(0, ctx.resources.mMaterials.Size());
  DALI_TEST_EQUAL(0, ctx.resources.mMeshes.Size());
  DALI_TEST_EQUAL(0, ctx.resources.mShaders.Size());
  DALI_TEST_EQUAL(0, ctx.resources.mSkeletons.Size());

  DALI_TEST_EQUAL(0u, ctx.cameras.Size());
  DALI_TEST_EQUAL(0u, ctx.lights.Size());
  DALI_TEST_EQUAL(0u, ctx.animations.Size());
  DALI_TEST_EQUAL(0u, ctx.animationGroups.Size());

  END_TEST;
}

int UtcDaliGlbLoaderFailedToParse(void)
{
  Context ctx;
  DALI_TEST_EQUAL(ctx.loader.LoadModel(TEST_RESOURCE_DIR "/invalid.glb", ctx.loadResult), false);

  DALI_TEST_EQUAL(0, ctx.scene.GetRoots().Size());
  DALI_TEST_EQUAL(0, ctx.scene.GetNodeCount());

  DALI_TEST_EQUAL(0, ctx.resources.mEnvironmentMaps.Size());
  DALI_TEST_EQUAL(0, ctx.resources.mMaterials.Size());
  DALI_TEST_EQUAL(0, ctx.resources.mMeshes.Size());
  DALI_TEST_EQUAL(0, ctx.resources.mSkeletons.Size());

  DALI_TEST_EQUAL(0u, ctx.cameras.Size());
  DALI_TEST_EQUAL(0u, ctx.lights.Size());
  DALI_TEST_EQUAL(0u, ctx.animations.Size());
  DALI_TEST_EQUAL(0u, ctx.animationGroups.Size());

  END_TEST;
}

int UtcDaliGlbLoaderSuccess1(void)
{
  Context ctx;
  ctx.loader.LoadModel(TEST_RESOURCE_DIR "/BoxAnimated.glb", ctx.loadResult);

  DALI_TEST_EQUAL(1u, ctx.scene.GetRoots().Size());
  DALI_TEST_EQUAL(5u, ctx.scene.GetNodeCount());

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
  DALI_TEST_EQUAL(1152, ctx.resources.mMeshes[0u].first.mPositions.mBlob.mLength);

  END_TEST;
}

int UtcDaliGlbLoaderRejectsInterruptedReads(void)
{
  ToolkitTestApplication application;
  std::ifstream fixture(TEST_RESOURCE_DIR "/BoxAnimated.glb", std::ios::binary);
  std::string contents{std::istreambuf_iterator<char>(fixture), std::istreambuf_iterator<char>()};
  DALI_TEST_CHECK(contents.size() > 32u);

  char fileName[] = "/tmp/dali-glb-utc-XXXXXX";
  const int file = mkstemp(fileName);
  DALI_TEST_CHECK(file >= 0);
  if(file >= 0)
  {
    close(file);
    const auto tryPrefix = [&](size_t size)
    {
      std::ofstream output(fileName, std::ios::binary | std::ios::trunc);
      output.write(contents.data(), size);
      output.close();
      Context ctx;
      return ctx.loader.LoadModel(fileName, ctx.loadResult);
    };
    DALI_TEST_CHECK(!tryPrefix(8u));
    DALI_TEST_CHECK(!tryPrefix(16u));
    DALI_TEST_CHECK(!tryPrefix(24u));
    DALI_TEST_CHECK(!tryPrefix(contents.size() - 1u));
    // Keep the physical file intact while varying only the enclosing length.
    const uint32_t physicalLength = static_cast<uint32_t>(contents.size());
    uint32_t jsonLength;
    std::memcpy(&jsonLength, contents.data() + 12u, sizeof(jsonLength));
    const uint32_t jsonEnd = 20u + jsonLength;
    DALI_TEST_CHECK(jsonEnd + 8u < physicalLength);
    for(uint32_t declared : {8u, 16u, jsonEnd - 1u, jsonEnd + 4u, physicalLength - 1u, physicalLength + 1u})
    {
      std::memcpy(contents.data() + 8u, &declared, sizeof(declared));
      DALI_TEST_CHECK(!tryPrefix(contents.size()));
    }
    std::memcpy(contents.data() + 8u, &physicalLength, sizeof(physicalLength));
    contents.append("tail");
    DALI_TEST_CHECK(tryPrefix(contents.size()));
    unlink(fileName);
  }
  END_TEST;
}
