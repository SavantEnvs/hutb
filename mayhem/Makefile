# Builds the parts of LibCarla that compile without Unreal Engine or a live simulator, in two
# variants under mayhem/build/ (gitignored by upstream's `build/` rule):
#   make VARIANT=fuzz   CXXFLAGS_EXTRA="$SANITIZER_FLAGS $DEBUG_FLAGS"   -> build/fuzz/libcarla_fuzz.a
#   make VARIANT=fuzz   ... client                                       -> build/fuzz/libcarla_client.a
#   make VARIANT=test   CXXFLAGS_EXTRA="-O2 $COVERAGE_FLAGS" tests       -> build/test/carla_tests
# Incremental: a re-run only rebuilds what changed (make tracks headers via -MMD).
S        := ../LibCarla/source
VARIANT  ?= fuzz
OUT      := build/$(VARIANT)
RPCLIB   ?= /opt/toolchains/deps/rpclib/include
RECAST   ?= /opt/toolchains/deps/recast/include
CXX      ?= clang++
CPPFLAGS := -I$(S) -I$(OUT)/gen -I$(S)/third-party -isystem $(RPCLIB) -isystem $(RECAST) -DBOOST_ERROR_CODE_HEADER_ONLY
CXXFLAGS := -std=c++17 -w $(CXXFLAGS_EXTRA)

LIB_SRCS := $(wildcard $(S)/carla/opendrive/*.cpp $(S)/carla/opendrive/parser/*.cpp \
              $(S)/carla/road/*.cpp $(S)/carla/road/*/*.cpp $(S)/carla/geom/*.cpp \
              $(S)/carla/rpc/*.cpp $(S)/carla/sensor/Deserializer.cpp $(S)/carla/sensor/s11n/*.cpp $(S)/third-party/odrSpiral/*.cpp $(S)/third-party/pugixml/*.cpp) \
            $(S)/carla/StringUtil.cpp $(S)/carla/Exception.cpp $(S)/carla/Buffer.cpp
LIB_OBJS := $(patsubst $(S)/%.cpp,$(OUT)/%.o,$(LIB_SRCS))

# The client library around carla::nav::Navigation (its WalkerManager drives client::World / the
# detail::Simulator), linked only into fuzz_navigation together with rpclib, Recast/Detour and libpng.
# A static archive: the linker pulls just the objects Navigation actually reaches.
CLIENT_SRCS := $(wildcard $(S)/carla/nav/*.cpp $(S)/carla/client/*.cpp $(S)/carla/client/detail/*.cpp \
                 $(S)/carla/sensor/data/*.cpp $(S)/carla/streaming/*.cpp $(S)/carla/streaming/detail/*.cpp \
                 $(S)/carla/streaming/detail/tcp/*.cpp $(S)/carla/streaming/low_level/*.cpp \
                 $(S)/carla/multigpu/*.cpp $(S)/carla/trafficmanager/*.cpp $(S)/carla/actors/*.cpp) \
               $(S)/carla/FileSystem.cpp
CLIENT_OBJS := $(patsubst $(S)/%.cpp,$(OUT)/%.o,$(CLIENT_SRCS))
# Detour + DetourCrowd parse the navmesh tile blobs Navigation::Load hands to dtNavMesh::addTile, so
# they are part of the fuzzed surface: compiled here from the pinned source in /opt/toolchains/deps
# with the same (sanitizer + SanCov) flags, not taken from the prebuilt uninstrumented libs.
RECAST_SRC  ?= /opt/toolchains/deps/recast/src
DETOUR_SRCS := $(wildcard $(RECAST_SRC)/Detour/Source/*.cpp $(RECAST_SRC)/DetourCrowd/Source/*.cpp)
DETOUR_OBJS := $(patsubst $(RECAST_SRC)/%.cpp,$(OUT)/recast/%.o,$(DETOUR_SRCS))
CLIENT_OBJS += $(DETOUR_OBJS)

# Upstream's client test binary (LibCarla/cmake/test/CMakeLists.txt, Build type "Client"): every file
# under test/, test/common/, test/client/ and carla/profiler/, with the same defines, plus our
# known-answer OpenDRIVE test. test_opendrive.cpp reads the opendrive-test-files content that
# Util/BuildTools/Check.sh clones (tag 0.1.4), cached by the Dockerfile under /opt/toolchains/deps.
TEST_CONTENT ?= /opt/toolchains/deps/opendrive-test-files/src
TEST_SRCS := $(wildcard $(S)/test/*.cpp $(S)/test/common/*.cpp $(S)/test/client/*.cpp $(S)/carla/profiler/*.cpp) \
             tests/test_opendrive_known.cpp
TEST_DEFS := -DLIBCARLA_ENABLE_PROFILER -DLIBCARLA_WITH_GTEST -DLIBCARLA_TEST_CONTENT_FOLDER='"$(TEST_CONTENT)"'
TEST_OBJS := $(patsubst %.cpp,$(OUT)/t/%.o,$(notdir $(TEST_SRCS)))

all: $(OUT)/libcarla_fuzz.a

client: $(OUT)/libcarla_client.a

$(OUT)/libcarla_client.a: $(CLIENT_OBJS)
	rm -f $@ && ar rcs $@ $^

# carla/Version.h is generated from Version.h.in (as upstream's cmake/Setup.sh do), into the build
# dir so the source tree stays clean.
VERSION_H := $(OUT)/gen/carla/Version.h
$(VERSION_H): $(S)/carla/Version.h.in
	@mkdir -p $(dir $@)
	sed 's/$${CARLA_VERSION}/'"$$(git -C $(S) describe --tags --always 2>/dev/null || echo unknown)"'/' $< > $@
$(CLIENT_OBJS): | $(VERSION_H)

$(OUT)/libcarla_fuzz.a: $(LIB_OBJS)
	rm -f $@ && ar rcs $@ $^

$(OUT)/%.o: $(S)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(OUT)/recast/%.o: $(RECAST_SRC)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) -I$(RECAST_SRC)/Detour/Include -I$(RECAST_SRC)/DetourCrowd/Include $(CXXFLAGS) -MMD -MP -c $< -o $@

vpath %.cpp $(S)/test $(S)/test/common $(S)/test/client $(S)/carla/profiler tests
$(OUT)/t/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) -I$(S)/test -I$(S) $(TEST_DEFS) $(CXXFLAGS) -MMD -MP -c $< -o $@

# Linked like upstream's libcarla_test_client: the client library, rpclib, Boost.Filesystem, libpng.
RPCLIB_A ?= /opt/toolchains/deps/rpclib/lib/librpc.a
$(TEST_OBJS): | $(VERSION_H)
$(OUT)/carla_tests: $(TEST_OBJS) $(OUT)/libcarla_client.a $(OUT)/libcarla_fuzz.a
	$(CXX) $(CXXFLAGS) $(TEST_OBJS) -Wl,--start-group $(OUT)/libcarla_client.a $(OUT)/libcarla_fuzz.a -Wl,--end-group \
	    $(RPCLIB_A) -lboost_filesystem -lpng -lz -lgtest_main -lgtest -lpthread -o $@

tests: $(OUT)/carla_tests

-include $(LIB_OBJS:.o=.d) $(TEST_OBJS:.o=.d) $(CLIENT_OBJS:.o=.d)
.PHONY: all client tests
