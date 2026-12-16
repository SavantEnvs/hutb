// Fuzz OpenDRIVE (.xodr) map loading: carla::opendrive::OpenDriveParser::Load runs every
// opendrive/parser/*Parser (GeoReference first, then roads, lanes, geometry, junctions, signals,
// objects, controllers) and road::MapBuilder, then the queries clients make on a loaded map.
#include <carla/opendrive/OpenDriveParser.h>
#include <carla/road/Map.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  const std::string xodr(reinterpret_cast<const char *>(data), size);
  try {
    // Load() reports malformed input by throwing (std::stod, boost, carla::throw_exception);
    // that is its documented error path, not a defect.
    auto map = carla::opendrive::OpenDriveParser::Load(xodr);
    if (!map) {
      return 0;
    }
    (void)map->GetGeoReference();
    auto topology = map->GenerateTopology();
    auto waypoints = map->GenerateWaypoints(2.0);
    for (size_t i = 0; i < waypoints.size() && i < 64; ++i) {
      const auto &wp = waypoints[i];
      auto t = map->ComputeTransform(wp);
      (void)map->GetLaneWidth(wp);
      (void)map->GetNext(wp, 1.0);
      (void)map->GetPrevious(wp, 1.0);
      (void)map->GetRight(wp);
      (void)map->GetLeft(wp);
      (void)map->GetClosestWaypointOnRoad(t.location);
    }
    (void)map->GenerateWaypointsOnRoadEntries();
    (void)map->GetAllCrosswalkZones();
  } catch (const std::exception &) {
  }
  return 0;
}
