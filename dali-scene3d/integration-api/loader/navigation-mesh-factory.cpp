/*
 * Copyright (c) 2026 Samsung Electronics Co., Ltd.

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
 */

// CLASS HEADER
#include <dali-scene3d/integration-api/loader/navigation-mesh-factory.h>

// EXTERNAL INCLUDES
#include <dali/integration-api/debug.h>
#include <dali/integration-api/string-utils.h>
#include <dali/public-api/common/type-traits.h>

// INTERNAL INCLUDES
#include <dali-scene3d/internal/algorithm/navigation-mesh-impl.h>
#include <dali-scene3d/public-api/algorithm/navigation-mesh.h>
#include <dali/devel-api/adaptor-framework/file-stream.h>
#include <cstdlib>
#include <cstring>
#include <limits>

using Dali::Integration::ToStdString;

namespace DALI_NAMESPACE::Scene3D::Loader
{
UniquePtr<Algorithm::NavigationMesh> NavigationMeshFactory::CreateFromFile(Dali::String filename)
{
  std::string           stdFilename = ToStdString(filename);
  Dali::Vector<uint8_t> buffer;

  Dali::FileStream fileStream(stdFilename, Dali::FileStream::READ | Dali::FileStream::BINARY);
  auto             fin = fileStream.GetFile();

  if(DALI_UNLIKELY(!fin))
  {
    const int bufferLength = 128;
    char      lineBuffer[bufferLength];

    // Return type of stderror_r is different between system type. We should not use return value.
    [[maybe_unused]] auto ret = strerror_r(errno, lineBuffer, bufferLength - 1);

    DALI_LOG_ERROR("NavigationMesh: Can't open %s for reading: %s", stdFilename.c_str(), lineBuffer);
    return {};
  }

  if(DALI_UNLIKELY(fseek(fin, 0, SEEK_END)))
  {
    DALI_LOG_ERROR("NavigationMesh: Error reading file: %s\n", stdFilename.c_str());
    return {};
  }

  auto size = ftell(fin);
  if(DALI_UNLIKELY(size < 0))
  {
    DALI_LOG_ERROR("NavigationMesh: Error reading file: %s\n", stdFilename.c_str());
    return {};
  }

  auto fileSize = size_t(size);
  if(DALI_UNLIKELY(fseek(fin, 0, SEEK_SET)))
  {
    DALI_LOG_ERROR("NavigationMesh: Error reading file: %s\n", stdFilename.c_str());
    return {};
  }

  buffer.ResizeUninitialized(size_t(size));
  auto count = fread(buffer.Data(), 1, fileSize, fin);
  if(DALI_UNLIKELY(count != fileSize))
  {
    DALI_LOG_ERROR("NavigationMesh: Error reading file: %s\n", stdFilename.c_str());
    return {};
  }
  return CreateFromBuffer(buffer);
}

UniquePtr<Algorithm::NavigationMesh> NavigationMeshFactory::CreateFromBuffer(const Dali::Vector<uint8_t>& buffer)
{
  using namespace Dali::Scene3D::Algorithm;
  using Header = Internal::Algorithm::NavigationMeshHeader_V10;
  if(buffer.Size() < sizeof(Header))
  {
    return {};
  }
  Header header;
  std::memcpy(&header, buffer.Data(), sizeof(header));
  // Native meshes use version 0. The exporter encodes 1.0 as major << 16.
  constexpr uint32_t version1_0 = 1u << 16;
  if(std::memcmp(&header.checksum, "NAVM", sizeof(header.checksum)) != 0 ||
     (header.version != 0u && header.version != version1_0) ||
     header.dataOffset < sizeof(header) || header.dataOffset > buffer.Size() ||
     header.polyCount > NavigationMesh::NULL_FACE ||
     header.vertexCount > uint32_t(std::numeric_limits<VertexIndex>::max()) + 1u)
  {
    return {};
  }

  const auto*  data     = buffer.Data() + header.dataOffset;
  const size_t size     = buffer.Size() - header.dataOffset;
  const auto   hasTable = [&](uint32_t offset, uint32_t count, size_t elementSize, size_t alignment)
  {
    return offset <= size && count <= (size - offset) / elementSize &&
           (static_cast<size_t>(header.dataOffset) + offset) % alignment == 0u;
  };
  if(!hasTable(header.vertexDataOffset, header.vertexCount, sizeof(NavigationMesh::Vertex), alignof(NavigationMesh::Vertex)) ||
     !hasTable(header.edgeDataOffset, header.edgeCount, sizeof(NavigationMesh::Edge), alignof(NavigationMesh::Edge)) ||
     !hasTable(header.polyDataOffset, header.polyCount, sizeof(NavigationMesh::Face), alignof(NavigationMesh::Face)))
  {
    return {};
  }

  for(uint32_t i = 0u; i < header.edgeCount; ++i)
  {
    NavigationMesh::Edge edge;
    std::memcpy(&edge, data + header.edgeDataOffset + i * sizeof(edge), sizeof(edge));
    for(auto face : edge.face)
    {
      if(face != NavigationMesh::NULL_FACE && face >= header.polyCount)
      {
        return {};
      }
    }
    for(auto vertex : edge.vertex)
    {
      if(vertex >= header.vertexCount)
      {
        return {};
      }
    }
  }
  for(uint32_t i = 0u; i < header.polyCount; ++i)
  {
    NavigationMesh::Face face;
    std::memcpy(&face, data + header.polyDataOffset + i * sizeof(face), sizeof(face));
    for(auto vertex : face.vertex)
    {
      if(vertex >= header.vertexCount)
      {
        return {};
      }
    }
    for(auto edge : face.edge)
    {
      if(edge >= header.edgeCount)
      {
        return {};
      }
    }
  }
  auto impl = new Scene3D::Internal::Algorithm::NavigationMesh(buffer);
  return MakeUnique<Algorithm::NavigationMesh>(impl);
}

UniquePtr<Algorithm::NavigationMesh> NavigationMeshFactory::CreateFromVertexFaceList(const Vector3* vertices, const Vector3* vertexNormals, uint32_t vertexCount, const uint32_t* faceIndices, uint32_t indexCount)
{
  // The function takes the data and creates a binary buffer out of it
  using namespace Dali::Scene3D::Algorithm;
  if((vertexCount && !vertices) || (indexCount / 3u && !faceIndices) ||
     vertexCount > uint32_t(std::numeric_limits<VertexIndex>::max()) + 1u ||
     indexCount / 3u > NavigationMesh::NULL_FACE)
  {
    return {};
  }
  auto header = Internal::Algorithm::NavigationMeshHeader_V10();

  // create header
  header.checksum = *Dali::AssumeAlignedCast<const uint32_t*>("NAVM");
  header.version  = 0; // latest version

  // Copy given vertices
  std::vector<NavigationMesh::Vertex> meshVertices;
  meshVertices.reserve(vertexCount);
  for(auto i = 0u; i < vertexCount; ++i)
  {
    meshVertices.emplace_back();
    meshVertices.back().x = vertices[i].x;
    meshVertices.back().y = vertices[i].y;
    meshVertices.back().z = vertices[i].z;
  }

  // copy faces and edges
  std::vector<NavigationMesh::Face> meshFaces;
  meshFaces.resize(indexCount / 3);
  auto i              = 0u;
  bool computeNormals = (vertexNormals == nullptr);
  for(auto& f : meshFaces)
  {
    if(faceIndices[i] >= vertexCount || faceIndices[i + 1u] >= vertexCount || faceIndices[i + 2u] >= vertexCount)
    {
      return {};
    }
    f.vertex[0] = faceIndices[i];
    f.vertex[1] = faceIndices[i + 1];
    f.vertex[2] = faceIndices[i + 2];

    // compute normals (if not supplied)
    if(computeNormals)
    {
      auto v01 = Vector3(meshVertices[f.vertex[1]].coordinates) - Vector3(meshVertices[f.vertex[0]].coordinates);
      auto v02 = Vector3(meshVertices[f.vertex[2]].coordinates) - Vector3(meshVertices[f.vertex[0]].coordinates);
      auto n   = v01.Cross(v02);
      n.Normalize();
      f.normal[0] = n.x;
      f.normal[1] = n.y;
      f.normal[2] = n.z;
    }
    else
    {
      auto& n0 = vertexNormals[faceIndices[i]];
      auto& n1 = vertexNormals[faceIndices[i + 1]];
      auto& n2 = vertexNormals[faceIndices[i + 2]];

      auto faceNormal = (n0 + n1 + n2) / 3.0f;
      faceNormal.Normalize();
      f.normal[0] = faceNormal.x;
      f.normal[1] = -faceNormal.y;
      f.normal[2] = faceNormal.z;
    }
    i += 3;
  }

  // Create edges, in this case we don't care about duplicates
  // This mesh cannot be used for navigation
  std::vector<NavigationMesh::Edge> meshEdges;
  meshEdges.reserve(meshFaces.size() * 3);
  i = 0;
  for(auto& f : meshFaces)
  {
    for(auto k = 0u; k < 3; ++k)
    {
      meshEdges.emplace_back();
      auto& edge     = meshEdges.back();
      edge.face[0]   = i;
      edge.face[1]   = NavigationMesh::NULL_FACE;
      edge.vertex[0] = f.vertex[k];
      edge.vertex[1] = f.vertex[(k + 1) % 3];
    }
    ++i;
  }

  Dali::Vector<uint8_t> navigationMeshBinary;

  // Build navigationMeshBinary binary
  navigationMeshBinary.Insert(navigationMeshBinary.End(),
                              reinterpret_cast<uint8_t*>(&header),
                              reinterpret_cast<uint8_t*>(&header) + sizeof(Internal::Algorithm::NavigationMeshHeader_V10));

  auto& h = *Dali::AssumeAlignedCast<decltype(header)*>(navigationMeshBinary.Data());

  h.dataOffset       = sizeof(header);
  h.edgeCount        = meshEdges.size();
  h.polyCount        = meshFaces.size();
  h.vertexCount      = meshVertices.size();
  h.gravityVector[0] = 0.0f;
  h.gravityVector[1] = -1.0f;
  h.gravityVector[2] = 0.0f;
  h.version          = 0;
  h.vertexDataOffset = 0;
  h.edgeDataOffset   = meshVertices.size() * sizeof(NavigationMesh::Vertex);
  h.polyDataOffset   = h.edgeDataOffset + meshEdges.size() * sizeof(NavigationMesh::Edge);

  // Copy data
  navigationMeshBinary.Insert(navigationMeshBinary.End(),
                              reinterpret_cast<uint8_t*>(meshVertices.data()),
                              reinterpret_cast<uint8_t*>(meshVertices.data()) + (meshVertices.size() * sizeof(NavigationMesh::Vertex)));
  navigationMeshBinary.Insert(navigationMeshBinary.End(),
                              reinterpret_cast<uint8_t*>(meshEdges.data()),
                              reinterpret_cast<uint8_t*>(meshEdges.data()) + (meshEdges.size() * sizeof(NavigationMesh::Edge)));
  navigationMeshBinary.Insert(navigationMeshBinary.End(),
                              reinterpret_cast<uint8_t*>(meshFaces.data()),
                              reinterpret_cast<uint8_t*>(meshFaces.data()) + (meshFaces.size() * sizeof(NavigationMesh::Face)));

  return NavigationMeshFactory::CreateFromBuffer(navigationMeshBinary);
}

UniquePtr<Algorithm::NavigationMesh> NavigationMeshFactory::CreateFromVertexFaceList(const Dali::Vector<Vector3>& vertices, const Dali::Vector<Vector3>& normals, const Dali::Vector<uint32_t>& faceIndices)
{
  if(!normals.Empty() && normals.Count() < vertices.Count())
  {
    return {};
  }
  return CreateFromVertexFaceList(vertices.Data(), normals.Empty() ? nullptr : normals.Data(), vertices.Count(), faceIndices.Data(), faceIndices.Count());
}

Dali::Vector<uint8_t> NavigationMeshFactory::GetMeshBinary(const Dali::Scene3D::Algorithm::NavigationMesh& navigationMesh)
{
  auto& meshImpl = Internal::Algorithm::GetImplementation(navigationMesh);

  // Return as mutable copy
  return meshImpl.GetData();
}

} //namespace DALI_NAMESPACE::Scene3D::Loader
