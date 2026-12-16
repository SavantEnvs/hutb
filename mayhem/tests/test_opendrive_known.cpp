// Known-answer checks of the OpenDRIVE loader on a small hand-written map (mayhem/tests/known.xodr
// is embedded below so the test needs no file): road/lane structure, geo reference and waypoints.
#include <carla/opendrive/OpenDriveParser.h>
#include <carla/road/Map.h>
#include <gtest/gtest.h>

#include <cmath>
#include <string>

static const char *kXodr = R"XODR(<?xml version="1.0" standalone="yes"?>
<OpenDRIVE>
  <header revMajor="1" revMinor="4" name="known" version="1">
    <geoReference><![CDATA[+proj=tmerc +lat_0=49.0 +lon_0=8.0 +k=1 +x_0=0 +y_0=0 +datum=WGS84 +units=m]]></geoReference>
  </header>
  <road name="r0" length="100.0" id="0" junction="-1">
    <link></link>
    <planView>
      <geometry s="0.0" x="0.0" y="0.0" hdg="0.0" length="100.0"><line/></geometry>
    </planView>
    <elevationProfile></elevationProfile>
    <lateralProfile></lateralProfile>
    <lanes>
      <laneSection s="0.0">
        <left>
          <lane id="1" type="driving" level="false"><link></link><width sOffset="0.0" a="3.5" b="0.0" c="0.0" d="0.0"/></lane>
        </left>
        <center>
          <lane id="0" type="none" level="false"><link></link></lane>
        </center>
        <right>
          <lane id="-1" type="driving" level="false"><link></link><width sOffset="0.0" a="3.5" b="0.0" c="0.0" d="0.0"/></lane>
        </right>
      </laneSection>
    </lanes>
  </road>
</OpenDRIVE>
)XODR";

TEST(opendrive_known, loads_straight_road) {
  auto map = carla::opendrive::OpenDriveParser::Load(kXodr);
  ASSERT_TRUE(map.has_value());
  const auto &geo = map->GetGeoReference();
  EXPECT_NEAR(geo.latitude, 49.0, 1e-9);
  EXPECT_NEAR(geo.longitude, 8.0, 1e-9);

  auto topology = map->GenerateTopology();
  EXPECT_EQ(topology.size(), 1u);

  auto waypoints = map->GenerateWaypoints(10.0);
  EXPECT_EQ(waypoints.size(), 20u);  // 2 driving lanes x 10 samples over 100 m
  for (const auto &wp : waypoints) {
    EXPECT_EQ(wp.road_id, 0u);
    EXPECT_NEAR(map->GetLaneWidth(wp), 3.5, 1e-9);
  }
  auto wp = map->GetClosestWaypointOnRoad(carla::geom::Location(50.0f, 1.75f, 0.0f));
  ASSERT_TRUE(wp.has_value());
  auto t = map->ComputeTransform(*wp);
  EXPECT_NEAR(t.location.x, 50.0, 0.5);
  EXPECT_NEAR(std::abs(t.location.y), 1.75, 1e-3);
}

TEST(opendrive_known, rejects_non_xml) {
  auto map = carla::opendrive::OpenDriveParser::Load("this is not xml");
  EXPECT_FALSE(map.has_value());
}
