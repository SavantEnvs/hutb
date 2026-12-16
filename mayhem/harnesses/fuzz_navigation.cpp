// Fuzz the pedestrian navmesh loader: the client receives the map's Recast/Detour navigation mesh
// binary from the server (Client::GetNavigationMesh -> client/detail/WalkerNavigation.cpp) and hands
// it to carla::nav::Navigation::Load(std::vector<uint8_t>), which parses the MSET set header and each
// tile header + tile blob into a dtNavMesh. On success, query it the way the walker AI does.
#include <carla/geom/Location.h>
#include <carla/nav/Navigation.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  try {
    carla::nav::Navigation nav;
    // GetRandomLocation draws from rand(); seed it per input so each run depends only on its input.
    nav.SetSeed(1u);
    if (nav.Load(std::vector<uint8_t>(data, data + size))) {
      carla::geom::Location from, to;
      if (nav.GetRandomLocation(from) && nav.GetRandomLocation(to)) {
        std::vector<carla::geom::Location> path;
        std::vector<unsigned char> area;
        nav.GetPath(from, to, nullptr, path, area);
      }
    }
  } catch (const std::exception &) {
  }
  return 0;
}
