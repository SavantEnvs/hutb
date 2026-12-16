// Fuzz OpenDRIVE (.xodr) -> road mesh generation: what the CARLA server runs for a standalone
// OpenDRIVE map (road::Map::GenerateMesh/GenerateChunkedMesh, MeshFactory, geom::Mesh).
#include <carla/opendrive/OpenDriveParser.h>
#include <carla/road/Map.h>
#include <carla/rpc/OpendriveGenerationParameters.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  const std::string xodr(reinterpret_cast<const char *>(data), size);
  try {
    auto map = carla::opendrive::OpenDriveParser::Load(xodr);
    if (!map) {
      return 0;
    }
    auto mesh = map->GenerateMesh(2.0);
    (void)mesh.GetVertices().size();
    (void)map->GetAllCrosswalkMesh();
    carla::rpc::OpendriveGenerationParameters params;
    auto chunks = map->GenerateChunkedMesh(params);
    for (auto &chunk : chunks) {
      if (chunk) {
        (void)chunk->GetIndexes().size();
      }
    }
  } catch (const std::exception &) {
  }
  return 0;
}
