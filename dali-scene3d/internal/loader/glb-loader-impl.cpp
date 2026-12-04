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

// FILE HEADER
#include <dali-scene3d/internal/loader/glb-loader-impl.h>

// EXTERNAL INCLUDES
#include <dali/devel-api/adaptor-framework/file-stream.h>
#include <dali/integration-api/debug.h>
#include <dali/integration-api/string-utils.h>
#include <limits>
#include <locale>

// INTERNAL INCLUDES
#include <dali-scene3d/integration-api/loader/load-result.h>
#include <dali-scene3d/integration-api/loader/utils.h>
#include <dali-scene3d/internal/loader/gltf2-util.h>

namespace gt = gltf2;
namespace js = json;

namespace DALI_NAMESPACE::Scene3D::Loader::Internal
{
namespace
{
static constexpr uint32_t GLB_MAGIC       = 0x46546C67;
static constexpr uint32_t JSON_CHUNK_TYPE = 0x4E4F534A;
static constexpr uint32_t DATA_CHUNK_TYPE = 0x004E4942;

struct GlbHeader
{
  uint32_t magic;
  uint32_t version;
  uint32_t length;
};

struct ChunkHeader
{
  uint32_t chunkLength;
  uint32_t chunkType;
};

bool ReadChunk(std::istream& stream, uint32_t containerLength, uint32_t expectedType, std::vector<uint8_t>& data)
{
  const auto position = stream.tellg();
  if(position < 0 || position > containerLength || containerLength - static_cast<uint32_t>(position) < sizeof(ChunkHeader))
  {
    return false;
  }
  const auto  remaining = containerLength - static_cast<uint32_t>(position) - sizeof(ChunkHeader);
  ChunkHeader header{};
  if(!stream.read(reinterpret_cast<char*>(&header), sizeof(header)) || header.chunkType != expectedType)
  {
    return false;
  }
  if(header.chunkLength > remaining ||
     static_cast<uint64_t>(header.chunkLength) > static_cast<uint64_t>(std::numeric_limits<std::streamsize>::max()))
  {
    return false;
  }
  data.resize(header.chunkLength);
  return data.empty() || static_cast<bool>(stream.read(reinterpret_cast<char*>(data.data()), header.chunkLength));
}

} // namespace

bool GlbLoaderImpl::LoadModel(const Dali::String& url, Dali::Scene3D::Loader::LoadResult& result)
{
  using Dali::Integration::ToStdString;
  std::string      stdUrl = ToStdString(url);
  Dali::FileStream fileStream(stdUrl, FileStream::READ | FileStream::BINARY);
  auto&            stream = fileStream.GetStream();
  stream.imbue(std::locale::classic());
  if(!stream.rdbuf()->in_avail())
  {
    DALI_LOG_ERROR("Load Model file is failed, url : %s\n", stdUrl.c_str());
    return false;
  }

  GlbHeader glbHeader{};
  stream.clear();
  stream.seekg(0, stream.end);
  const auto end = stream.tellg();
  stream.seekg(0, stream.beg);
  if(end < 0 || !stream.read(reinterpret_cast<char*>(&glbHeader), sizeof(glbHeader)) || glbHeader.magic != GLB_MAGIC ||
     glbHeader.length < sizeof(GlbHeader) || glbHeader.length > end)
  {
    DALI_LOG_ERROR("Wrong file format, url : %s\n", stdUrl.c_str());
    return false;
  }

  std::vector<uint8_t> jsonChunkData;
  if(!ReadChunk(stream, glbHeader.length, JSON_CHUNK_TYPE, jsonChunkData))
  {
    DALI_LOG_ERROR("Invalid GLB JSON chunk.\n");
    return false;
  }
  std::string gltfText(jsonChunkData.begin(), jsonChunkData.end());

  const uint64_t       binaryChunkOffset = sizeof(GlbHeader) + sizeof(ChunkHeader) + static_cast<uint64_t>(jsonChunkData.size());
  std::vector<uint8_t> binaryChunkData;
  if(glbHeader.length > binaryChunkOffset && !ReadChunk(stream, glbHeader.length, DATA_CHUNK_TYPE, binaryChunkData))
  {
    DALI_LOG_ERROR("Invalid GLB binary chunk.\n");
    return false;
  }

  json::unique_ptr root(json_parse(gltfText.c_str(), gltfText.size()));
  if(!root)
  {
    DALI_LOG_ERROR("Failed to parse %s\n", stdUrl.c_str());
    return false;
  }

  gt::Document document;

  bool isMRendererModel(false);
  if(!Gltf2Util::GenerateDocument(root, document, isMRendererModel))
  {
    DALI_LOG_ERROR("Failed to parse %s\n", stdUrl.c_str());
    return false;
  }

  auto                         path = stdUrl.substr(0, stdUrl.rfind('/') + 1);
  Gltf2Util::ConversionContext context{result, path, INVALID_INDEX, {}, {}};

  auto& outBuffers = context.mOutput.mResources.mBuffers;
  outBuffers.Reserve(document.mBuffers.size());
  if(!binaryChunkData.empty())
  {
    Dali::Vector<uint8_t> buffer;
    buffer.Resize(binaryChunkData.size());
    std::copy(binaryChunkData.begin(), binaryChunkData.end(), buffer.Begin());
    outBuffers.PushBack(BufferDefinition(std::move(buffer)));
  }

  Gltf2Util::ConvertGltfToContext(document, context, isMRendererModel);

  return true;
}

} //namespace DALI_NAMESPACE::Scene3D::Loader::Internal
