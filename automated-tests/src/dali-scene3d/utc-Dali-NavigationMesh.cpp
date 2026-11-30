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

#include <dali-scene3d/public-api/controls/model/model.h>
#include <dali-scene3d/public-api/controls/scene-view/scene-view.h>
#include <dali-toolkit-test-suite-utils.h>
#include <dali/devel-api/actors/camera-actor-devel.h>
#include <dali/integration-api/events/touch-event-integ.h>
#include <dlfcn.h>
#include "dali-scene3d/public-api/algorithm/navigation-mesh.h"
#include "dali-scene3d/public-api/algorithm/path-finder.h"
#include "dali-scene3d/internal/algorithm/navigation-mesh-header.h"
#include "dali-scene3d/integration-api/loader/navigation-mesh-factory.h"

// include collider mesh data
#include "collider-mesh-data.h"

/**
 * Helper to convert raw byte array to Dali::Vector<uint8_t>
 */
Dali::Vector<uint8_t> ToDaliVector(const unsigned char* data, unsigned int len)
{
  Dali::Vector<uint8_t> result;
  result.Resize(len);
  std::memcpy(result.Begin(), data, len);
  return result;
}

using namespace Dali;
using namespace Dali::Scene3D::Algorithm;
using namespace Dali::Scene3D::Loader;

/**
 * SysOverride allows overriding a system symbol and
 * set the return value for n-th call of it.
 *
 * After invoking the symbol override is disabled.
 */
template<class R, class F>
struct SysOverride
{
  SysOverride(const char* funcName)
  {
    funcNameStr = funcName;
    if(!func)
    {
      func = decltype(func)(dlsym(RTLD_NEXT, funcName));
    }
  }

  void SetReturnValue(R value, uint32_t n)
  {
    if(overrideEnabled)
    {
      tet_infoline("Warning! Overriding return value is already enabled! Ignoring!\n");
      return;
    }
    result          = value;
    overrideCounter = n;
    overrideEnabled = true;
  }

  template<class... Args>
  R Invoke(Args&&... args)
  {
    auto retval = func(args...);
    if(overrideEnabled)
    {
      if(!overrideCounter)
      {
        overrideEnabled = false;
        return result;
      }
      overrideCounter--;
    }
    return retval;
  }

  std::string funcNameStr;
  R           result{R{}};
  F*          func{nullptr};
  uint32_t    overrideCounter = 0;
  bool        overrideEnabled = false;
};

// Override fseek()
static thread_local SysOverride<int, decltype(fseek)> call_fseek("fseek");
extern "C" int                                        fseek(FILE* s, long int o, int w)
{
  return call_fseek.Invoke(s, o, w);
}

// Override ftell()
static thread_local SysOverride<int, decltype(ftell)> call_ftell("ftell");
extern "C" long int                                   ftell(FILE* s)
{
  return call_ftell.Invoke(s);
}

// Override fread()
static thread_local SysOverride<int, decltype(fread)> call_fread("fread");
extern "C" size_t                                     fread(void* __restrict p, size_t s, size_t n, FILE* __restrict st)
{
  return call_fread.Invoke(p, s, n, st);
}

// Data to test factory
static std::vector<Dali::Vector3> COLLIDER_0_VERTS = {
  Dali::Vector3(-1.000000, -1.556106, 0.000000),
  Dali::Vector3(1.000000, -1.556106, 0.000000),
  Dali::Vector3(-1.000000, 1.000000, 0.000000),
  Dali::Vector3(1.000000, 1.000000, 0.000000),
  Dali::Vector3(3.026269, -1.556106, 0.000000),
  Dali::Vector3(3.026269, 1.000000, 0.000000),
  Dali::Vector3(-1.000000, 2.491248, 0.000000),
  Dali::Vector3(1.000000, 2.491248, 0.000000),
};
static std::vector<uint32_t> COLLIDER_0_IDX = {
  1,
  2,
  0,
  1,
  5,
  3,
  3,
  6,
  2,
  1,
  3,
  2,
  1,
  4,
  5,
  3,
  7,
  6,
};
static std::vector<Dali::Vector3> COLLIDER_1_VERTS = {
  Dali::Vector3(-1.000000, -3.386207, 0.000000),
  Dali::Vector3(1.000000, -3.386207, 0.000000),
  Dali::Vector3(-1.000000, 1.000000, 0.000000),
  Dali::Vector3(1.000000, 1.000000, 0.000000),
  Dali::Vector3(-3.393266, -3.386207, 0.000000),
  Dali::Vector3(-3.393266, 1.000000, 0.000000),
};
static std::vector<uint32_t> COLLIDER_1_IDX = {
  1,
  2,
  0,
  2,
  4,
  0,
  1,
  3,
  2,
  2,
  5,
  4,
};
static std::vector<Dali::Vector3> COLLIDER_2_VERTS = {
  Dali::Vector3(-3.393266, -1.000000, 0.000000),
  Dali::Vector3(1.000000, -1.000000, 0.000000),
  Dali::Vector3(-3.393266, 0.491248, 0.000000),
  Dali::Vector3(1.000000, 0.491248, 0.000000),
};
static std::vector<uint32_t> COLLIDER_2_IDX = {
  1,
  2,
  0,
  1,
  3,
  2,
};

Dali::Integration::TouchEvent GenerateSingleTouch(PointState::Type state, const Vector2& screenPosition)
{
  Dali::Integration::TouchEvent touchEvent;
  Dali::Integration::Point      point;
  point.SetState(state);
  point.SetScreenPosition(screenPosition);
  point.SetDeviceClass(Device::Class::TOUCH);
  point.SetDeviceSubclass(Device::Subclass::NONE);
  touchEvent.points.push_back(point);
  return touchEvent;
}

int UtcDaliNavigationMeshCreateFromFileFail1(void)
{
  tet_infoline("UtcDaliNavigationMeshCreateFromFileFail1: Fails to create navigation mesh from file");

  // No such file, misspelled name
  auto result = NavigationMeshFactory::CreateFromFile("notexisting.bin");

  DALI_TEST_CHECK(!result);

  END_TEST;
}

int UtcDaliNavigationMeshCreateFromFileFail2(void)
{
  tet_infoline("UtcDaliNavigationMeshCreateFromFileFail2: Fails to create navigation mesh using file");

  // Override next fseek to fail
  call_fseek.SetReturnValue(-1, 0);
  auto result = NavigationMeshFactory::CreateFromFile("resources/navmesh-test.bin");

  DALI_TEST_CHECK(!result);

  END_TEST;
}

int UtcDaliNavigationMeshCreateFromFileFail3(void)
{
  tet_infoline("UtcDaliNavigationMeshCreateFromFileFail3: Fails to create navigation mesh using file");

  // Override next ftell to fail
  call_ftell.SetReturnValue(-1, 0);
  auto result = NavigationMeshFactory::CreateFromFile("resources/navmesh-test.bin");

  DALI_TEST_CHECK(!result);

  END_TEST;
}

int UtcDaliNavigationMeshCreateFromFileFail4(void)
{
  tet_infoline("UtcDaliNavigationMeshCreateFromFileFail4: Fails to create navigation mesh using file");

  // Override 2nd fseek to fail
  call_fseek.SetReturnValue(-1, 1);
  auto result = NavigationMeshFactory::CreateFromFile("resources/navmesh-test.bin");

  DALI_TEST_CHECK(!result);

  END_TEST;
}

int UtcDaliNavigationMeshCreateFromFileFail5(void)
{
  tet_infoline("UtcDaliNavigationMeshCreateFromFileFail5: Fails to create navigation mesh using file");

  // Override fread() to fail reading file
  call_fread.SetReturnValue(-1, 0);
  auto result = NavigationMeshFactory::CreateFromFile("resources/navmesh-test.bin");

  DALI_TEST_CHECK(!result);

  END_TEST;
}

int UtcDaliNavigationMeshCreateFromFileOk1(void)
{
  tet_infoline("UtcDaliNavigationMeshCreateFromFileOk1: Creates navigation mesh using file");

  auto result = NavigationMeshFactory::CreateFromFile("resources/navmesh-test.bin");

  DALI_TEST_CHECK(result);

  END_TEST;
}

int UtcDaliNavigationMeshCreateFromBufferP(void)
{
  tet_infoline("UtcDaliNavigationMeshCreateFromBufferP: Creates navigation mesh using binary buffer");

  auto                  fin    = fopen("resources/navmesh-test.bin", "rb");
  [[maybe_unused]] auto err    = fseek(fin, 0, SEEK_END);
  auto                  length = ftell(fin);
  fseek(fin, 0, SEEK_SET);
  Dali::Vector<uint8_t> buffer;
  buffer.Resize(length);
  fread(buffer.Begin(), 1, length, fin);
  fclose(fin);
  auto result = NavigationMeshFactory::CreateFromBuffer(buffer);
  DALI_TEST_CHECK(result);

  END_TEST;
}

int UtcDaliNavigationMeshCountersP(void)
{
  tet_infoline("UtcDaliNavigationMeshCountersP: Test vertex, edge and face counts");

  auto result = NavigationMeshFactory::CreateFromFile("resources/navmesh-test.bin");

  DALI_TEST_CHECK(result);

  auto vertexCount = result->GetVertexCount();
  auto edgeCount   = result->GetEdgeCount();
  auto faceCount   = result->GetFaceCount();

  DALI_TEST_EQUALS(vertexCount, 132, TEST_LOCATION);
  DALI_TEST_EQUALS(edgeCount, 300, TEST_LOCATION);
  DALI_TEST_EQUALS(faceCount, 165, TEST_LOCATION);

  END_TEST;
}

int UtcDaliNavigationMeshGetVertexP(void)
{
  tet_infoline("UtcDaliNavigationMeshGetVertexP: Test vertex getters");

  auto navmesh = NavigationMeshFactory::CreateFromFile("resources/navmesh-test.bin");

  DALI_TEST_CHECK(navmesh);

  auto vertexCount = navmesh->GetVertexCount();

  DALI_TEST_EQUALS(vertexCount, 132, TEST_LOCATION);

  // List of coords, must be verified with Blender exporter
  // clang-format off
  std::vector<float> vertexData = {
    -7.000000f, -3.000000f, 0.000000f, -4.018748f, 3.000000f, 0.000000f,
    1.943754f, -1.500000f, 0.000000f, -2.541295f, -0.756627f, 0.000000f,
    -0.277504f, -1.593252f, 0.000000f, 0.682341f, 2.316388f, 3.349901f,
    1.912569f, 1.240314f, 2.549901f, 2.215021f, -0.365898f, 1.749901f,
    1.460422f, -1.815717f, 0.949901f, -0.336699f, -2.992929f, 3.829999f,
    -3.179410f, 0.153939f, 3.829999f, -3.664814f, 2.992929f, 3.829999f,
    -1.384417f, 0.876845f, 3.829999f, -1.571236f, 1.101834f, 3.829999f
  };
  // clang-format on

  auto j = 0;
  for(auto i = 0u; i < 132; i += 10, j += 3)
  {
    const auto* vertex = navmesh->GetVertex(i);
    Vector3     v0(vertex->coordinates);
    Vector3     v1(vertexData[j], vertexData[j + 1], vertexData[j + 2]);
    DALI_TEST_EQUALS(v0, v1, TEST_LOCATION);
  }

  END_TEST;
}

int UtcDaliNavigationMeshGetEdgeP(void)
{
  tet_infoline("UtcDaliNavigationMeshGetEdgeP: Test edge getters");

  auto navmesh = NavigationMeshFactory::CreateFromFile("resources/navmesh-test.bin");

  DALI_TEST_CHECK(navmesh);

  auto edgeCount = navmesh->GetEdgeCount();

  DALI_TEST_EQUALS(edgeCount, 300, TEST_LOCATION);

  // List of coords, must be verified with Blender exporter
  // clang-format off
  std::vector<EdgeIndex> edgeData = {
    2, 65535, 8, 1,
    8, 109, 124, 108,
    10, 158, 32, 35,
    78, 65535, 50, 52,
    54, 75, 70, 69,
    83, 65535, 83, 81,
    79, 65535, 86, 42,
    140, 65535, 94, 115,
    111, 112, 118, 111,
    101, 143, 106, 127
  };
  // clang-format on
  auto j = 0;
  for(auto i = 0u; i < 300; i += 30, j += 4)
  {
    const auto* edge = navmesh->GetEdge(i);
    auto        e0   = edge->face[0];
    auto        e1   = edge->face[1];
    auto        v0   = edge->vertex[0];
    auto        v1   = edge->vertex[1];

    DALI_TEST_EQUALS(e0, edgeData[j + 0], TEST_LOCATION);
    DALI_TEST_EQUALS(e1, edgeData[j + 1], TEST_LOCATION);
    DALI_TEST_EQUALS(v0, edgeData[j + 2], TEST_LOCATION);
    DALI_TEST_EQUALS(v1, edgeData[j + 3], TEST_LOCATION);
  }

  END_TEST;
}

int UtcDaliNavigationMeshGetFaceP(void)
{
  tet_infoline("UtcDaliNavigationMeshGetFaceP: Test face getters");

  auto navmesh = NavigationMeshFactory::CreateFromFile("resources/navmesh-test.bin");

  DALI_TEST_CHECK(navmesh);

  auto faceCount = navmesh->GetFaceCount();

  DALI_TEST_EQUALS(faceCount, 165, TEST_LOCATION);

  // List of coords, must be verified with Blender exporter
  // clang-format off

  std::vector<NavigationMesh::Face> faceData = {
    {{6, 10, 17}, {14, 32, 8}, {0.000000f, 0.000000f, 1.000000f}, {-3.024998f, 2.500000f, 0.000000f}},
    {{130, 120, 44}, {228, 215, 33}, {0.000000f, 0.000000f, 1.000000f}, {-1.097451f, 1.192811f, 3.829999f}},
    {{30, 9, 38}, {13, 291, 289}, {0.000000f, -0.000000f, 1.000000f}, {-3.029388f, -1.252209f, 0.000000f}},
    {{55, 52, 53}, {140, 95, 96}, {0.522345f, -0.298279f, 0.798865f}, {0.743287f, 1.610713f, 3.136567f}},
    {{69, 66, 67}, {91, 121, 122}, {0.071722f, -0.597219f, 0.798865f}, {1.632142f, 0.155658f, 2.016567f}},
    {{41, 86, 87}, {81, 160, 80}, {-0.563316f, -0.210929f, 0.798864f}, {0.340215f, -1.799765f, 0.416567f}},
    {{28, 19, 27}, {55, 74, 47}, {0.000000f, -0.000000f, 1.000000f}, {-0.640862f, -1.037395f, 0.000000f}},
    {{118, 96, 111}, {213, 241, 240}, {0.000000f, 0.000000f, 1.000000f}, {-6.577459f, -0.586560f, 3.829999f}},
    {{91, 107, 103}, {170, 258, 257}, {-0.021129f, 0.023143f, 0.999509f}, {-2.551766f, 1.007552f, 3.829145f}},
    {{97, 120, 130}, {191, 228, 271}, {0.000000f, 0.000000f, 1.000000f}, {-1.795930f, 0.710873f, 3.829999f}},
    {{30, 39, 31}, {290, 296, 295}, {0.000000f, 0.000000f, 1.000000f}, {-2.291577f, -0.509718f, 0.000000f}},
  };
  // clang-format on
  auto j = 0;
  for(auto i = 0u; i < 165; i += 16, j++)
  {
    const auto* face = navmesh->GetFace(i);
    Vector3     n0(face->normal);
    Vector3     c0(face->center);

    Vector3 n1(faceData[j].normal);
    Vector3 c1(faceData[j].center);

    DALI_TEST_EQUALS(n0, n1, TEST_LOCATION);
    DALI_TEST_EQUALS(c0, c1, TEST_LOCATION);

    DALI_TEST_EQUALS(faceData[j].vertex[0], face->vertex[0], TEST_LOCATION);
    DALI_TEST_EQUALS(faceData[j].vertex[1], face->vertex[1], TEST_LOCATION);
    DALI_TEST_EQUALS(faceData[j].vertex[2], face->vertex[2], TEST_LOCATION);

    DALI_TEST_EQUALS(faceData[j].edge[0], face->edge[0], TEST_LOCATION);
    DALI_TEST_EQUALS(faceData[j].edge[1], face->edge[1], TEST_LOCATION);
    DALI_TEST_EQUALS(faceData[j].edge[2], face->edge[2], TEST_LOCATION);
  }

  END_TEST;
}

int UtcDaliNavigationGetGravityP(void)
{
  tet_infoline("UtcDaliNavigationGetGravityP: Tests gravity vector");
  auto navmesh = NavigationMeshFactory::CreateFromFile("resources/navmesh-test.bin");
  auto gravity = navmesh->GetGravityVector();

  // navmesh-test.bin is exported in Blender and the default gravity is Z = -1
  Dali::Vector3 expectedGravity(0.0f, 0.0f, -1.0f);

  DALI_TEST_EQUALS(gravity, expectedGravity, TEST_LOCATION);

  END_TEST;
}

int UtcDaliNavigationSetTransformP(void)
{
  tet_infoline("UtcDaliNavigationSetTransformP: Test setting transform");

  auto navmesh = NavigationMeshFactory::CreateFromFile("resources/navmesh-test.bin");

  Matrix matrix;
  matrix.SetIdentity();
  Quaternion q = Quaternion(Radian(Degree(-90)), Vector3(1.0, 0.0, 0.0));
  Matrix     newMatrix;
  matrix.Multiply(newMatrix, matrix, q); // Rotate matrix along X-axis

  navmesh->SetSceneTransform(newMatrix);

  auto point = Vector3(0, -1, 0);

  [[maybe_unused]] Vector3 navMeshLocalSpace;
  [[maybe_unused]] Vector3 navMeshParentSpace;
  navMeshLocalSpace = navmesh->PointSceneToLocal(point);

  // Should match gravity vector
  auto gravityVector = navmesh->GetGravityVector();

  // 'point' should be turned into the gravity vector after transforming into the local space
  DALI_TEST_EQUALS(navMeshLocalSpace, gravityVector, std::numeric_limits<float>::epsilon(), TEST_LOCATION);

  navMeshParentSpace = navmesh->PointLocalToScene(gravityVector);

  // The gravity should be transformed back into point
  DALI_TEST_EQUALS(navMeshParentSpace, point, std::numeric_limits<float>::epsilon(), TEST_LOCATION);

  END_TEST;
}

int UtcDaliNavigationFindFloor0P(void)
{
  tet_infoline("UtcDaliNavigationFindFloor0P: Finds floor with result");

  auto navmesh = NavigationMeshFactory::CreateFromFile("resources/navmesh-test.bin");

  // All calculations in the navmesh local space
  navmesh->SetSceneTransform(Matrix(Matrix::IDENTITY));

  std::vector<Vector3>   inPositions;
  std::vector<Vector3>   expectedPositions;
  std::vector<FaceIndex> expectedFaceIndex;
  std::vector<bool>      expectedResult;

  // Lift slightly over the floor level
  auto upFromGravity = navmesh->GetGravityVector() * (0.05f);

  auto size = navmesh->GetFaceCount();
  for(auto i = 0u; i < size; ++i)
  {
    const auto* face = navmesh->GetFace(i);
    Vector3(face->center);
    inPositions.emplace_back(Vector3(face->center));
    inPositions.back() -= Vector3(upFromGravity);
    expectedResult.emplace_back(true);

    expectedPositions.emplace_back(face->center);
    expectedFaceIndex.emplace_back(i);
  }

  // Add negative results
  // Middle 'circle' of scene
  inPositions.emplace_back(Vector3(-0.048838f, 0.039285f, 0.013085f));
  expectedPositions.emplace_back();
  expectedFaceIndex.emplace_back(NavigationMesh::NULL_FACE);
  expectedResult.emplace_back(false);

  // Triangle under stairs
  inPositions.emplace_back(Vector3(0.44365f, -1.787f, 0.13085f));
  expectedPositions.emplace_back();
  expectedFaceIndex.emplace_back(NavigationMesh::NULL_FACE);
  expectedResult.emplace_back(false);

  // Outside area
  inPositions.emplace_back(Vector3(0.77197f, -3.8596f, 0.13085f));
  expectedPositions.emplace_back();
  expectedFaceIndex.emplace_back(NavigationMesh::NULL_FACE);
  expectedResult.emplace_back(false);

  for(auto i = 0u; i < inPositions.size(); ++i)
  {
    Vector3   outPosition;
    FaceIndex faceIndex{NavigationMesh::NULL_FACE};
    auto      result = navmesh->FindFloor(inPositions[i], outPosition, faceIndex);
    DALI_TEST_EQUALS(bool(result), bool(expectedResult[i]), TEST_LOCATION);
    DALI_TEST_EQUALS(faceIndex, expectedFaceIndex[i], TEST_LOCATION);
    DALI_TEST_EQUALS(outPosition, expectedPositions[i], TEST_LOCATION);
  }

  END_TEST;
}

int UtcDaliNavigationFindFloorForFace1P(void)
{
  tet_infoline("UtcDaliNavigationFindFloorForFace1P: Finds floor for selected face");

  auto navmesh = NavigationMeshFactory::CreateFromFile("resources/navmesh-test.bin");

  // All calculations in the navmesh local space
  navmesh->SetSceneTransform(Matrix(Matrix::IDENTITY));

  {
    auto faceIndex           = FaceIndex(0u);
    auto position            = Vector3(0, 0, 0);
    auto dontCheckNeighbours = true;
    auto outPosition         = Vector3();
    auto expectedPosition    = Vector3();
    bool result              = false;

    {
      // test 1. position lies within selected triangle
      faceIndex           = 137;
      position            = Vector3(-6.0767f, -1.7268f, 4.287f);
      expectedPosition    = Vector3(-6.0767f, -1.7268f, 3.83f);
      dontCheckNeighbours = true;
      result              = navmesh->FindFloorForFace(position, faceIndex, dontCheckNeighbours, outPosition);

      DALI_TEST_EQUALS(result, true, TEST_LOCATION);
      DALI_TEST_EQUALS(outPosition, expectedPosition, TEST_LOCATION);
    }

    {
      // test 2. position lies outside selected triangle, not checking neighbours
      faceIndex           = 137;
      position            = Vector3(-5.3073f, -0.6023f, 4.287f);
      expectedPosition    = Vector3::ZERO;
      outPosition         = Vector3::ZERO;
      dontCheckNeighbours = true;
      result              = navmesh->FindFloorForFace(position, faceIndex, dontCheckNeighbours, outPosition);

      DALI_TEST_EQUALS(result, false, TEST_LOCATION);
      DALI_TEST_EQUALS(outPosition, expectedPosition, TEST_LOCATION);
    }

    {
      // test 3. position lies outside selected triangle but this time checking neighbours
      faceIndex           = 137;
      position            = Vector3(-5.3073f, -0.6023f, 4.287f);
      expectedPosition    = Vector3(-5.3073, -0.6023, 3.83);
      outPosition         = Vector3::ZERO;
      dontCheckNeighbours = false;
      result              = navmesh->FindFloorForFace(position, faceIndex, dontCheckNeighbours, outPosition);

      DALI_TEST_EQUALS(result, true, TEST_LOCATION);
      DALI_TEST_EQUALS(outPosition, expectedPosition, TEST_LOCATION);
    }
  }

  END_TEST;
}

int UtcDaliNavigationFindFloorForFace2P(void)
{
  tet_infoline("UtcDaliNavigationFindFloorForFace2P: Finds floor for selected face");

  auto navmesh = NavigationMeshFactory::CreateFromFile("resources/navmesh-test.bin");

  // All calculations in the navmesh local space
  navmesh->SetSceneTransform(Matrix(Matrix::IDENTITY));

  {
    [[maybe_unused]] auto faceIndex           = 0u;
    auto                  position            = Vector3(0, 0, 0);
    auto                  dontCheckNeighbours = true;
    auto                  outPosition         = Vector3();
    auto                  expectedPosition    = Vector3();
    bool                  result              = false;

    {
      // test 4. position lies within a triangle but this time full search forced,
      // the navmesh must have no previous searches (mCurrentFace shouldn't be set)
      faceIndex           = 137;
      position            = Vector3(-6.0767f, -1.7268f, 4.287f);
      expectedPosition    = Vector3(-6.0767f, -1.7268f, 3.83f);
      dontCheckNeighbours = true;
      result              = navmesh->FindFloorForFace(position, NavigationMesh::NULL_FACE, dontCheckNeighbours, outPosition);

      DALI_TEST_EQUALS(result, true, TEST_LOCATION);
      DALI_TEST_EQUALS(outPosition, expectedPosition, TEST_LOCATION);
    }
  }

  END_TEST;
}

int UtcDaliNavigationMeshCreateFromVerticesAndFaces(void)
{
  tet_infoline("UtcDaliNavigationMeshCreateFromVerticesAndFaces: Creates NavigationMesh using vertices and faces");

  auto buffer0 = COLLIDER_BUFFER(0);

  // All calculations in the navmesh local space
  auto fn = [&](const auto& vertices, const auto& normals, const auto& indices)
  {
    auto navmesh = NavigationMeshFactory::CreateFromVertexFaceList(
        vertices.data(), normals.data(), static_cast<uint32_t>(vertices.size()),
        indices.data(), static_cast<uint32_t>(indices.size()));
    navmesh->SetSceneTransform(Matrix(Matrix::IDENTITY));
    DALI_TEST_EQUALS(navmesh->GetVertexCount(), vertices.size(), TEST_LOCATION);
    DALI_TEST_EQUALS(navmesh->GetFaceCount(), indices.size() / 3, TEST_LOCATION);
    DALI_TEST_EQUALS(navmesh->GetEdgeCount(), indices.size(), TEST_LOCATION);

    // compare data
    for(auto i = 0u; i < navmesh->GetVertexCount(); ++i)
    {
      Dali::Vector3 v(navmesh->GetVertex(i)->coordinates);
      DALI_TEST_EQUALS(vertices[i], v, TEST_LOCATION);
    }

    for(auto i = 0u; i < navmesh->GetFaceCount() * 3; i += 3)
    {
      const auto& v = navmesh->GetFace(i / 3)->vertex;
      DALI_TEST_EQUALS(indices[i], v[0], TEST_LOCATION);
      DALI_TEST_EQUALS(indices[i + 1], v[1], TEST_LOCATION);
      DALI_TEST_EQUALS(indices[i + 2], v[2], TEST_LOCATION);
    }
  };

  std::vector<Vector3> normals;
  normals.resize(COLLIDER_0_VERTS.size());
  std::fill(normals.begin(), normals.end(), Vector3(0.0, 1.0, 0.0));
  fn(COLLIDER_0_VERTS, normals, COLLIDER_0_IDX);

  normals.resize(COLLIDER_1_VERTS.size());
  std::fill(normals.begin(), normals.end(), Vector3(0.0, 1.0, 0.0));
  fn(COLLIDER_1_VERTS, normals, COLLIDER_1_IDX);

  normals.resize(COLLIDER_2_VERTS.size());
  std::fill(normals.begin(), normals.end(), Vector3(0.0, 1.0, 0.0));
  fn(COLLIDER_2_VERTS, normals, COLLIDER_2_IDX);
  END_TEST;
}

int UtcDaliNavigationMeshCreateFromVerticesAndFacesNoNormals(void)
{
  tet_infoline("UtcDaliNavigationMeshCreateFromVerticesAndFacesNoNormals: Creates NavigationMesh using vertices and faces but recalculates normals");

  auto buffer0 = COLLIDER_BUFFER(0);

  // All calculations in the navmesh local space
  auto fn = [&](const auto& vertices, const auto& indices)
  {
    auto navmesh = NavigationMeshFactory::CreateFromVertexFaceList(vertices.data(), nullptr, vertices.size(), indices.data(), indices.size());
    navmesh->SetSceneTransform(Matrix(Matrix::IDENTITY));
    DALI_TEST_EQUALS(navmesh->GetVertexCount(), vertices.size(), TEST_LOCATION);
    DALI_TEST_EQUALS(navmesh->GetFaceCount(), indices.size() / 3, TEST_LOCATION);
    DALI_TEST_EQUALS(navmesh->GetEdgeCount(), indices.size(), TEST_LOCATION);

    // compare data
    for(auto i = 0u; i < navmesh->GetVertexCount(); ++i)
    {
      Dali::Vector3 v(navmesh->GetVertex(i)->coordinates);
      DALI_TEST_EQUALS(vertices[i], v, TEST_LOCATION);
    }

    for(auto i = 0u; i < navmesh->GetFaceCount() * 3; i += 3)
    {
      const auto& v = navmesh->GetFace(i / 3)->vertex;
      DALI_TEST_EQUALS(indices[i], v[0], TEST_LOCATION);
      DALI_TEST_EQUALS(indices[i + 1], v[1], TEST_LOCATION);
      DALI_TEST_EQUALS(indices[i + 2], v[2], TEST_LOCATION);
    }
  };

  std::vector<Vector3> normals;
  normals.resize(COLLIDER_0_VERTS.size());
  std::fill(normals.begin(), normals.end(), Vector3(0.0, 1.0, 0.0));
  fn(COLLIDER_0_VERTS, COLLIDER_0_IDX);

  normals.resize(COLLIDER_1_VERTS.size());
  std::fill(normals.begin(), normals.end(), Vector3(0.0, 1.0, 0.0));
  fn(COLLIDER_1_VERTS, COLLIDER_1_IDX);

  normals.resize(COLLIDER_2_VERTS.size());
  std::fill(normals.begin(), normals.end(), Vector3(0.0, 1.0, 0.0));
  fn(COLLIDER_2_VERTS, COLLIDER_2_IDX);
  END_TEST;
}

int UtcDaliNavigationMeshGetBinaryTest(void)
{
  tet_infoline("UtcDaliNavigationMeshGetBinaryTest: Creates meshes dynamically, reloads binaries and compares");

  // Test 10 collider meshes
  for(auto i = 0u; i < 10; ++i)
  {
    auto colliderMesh = NavigationMeshFactory::CreateFromBuffer(GetTestColliderMesh(i));
    auto binary       = NavigationMeshFactory::GetMeshBinary(*colliderMesh);
    DALI_TEST_EQUALS(binary.Size() > 0, true, TEST_LOCATION);

    auto colliderMesh2 = NavigationMeshFactory::CreateFromBuffer(binary);

    DALI_TEST_EQUALS(colliderMesh->GetFaceCount(), colliderMesh2->GetFaceCount(), TEST_LOCATION);
    DALI_TEST_EQUALS(colliderMesh->GetVertexCount(), colliderMesh2->GetVertexCount(), TEST_LOCATION);
    DALI_TEST_EQUALS(colliderMesh->GetEdgeCount(), colliderMesh2->GetEdgeCount(), TEST_LOCATION);

    // test vertices
    for(auto idx = 0u; idx < colliderMesh->GetFaceCount(); ++idx)
    {
      auto v0  = colliderMesh->GetVertex(idx);
      auto v1  = colliderMesh2->GetVertex(idx);
      auto co0 = Vector3(v0->coordinates);
      auto co1 = Vector3(v1->coordinates);
      DALI_TEST_EQUALS(co0, co1, std::numeric_limits<float>::epsilon(), TEST_LOCATION);
    }

    // test face
    for(auto idx = 0u; idx < colliderMesh->GetFaceCount(); ++idx)
    {
      auto  f0  = colliderMesh->GetFace(idx);
      auto  f1  = colliderMesh2->GetFace(idx);
      auto& vi0 = f0->vertex;
      auto& vi1 = f1->vertex;
      DALI_TEST_EQUALS(vi0[0], vi1[0], TEST_LOCATION);
      DALI_TEST_EQUALS(vi0[1], vi1[1], TEST_LOCATION);
      DALI_TEST_EQUALS(vi0[2], vi1[2], TEST_LOCATION);
    }
  }

  END_TEST;
}

int UtcDaliColliderMeshModelNodeSetup(void)
{
  tet_infoline("UtcDaliColliderMeshModelNodeSetup: Test different variants of setting up a collider mesh to the node");

  ToolkitTestApplication   application;
  Dali::Scene3D::ModelNode node  = Dali::Scene3D::ModelNode::New();
  Dali::Scene3D::Model     model = Dali::Scene3D::Model::New();
  model.AddModelNode(node);

  application.GetWindow().Add(model);
  application.SendNotification();
  application.Render();

  auto colliderMesh = NavigationMeshFactory::CreateFromBuffer(GetTestColliderMesh(0));

  // Redundant setup test
  DALI_TEST_EQUALS(node.HasColliderMesh(), false, TEST_LOCATION);
  node.SetColliderMesh({});
  DALI_TEST_EQUALS(node.HasColliderMesh(), false, TEST_LOCATION);
  node.SetColliderMesh(std::move(colliderMesh));
  DALI_TEST_EQUALS(node.HasColliderMesh(), true, TEST_LOCATION);

  // Reset collider mesh
  node.SetColliderMesh({});
  DALI_TEST_EQUALS(node.HasColliderMesh(), false, TEST_LOCATION);

  auto colliderMesh2 = NavigationMeshFactory::CreateFromBuffer(GetTestColliderMesh(1));
  auto colliderMesh3 = NavigationMeshFactory::CreateFromBuffer(GetTestColliderMesh(2));

  const auto& cm2 = *colliderMesh2;
  const auto& cm3 = *colliderMesh3;

  node.SetColliderMesh(std::move(colliderMesh2));
  DALI_TEST_EQUALS(node.HasColliderMesh(), true, TEST_LOCATION);
  DALI_TEST_EQUALS(&node.GetColliderMesh(), &cm2, TEST_LOCATION);
  node.SetColliderMesh(std::move(colliderMesh3));
  DALI_TEST_EQUALS(node.HasColliderMesh(), true, TEST_LOCATION);
  DALI_TEST_EQUALS(&node.GetColliderMesh(), &cm3, TEST_LOCATION);

  node.SetColliderMesh({});
  DALI_TEST_EQUALS(node.HasColliderMesh(), false, TEST_LOCATION);

  END_TEST;
}

int UtcDaliColliderMeshModelNodeRemoveModelNode(void)
{
  tet_infoline("UtcDaliColliderMeshModelNodeRemoveModelNode: Test removing model node when there is collider mesh attached");

  ToolkitTestApplication   application;
  Dali::Scene3D::ModelNode node  = Dali::Scene3D::ModelNode::New();
  Dali::Scene3D::Model     model = Dali::Scene3D::Model::New();
  model.AddModelNode(node);

  application.GetWindow().Add(model);
  application.SendNotification();
  application.Render();

  auto colliderMesh = NavigationMeshFactory::CreateFromBuffer(GetTestColliderMesh(0));

  // Redundant setup test
  DALI_TEST_EQUALS(node.HasColliderMesh(), false, TEST_LOCATION);
  node.SetColliderMesh({});
  DALI_TEST_EQUALS(node.HasColliderMesh(), false, TEST_LOCATION);
  node.SetColliderMesh(std::move(colliderMesh));
  DALI_TEST_EQUALS(node.HasColliderMesh(), true, TEST_LOCATION);

  model.RemoveModelNode(node);
  DALI_TEST_EQUALS(node.HasColliderMesh(), true, TEST_LOCATION);

  // Reset collider mesh
  node.SetColliderMesh({});
  DALI_TEST_EQUALS(node.HasColliderMesh(), false, TEST_LOCATION);

  auto colliderMesh1 = NavigationMeshFactory::CreateFromBuffer(GetTestColliderMesh(0));

  node.SetColliderMesh(std::move(colliderMesh1));
  DALI_TEST_EQUALS(node.HasColliderMesh(), true, TEST_LOCATION);

  model.AddModelNode(node);
  DALI_TEST_EQUALS(node.HasColliderMesh(), true, TEST_LOCATION);

  // Scene off model, and add,remove model node.
  model.Unparent();
  DALI_TEST_EQUALS(node.HasColliderMesh(), true, TEST_LOCATION);

  model.RemoveModelNode(node);
  DALI_TEST_EQUALS(node.HasColliderMesh(), true, TEST_LOCATION);

  model.AddModelNode(node);
  DALI_TEST_EQUALS(node.HasColliderMesh(), true, TEST_LOCATION);

  // Reset collider mesh
  node.SetColliderMesh({});
  DALI_TEST_EQUALS(node.HasColliderMesh(), false, TEST_LOCATION);

  model.RemoveModelNode(node);
  DALI_TEST_EQUALS(node.HasColliderMesh(), false, TEST_LOCATION);

  model.AddModelNode(node);
  DALI_TEST_EQUALS(node.HasColliderMesh(), false, TEST_LOCATION);

  END_TEST;
}
int UtcDaliNavigationSameFaceAndInvalidEndpoint(void)
{
  auto mesh = NavigationMeshFactory::CreateFromBuffer(GetTestColliderMesh(0u));
  DALI_TEST_CHECK(mesh && mesh->GetFaceCount() > 0u);
  Matrix transform = Matrix::IDENTITY;
  transform.SetTranslation(Vector3(4.0f, 8.0f, 12.0f));
  mesh->SetSceneTransform(transform);
  const auto expectedPosition = mesh->PointLocalToScene(Vector3(mesh->GetFace(0u)->center));
  const auto pastLastFace = static_cast<FaceIndex>(mesh->GetFaceCount());
  const PathFinderAlgorithm algorithms[] = {
    PathFinderAlgorithm::DIJKSTRA_SHORTEST_PATH,
    PathFinderAlgorithm::SPFA,
    PathFinderAlgorithm::SPFA_DOUBLE_WAY,
  };
  for(auto algorithm : algorithms)
  {
    auto pathFinder = PathFinder::New(*mesh, algorithm);
    const auto waypoints = pathFinder->FindPath(FaceIndex(0), FaceIndex(0));
    DALI_TEST_EQUALS(waypoints.Count(), 1u, TEST_LOCATION);
    if(waypoints.Count() == 1u)
    {
      DALI_TEST_EQUALS(waypoints[0].GetScenePosition(), expectedPosition, 0.001f, TEST_LOCATION);
      DALI_TEST_EQUALS(waypoints[0].GetFaceLocalSpacePosition(), Vector2::ZERO, 0.001f, TEST_LOCATION);
    }
    DALI_TEST_CHECK(pathFinder->FindPath(FaceIndex(0), pastLastFace).Empty());
  }
  DALI_TEST_CHECK(mesh->GetVertex(static_cast<VertexIndex>(mesh->GetVertexCount())) == nullptr);
  DALI_TEST_CHECK(mesh->GetEdge(static_cast<EdgeIndex>(mesh->GetEdgeCount())) == nullptr);
  END_TEST;
}

int UtcDaliNavigationColliderWithLargeEdgeTable(void)
{
  constexpr uint32_t rows = 104u;
  constexpr uint32_t columns = 106u;
  std::vector<Vector3> vertices;
  std::vector<uint32_t> indices;
  vertices.reserve((rows + 1u) * (columns + 1u));
  indices.reserve(rows * columns * 6u);
  for(uint32_t z = 0u; z <= rows; ++z)
  {
    for(uint32_t x = 0u; x <= columns; ++x)
    {
      vertices.emplace_back(static_cast<float>(x), 0.0f, static_cast<float>(z));
    }
  }
  for(uint32_t z = 0u; z < rows; ++z)
  {
    for(uint32_t x = 0u; x < columns; ++x)
    {
      const uint32_t first = z * (columns + 1u) + x;
      const uint32_t nextRow = first + columns + 1u;
      indices.insert(indices.end(), {first, nextRow, first + 1u, first + 1u, nextRow, nextRow + 1u});
    }
  }

  auto mesh = NavigationMeshFactory::CreateFromVertexFaceList(vertices.data(), nullptr, vertices.size(), indices.data(), indices.size());
  DALI_TEST_CHECK(mesh);
  if(mesh)
  {
    DALI_TEST_EQUALS(mesh->GetFaceCount(), rows * columns * 2u, TEST_LOCATION);
    DALI_TEST_EQUALS(mesh->GetEdgeCount(), indices.size(), TEST_LOCATION);
    DALI_TEST_EQUALS(mesh->GetVertexCount(), vertices.size(), TEST_LOCATION);
  }
  END_TEST;
}

int UtcDaliNavigationInvalidVertexFaceList(void)
{
  Vector<Vector3> vertices;
  vertices.PushBack(Vector3::ZERO);
  vertices.PushBack(Vector3::XAXIS);
  vertices.PushBack(Vector3::ZAXIS);
  Vector<Vector3> normals;
  Vector<uint32_t> faces;
  faces.PushBack(0u);
  faces.PushBack(1u);
  faces.PushBack(2u);
  DALI_TEST_CHECK(NavigationMeshFactory::CreateFromVertexFaceList(vertices, normals, faces));
  normals.PushBack(Vector3::YAXIS);
  DALI_TEST_CHECK(!NavigationMeshFactory::CreateFromVertexFaceList(vertices, normals, faces));
  faces[2u] = vertices.Count();
  normals.Clear();
  DALI_TEST_CHECK(!NavigationMeshFactory::CreateFromVertexFaceList(vertices, normals, faces));
  DALI_TEST_CHECK(!NavigationMeshFactory::CreateFromVertexFaceList(vertices.Data(), nullptr, vertices.Count(), nullptr, faces.Count()));
  END_TEST;
}

int UtcDaliNavigationIncompleteBinary(void)
{
  using Header = Dali::Scene3D::Internal::Algorithm::NavigationMeshHeader_V10;
  const auto original = GetTestColliderMesh(0u);
  Header header;
  std::memcpy(&header, original.Data(), sizeof(header));

  auto versioned = original;
  for(uint32_t version : {0u, 1u << 16, 2u << 16})
  {
    header.version = version;
    std::memcpy(versioned.Data(), &header, sizeof(header));
    DALI_TEST_EQUALS(bool(NavigationMeshFactory::CreateFromBuffer(versioned)), version != (2u << 16), TEST_LOCATION);
  }
  std::memcpy(&header, original.Data(), sizeof(header));
  versioned = original;
  versioned[0] = 0;
  DALI_TEST_CHECK(!NavigationMeshFactory::CreateFromBuffer(versioned));

  auto shortHeader = original;
  shortHeader.Resize(sizeof(header) - 1u);
  DALI_TEST_CHECK(!NavigationMeshFactory::CreateFromBuffer(shortHeader));

  auto shortTables = original;
  shortTables.Resize(header.dataOffset);
  DALI_TEST_CHECK(!NavigationMeshFactory::CreateFromBuffer(shortTables));

  auto incompleteHeader = header;
  incompleteHeader.dataOffset = sizeof(header) - 1u;
  auto incomplete = original;
  std::memcpy(incomplete.Data(), &incompleteHeader, sizeof(incompleteHeader));
  DALI_TEST_CHECK(!NavigationMeshFactory::CreateFromBuffer(incomplete));
  const auto edgesOffset = header.dataOffset + header.edgeDataOffset;
  const auto facesOffset = header.dataOffset + header.polyDataOffset;

  NavigationMesh::Edge edge;
  std::memcpy(&edge, original.Data() + edgesOffset, sizeof(edge));
  auto invalidEdge = original;
  auto noFace = edge;
  noFace.face[0] = header.polyCount;
  std::memcpy(invalidEdge.Data() + edgesOffset, &noFace, sizeof(noFace));
  DALI_TEST_CHECK(!NavigationMeshFactory::CreateFromBuffer(invalidEdge));

  edge.vertex[0] = header.vertexCount;
  std::memcpy(invalidEdge.Data() + edgesOffset, &edge, sizeof(edge));
  DALI_TEST_CHECK(!NavigationMeshFactory::CreateFromBuffer(invalidEdge));

  NavigationMesh::Face face;
  std::memcpy(&face, original.Data() + facesOffset, sizeof(face));
  auto invalidFace = original;
  auto noVertex = face;
  noVertex.vertex[0] = header.vertexCount;
  std::memcpy(invalidFace.Data() + facesOffset, &noVertex, sizeof(noVertex));
  DALI_TEST_CHECK(!NavigationMeshFactory::CreateFromBuffer(invalidFace));

  face.edge[0] = header.edgeCount;
  std::memcpy(invalidFace.Data() + facesOffset, &face, sizeof(face));
  DALI_TEST_CHECK(!NavigationMeshFactory::CreateFromBuffer(invalidFace));
  END_TEST;
}
