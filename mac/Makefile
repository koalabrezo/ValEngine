# Builds the rules and their tests on a Mac, with only the Command Line Tools:  make -C mac -j8 test
# The list of the rules is the one in CMakeLists.txt, so that nothing is left out when it changes.
ROOT := $(abspath ..)
OUT := $(ROOT)/build/mac
RULES := $(filter-out src/engine/core/safe_file.cpp src/platform/virtual_keys.cpp, \
  $(shell sed -n '/add_library(val_rules/,/)/p' $(ROOT)/CMakeLists.txt | grep -oE 'src/[a-z_/]+\.cpp')) \
  src/platform/mac/safe_file.cpp src/platform/mac/virtual_keys.cpp src/platform/mac/game_reader.cpp
TESTS := $(shell sed -n 's/^foreach(name \(language abilities.*\))$$/\1/p' $(ROOT)/CMakeLists.txt)
# No fused multiply-add: on Windows each operation is rounded on its own, and the rules must give the same numbers.
CXXFLAGS := -std=c++20 -O2 -g -Wall -Wextra -ffp-contract=off -fblocks -mmacosx-version-min=14.0 -MMD -MP \
  -I$(ROOT)/src -I$(OUT)/generated -DSTATS_FILE='"$(ROOT)/tests/weapon_stats.txt"' $(EXTRA)
OBJ := $(RULES:%.cpp=$(OUT)/%.o)
LIB := $(OUT)/libval_rules.a
BINS := $(TESTS:%=$(OUT)/%_tests)

.PHONY: all test
.SECONDARY:
all: $(BINS)
$(OUT)/generated/data_versions_text.h: $(ROOT)/data_versions.txt $(ROOT)/src/engine/core/data_versions_text.h.in
	@mkdir -p $(@D)
	@awk 'NR==FNR{t=t $$0 "\n"; next} {i=index($$0,"@DATA_VERSIONS@"); if(i) print substr($$0,1,i-1) t substr($$0,i+15); else print}' $^ > $@
$(OUT)/%.o: $(ROOT)/%.cpp | $(OUT)/generated/data_versions_text.h
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -c $< -o $@
$(LIB): $(OBJ)
	libtool -static -o $@ $^
$(OUT)/%_tests: $(OUT)/tests/%_tests.o $(LIB)
	$(CXX) $(EXTRA) -mmacosx-version-min=14.0 $^ -framework Carbon -o $@
test: $(TESTS:%=run-%)
run-%: $(OUT)/%_tests
	@$< > $(OUT)/$*.log 2>&1; r=$$?; \
	  printf '%-16s %s  %s ok, %s failed\n' $* "$$([ $$r = 0 ] && echo passed || echo "FAILED ($$r)")" \
	  "$$(grep -c '^ok' $(OUT)/$*.log)" "$$(grep -c '^FAIL' $(OUT)/$*.log)"; exit $$r
-include $(OBJ:.o=.d) $(TESTS:%=$(OUT)/tests/%_tests.d)

# The game itself: mac/deps.sh once, and then  make -C mac -j8 game  and  build/mac/ValEngine
DXMT := $(ROOT)/build/deps/dxmt
VKD3D := $(ROOT)/build/deps/vkd3d/out/libvkd3d-shader.a
DRAW_FLAGS := -isystem $(ROOT)/third_party/imgui -isystem $(ROOT)/third_party/imgui/backends -isystem $(ROOT)/mac/include -isystem $(DXMT)/include/native/windows -isystem $(DXMT)/include/native/directx
$(OUT)/draws/%.o: $(ROOT)/% $(wildcard $(ROOT)/mac/include/*.h $(ROOT)/mac/include/*/*.h)
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) $(DRAW_FLAGS) -c $< -o $@
# Its files are the ones of CMakeLists.txt, less what only Windows has: src/platform/mac does that part.
WINDOWS_ONLY := src/engine/core/bytes.cpp src/engine/video/video_player.cpp src/app/file_picker.cpp
GAME := $(filter-out $(WINDOWS_ONLY),$(shell sed -n -e '/add_library(val_engine/,/)/p' -e '/add_library(val_game/,/)/p' -e '/add_executable(ValEngine/,/)/p' \
  $(ROOT)/CMakeLists.txt | grep -oE 'src/[a-z_/]+\.cpp')) $(addprefix third_party/imgui/,imgui.cpp imgui_draw.cpp imgui_tables.cpp imgui_widgets.cpp \
  backends/imgui_impl_dx11.cpp) $(addprefix src/platform/mac/,bytes.cpp outlines.cpp window.mm win32.cpp imgui_window.cpp not_yet.cpp xaudio2.cpp unpack.cpp movie.mm video_player.cpp file_picker.cpp)
GAME_OBJ := $(addprefix $(OUT)/draws/,$(addsuffix .o,$(GAME)))
$(OUT)/draws/src/platform/mac/movie.mm.o: CXXFLAGS += -fobjc-arc
.PHONY: game
game: $(OUT)/ValEngine
$(OUT)/ValEngine: $(GAME_OBJ) $(LIB) $(VKD3D)
	$(CXX) $(EXTRA) -mmacosx-version-min=14.0 $^ -L$(DXMT)/build/src/dxmt-native -ldxmt-native -Wl,-rpath,$(DXMT)/build/src/dxmt-native \
	  -framework AppKit -framework QuartzCore -framework Metal -framework CoreText -framework Carbon -framework AudioToolbox -framework AVFoundation -framework CoreMedia -framework CoreVideo \
	  -framework UniformTypeIdentifiers -lcompression -Wl,-dead_strip -o $@
-include $(GAME_OBJ:.o=.d)

# What the Mac does in the place of Windows
.PHONY: mac-test
mac-test: $(OUT)/mac_sound_tests $(OUT)/mac_files_tests $(OUT)/test.mp4
	@$(OUT)/mac_sound_tests
	@$(OUT)/mac_files_tests $(OUT)/test.mp4
$(OUT)/test.mp4:
	@ffmpeg -v error -y -f lavfi -i "color=red:s=320x180:r=30:d=1" -f lavfi -i "color=blue:s=320x180:r=30:d=1" \
	  -f lavfi -i "aevalsrc=.5*sin(2764*t)|.5*sin(2764*t)*lt(t\,1):s=48000:d=2" -filter_complex "[0][1]concat=n=2:v=1[v]" -map "[v]" -map 2 \
	  -c:v libx264 -pix_fmt yuv420p -c:a aac -b:a 192k -shortest $@
$(OUT)/mac_files_tests: $(addprefix $(OUT)/draws/,mac/tests/files_tests.cpp.o src/engine/core/chunks.cpp.o src/game/weapons/skins.cpp.o $(addprefix src/platform/mac/,bytes.cpp.o unpack.cpp.o movie.mm.o)) $(LIB)
	$(CXX) $(EXTRA) -mmacosx-version-min=14.0 $^ -framework AppKit -framework AVFoundation -framework CoreMedia -framework CoreVideo -framework UniformTypeIdentifiers \
	  -framework Carbon -framework QuartzCore -lcompression -o $@
$(OUT)/mac_sound_tests: $(addprefix $(OUT)/draws/,mac/tests/sound_tests.cpp.o src/engine/audio/sound.cpp.o src/platform/mac/xaudio2.cpp.o)
	$(CXX) $(EXTRA) -mmacosx-version-min=14.0 $^ -framework AudioToolbox -o $@
