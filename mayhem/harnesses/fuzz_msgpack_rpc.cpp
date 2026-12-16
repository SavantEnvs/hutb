// Fuzz msgpack decoding of the RPC types the CARLA client and server exchange: the bytes of an
// RPC payload are unpacked with carla::MsgPack::UnPack<T> (clmdep_msgpack + MSGPACK_DEFINE_ARRAY
// converters + carla/MsgPackAdaptors.h for boost::optional / boost::variant2). The first input byte
// selects which type the rest of the payload is decoded as, as an RPC method's signature does.
#include <carla/MsgPack.h>
#include <carla/MsgPackAdaptors.h>
#include <carla/rpc/Actor.h>
#include <carla/rpc/ActorDefinition.h>
#include <carla/rpc/ActorDescription.h>
#include <carla/rpc/Command.h>
#include <carla/rpc/CommandResponse.h>
#include <carla/rpc/EpisodeInfo.h>
#include <carla/rpc/EpisodeSettings.h>
#include <carla/rpc/MapInfo.h>
#include <carla/rpc/OpendriveGenerationParameters.h>
#include <carla/rpc/Response.h>
#include <carla/rpc/VehiclePhysicsControl.h>
#include <carla/rpc/WeatherParameters.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <string>
#include <vector>

namespace {

template <typename T>
void Decode(const unsigned char *data, size_t size) {
  T value = carla::MsgPack::UnPack<T>(data, size);
  // Re-encode what was decoded: exercises the pack side of the same converters.
  auto buf = carla::MsgPack::Pack(value);
  (void)carla::MsgPack::UnPack<T>(buf);
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  if (size < 1) {
    return -1;
  }
  const uint8_t selector = data[0];
  const unsigned char *payload = data + 1;
  const size_t len = size - 1;
  using namespace carla::rpc;
  try {
    switch (selector % 12) {
      case 0: Decode<std::vector<Command>>(payload, len); break;
      case 1: Decode<ActorDescription>(payload, len); break;
      case 2: Decode<std::vector<ActorDefinition>>(payload, len); break;
      case 3: Decode<EpisodeSettings>(payload, len); break;
      case 4: Decode<VehiclePhysicsControl>(payload, len); break;
      case 5: Decode<MapInfo>(payload, len); break;
      case 6: Decode<std::vector<Actor>>(payload, len); break;
      case 7: Decode<EpisodeInfo>(payload, len); break;
      case 8: Decode<std::vector<CommandResponse>>(payload, len); break;
      case 9: Decode<WeatherParameters>(payload, len); break;
      case 10: Decode<OpendriveGenerationParameters>(payload, len); break;
      case 11: Decode<Response<std::vector<std::string>>>(payload, len); break;
    }
  } catch (const std::exception &) {
    // clmdep_msgpack reports malformed / mistyped payloads with exceptions (type_error,
    // insufficient_bytes, ...): its documented error path.
  }
  return 0;
}
