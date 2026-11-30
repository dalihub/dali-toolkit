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

#include <dali-scene3d/integration-api/loader/buffer-definition.h>
#include <dali-scene3d/integration-api/loader/mesh-definition.h>
#include <cstring>
#include <dali-test-suite-utils.h>
#include <dali-toolkit-test-suite-utils.h>

using namespace Dali;
using namespace Dali::Scene3D::Loader;

namespace
{
/**
 * @brief Helper to create a Dali::Vector<float> from initializer list
 */
Dali::Vector<float> MakeFloatVector(std::initializer_list<float> values)
{
  Dali::Vector<float> result;
  result.Resize(values.size());
  auto it = values.begin();
  for(auto i = 0u; i < values.size(); ++i, ++it)
  {
    result[i] = *it;
  }
  return result;
}
} // namespace

int UtcDaliMeshDefinitionBlobApplyMinMaxBothMinMaxApplied(void)
{
  Dali::Vector<float> buffer    = MakeFloatVector({4.0f, 6.0f, 8.0f, 10.0f, 12.0f});
  Dali::Vector<float> minValues = MakeFloatVector({5.0f});
  Dali::Vector<float> maxValues = MakeFloatVector({10.0f});
  Dali::Vector<float> result    = MakeFloatVector({5.0f, 6.0f, 8.0f, 10.0f, 10.0f});

  MeshDefinition::Blob::ApplyMinMax(minValues, maxValues, 5, buffer.Begin());

  for(auto i = 0u; i < result.Size(); ++i)
  {
    DALI_TEST_EQUALS(buffer[i], result[i], TEST_LOCATION);
  }

  END_TEST;
}

int UtcDaliMeshDefinitionBlobApplyMinMaxOnlyMin(void)
{
  Dali::Vector<float> buffer    = MakeFloatVector({4.0f, 6.0f, 8.0f, 10.0f, 12.0f});
  Dali::Vector<float> minValues = MakeFloatVector({5.0f});
  Dali::Vector<float> maxValues;
  Dali::Vector<float> result    = MakeFloatVector({5.0f, 6.0f, 8.0f, 10.0f, 12.0f});

  MeshDefinition::Blob::ApplyMinMax(minValues, maxValues, 5, buffer.Begin());

  for(auto i = 0u; i < result.Size(); ++i)
  {
    DALI_TEST_EQUALS(buffer[i], result[i], TEST_LOCATION);
  }

  END_TEST;
}

int UtcDaliMeshDefinitionBlobApplyMinMaxOnlyMax(void)
{
  Dali::Vector<float> buffer    = MakeFloatVector({4.0f, 6.0f, 8.0f, 10.0f, 12.0f});
  Dali::Vector<float> minValues;
  Dali::Vector<float> maxValues = MakeFloatVector({10.0f});
  Dali::Vector<float> result    = MakeFloatVector({4.0f, 6.0f, 8.0f, 10.0f, 10.0f});

  MeshDefinition::Blob::ApplyMinMax(minValues, maxValues, 5, buffer.Begin());

  for(auto i = 0u; i < result.Size(); ++i)
  {
    DALI_TEST_EQUALS(buffer[i], result[i], TEST_LOCATION);
  }

  END_TEST;
}

int UtcDaliMeshDefinitionBlobApplyMinMaxBothEmpty(void)
{
  Dali::Vector<float> buffer    = MakeFloatVector({4.0f, 6.0f, 8.0f, 10.0f, 12.0f});
  Dali::Vector<float> minValues;
  Dali::Vector<float> maxValues;
  Dali::Vector<float> result    = MakeFloatVector({4.0f, 6.0f, 8.0f, 10.0f, 12.0f});

  MeshDefinition::Blob::ApplyMinMax(minValues, maxValues, 5, buffer.Begin());

  for(auto i = 0u; i < result.Size(); ++i)
  {
    DALI_TEST_EQUALS(buffer[i], result[i], TEST_LOCATION);
  }

  END_TEST;
}

int UtcDaliMeshDefinitionByteSkinWeight(void)
{
  float data8[8] = {0.003922, 0.062745, 0.250980, 0.098039, 0.937255, 0.749020, 0.741176, 0.937255};

  BufferDefinition bufferDefinition;
  bufferDefinition.mUri        = "data:application/base64,ARBAGe+/ve+/vT9hc2RmYXNkZmFzZGZhc2RmYXNkZmE=";
  bufferDefinition.mByteLength = 32;
  BufferDefinition::Vector buffers;
  buffers.PushBack(std::move(bufferDefinition));

  MeshDefinition meshDefinition;
  meshDefinition.mFlags = MeshDefinition::U16_JOINT_IDS | MeshDefinition::U8_WEIGHT;
  MeshDefinition::SparseBlob sparseBlob;
  meshDefinition.mPositions =
    MeshDefinition::Accessor{
      MeshDefinition::Blob(0, 12, 0, (uint16_t)12), std::move(sparseBlob), 0};
  meshDefinition.mJoints.PushBack(
    MeshDefinition::Accessor{
      MeshDefinition::Blob(0, 16, 0, (uint16_t)16), std::move(sparseBlob), 0});
  meshDefinition.mWeights.PushBack(
    MeshDefinition::Accessor{
      MeshDefinition::Blob(0, 8, 0, (uint16_t)8), std::move(sparseBlob), 0});

  MeshDefinition::RawData rawData = meshDefinition.LoadRaw("", buffers);

  DALI_TEST_EQUALS(rawData.mAttribs.Size(), 4u, TEST_LOCATION);
  DALI_TEST_EQUALS(rawData.mAttribs[3].mName, "aWeights0", TEST_LOCATION);
  DALI_TEST_EQUALS(rawData.mAttribs[3].mNumElements, 2u, TEST_LOCATION);
  float* value = reinterpret_cast<float*>(rawData.mAttribs[3].mData.Data());
  for(uint32_t i = 0; i < rawData.mAttribs[3].mNumElements * 4; ++i)
  {
    DALI_TEST_EQUALS(*value, data8[i], TEST_LOCATION);
    value++;
  }
  END_TEST;
}

int UtcDaliMeshDefinitionShortSkinWeight(void)
{
  float data8[8] = {0.062516, 0.098634, 0.749752, 0.936492, 0.741207, 0.379873, 0.392386, 0.380468};

  BufferDefinition bufferDefinition;
  bufferDefinition.mUri        = "data:application/base64,ARBAGe+/ve+/vT9hc2RmYXNkZmFzZGZhc2RmYXNkZmE=";
  bufferDefinition.mByteLength = 32;
  BufferDefinition::Vector buffers;
  buffers.PushBack(std::move(bufferDefinition));

  MeshDefinition meshDefinition;
  meshDefinition.mFlags = MeshDefinition::U16_JOINT_IDS | MeshDefinition::U16_WEIGHT;
  MeshDefinition::SparseBlob sparseBlob;
  meshDefinition.mPositions =
    MeshDefinition::Accessor{
      MeshDefinition::Blob(0, 12, 0, (uint16_t)12), std::move(sparseBlob), 0};
  meshDefinition.mJoints.PushBack(
    MeshDefinition::Accessor{
      MeshDefinition::Blob(0, 16, 0, (uint16_t)16), std::move(sparseBlob), 0});
  meshDefinition.mWeights.PushBack(
    MeshDefinition::Accessor{
      MeshDefinition::Blob(0, 16, 0, (uint16_t)16), std::move(sparseBlob), 0});

  MeshDefinition::RawData rawData = meshDefinition.LoadRaw("", buffers);

  DALI_TEST_EQUALS(rawData.mAttribs.Size(), 4u, TEST_LOCATION);
  DALI_TEST_EQUALS(rawData.mAttribs[3].mName, "aWeights0", TEST_LOCATION);
  DALI_TEST_EQUALS(rawData.mAttribs[3].mNumElements, 2u, TEST_LOCATION);
  float* value = reinterpret_cast<float*>(rawData.mAttribs[3].mData.Data());
  for(uint32_t i = 0; i < rawData.mAttribs[3].mNumElements * 4; ++i)
  {
    DALI_TEST_EQUALS(*value, data8[i], TEST_LOCATION);
    value++;
  }
  END_TEST;
}

int UtcDaliMeshDefinitionInvalidUrl(void)
{
  MeshDefinition meshDefinition;
  meshDefinition.mUri = "invalid-uri/";
  BufferDefinition::Vector buffers;
  MeshDefinition::RawData  rawData = meshDefinition.LoadRaw("invalidModelPath", buffers);
  DALI_TEST_EQUALS(rawData.mIndices.Size(), 0u, TEST_LOCATION);
  END_TEST;
}
int UtcDaliMeshDefinitionBlobApplyMinMaxUsesDestinationShape(void)
{
  float lower[] = {0.0f, 1.0f};
  float upper[] = {2.0f, 3.0f};
  Dali::Vector<float> minValues;
  Dali::Vector<float> maxValues;
  minValues.Insert(minValues.End(), lower, lower + 2u);
  maxValues.Insert(maxValues.End(), upper, upper + 2u);
  float values[] = {-1.0f, 10.0f};
  MeshDefinition::Blob::ApplyMinMax(minValues, maxValues, 1u, 2u, values, 2u);
  DALI_TEST_EQUALS(values[0], -1.0f, TEST_LOCATION);
  DALI_TEST_EQUALS(values[1], 10.0f, TEST_LOCATION);

  MeshDefinition::Blob::ApplyMinMax(minValues, maxValues, 2u, 1u, values, 1u);
  DALI_TEST_EQUALS(values[0], -1.0f, TEST_LOCATION);
  DALI_TEST_EQUALS(values[1], 10.0f, TEST_LOCATION);

  MeshDefinition::Blob::ApplyMinMax(minValues, maxValues, 2u, 1u, values, 2u);
  DALI_TEST_EQUALS(values[0], 0.0f, TEST_LOCATION);
  DALI_TEST_EQUALS(values[1], 3.0f, TEST_LOCATION);
  END_TEST;
}

int UtcDaliMeshDefinitionSparsePositionIndexWidths(void)
{
  ToolkitTestApplication application;
  for(uint16_t indexWidth : {uint16_t(1u), uint16_t(4u)})
  {
    const float positions[] = {0.0f, 0.0f, 0.0f, 0.0f, 2.0f, 3.0f, 4.0f, 0.0f};
    Dali::Vector<uint8_t> bytes;
    bytes.Resize(sizeof(positions) + sizeof(uint32_t), 0u);
    std::memcpy(bytes.Data(), positions, sizeof(positions));

    BufferDefinition::Vector buffers;
    buffers.PushBack(BufferDefinition(std::move(bytes)));
    MeshDefinition mesh;
    MeshDefinition::SparseBlob sparse(
      MeshDefinition::Blob(sizeof(positions), indexWidth, 0u, indexWidth),
      MeshDefinition::Blob(sizeof(Vector4), sizeof(Vector3), sizeof(Vector4), sizeof(Vector3)),
      1u);
    mesh.mPositions = MeshDefinition::Accessor{
      MeshDefinition::Blob(0u, sizeof(Vector3), 0u, sizeof(Vector3)), MeshDefinition::SparseBlob(sparse), 0u};
    MeshDefinition::BlendShape morph;
    morph.deltas = MeshDefinition::Accessor{
      MeshDefinition::Blob(mesh.mPositions.mBlob), std::move(sparse), 0u};
    mesh.mBlendShapes.PushBack(std::move(morph));
    mesh.mBlendShapeVersion = BlendShapes::Version::VERSION_2_0;
    const auto raw = mesh.LoadRaw("", buffers);
    DALI_TEST_CHECK(raw.mBlendShapeData);
    DALI_TEST_CHECK(!raw.mAttribs.Empty());
    const auto* position = reinterpret_cast<const float*>(raw.mAttribs[0].mData.Data());
    DALI_TEST_EQUALS(position[0], 2.0f, TEST_LOCATION);
    DALI_TEST_EQUALS(position[1], 3.0f, TEST_LOCATION);
    DALI_TEST_EQUALS(position[2], 4.0f, TEST_LOCATION);
  }
  END_TEST;
}

int UtcDaliBufferDefinitionRejectsShortEmbeddedBuffer(void)
{
  BufferDefinition buffer;
  buffer.mUri = "data:application/octet-stream;base64,AA==";
  buffer.mByteLength = 2u;
  DALI_TEST_CHECK(!buffer.IsAvailable());
  DALI_TEST_CHECK(buffer.GetBufferStream().fail());

  buffer.mByteLength = 1u;
  DALI_TEST_CHECK(buffer.IsAvailable());
  DALI_TEST_EQUALS(buffer.GetBufferStream().get(), 0, TEST_LOCATION);
  END_TEST;
}
