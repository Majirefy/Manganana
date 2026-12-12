CXX ?= clang++
SDL_CFLAGS := $(shell sdl2-config --cflags)
SDL_LIBS := $(shell sdl2-config --libs) -lSDL2_ttf
CURL_CFLAGS := $(shell curl-config --cflags)
CURL_LIBS := $(shell curl-config --libs)
WEBP_PREFIX ?= /opt/homebrew
WEBP_CFLAGS ?= -I$(WEBP_PREFIX)/include
WEBP_LIBS ?= -L$(WEBP_PREFIX)/lib -lwebp
OPENSSL_PREFIX ?= /opt/homebrew/opt/openssl@3
OPENSSL_CFLAGS ?= -I$(OPENSSL_PREFIX)/include
OPENSSL_LIBS ?= -L$(OPENSSL_PREFIX)/lib -lcrypto
CXXFLAGS ?= -std=c++17 -O2 -g -Wall -Wextra -Wno-unused-parameter -MMD -MP
CPPFLAGS := -Isrc -Ibuild/generated -Ithird_party/stb -Ithird_party -Ithird_party/json $(SDL_CFLAGS) $(CURL_CFLAGS) $(WEBP_CFLAGS) $(OPENSSL_CFLAGS) -D_THREAD_SAFE
LDFLAGS := $(SDL_LIBS) $(CURL_LIBS) $(WEBP_LIBS) $(OPENSSL_LIBS)

SRC := $(filter-out src/ui/gles_canvas.cpp,$(shell find src -name '*.cpp' | sort))
OBJ := $(SRC:src/%.cpp=build/%.o)
DEPS := $(OBJ:.o=.d)
BIN := manganana
VERSION_HEADER := build/generated/manganana_version.hpp


.PHONY: all clean run screenshot

all: $(BIN)

$(VERSION_HEADER): VERSION scripts/gen-version.sh
	@mkdir -p build/generated
	./scripts/gen-version.sh $(VERSION_HEADER)

$(OBJ): $(VERSION_HEADER)

$(BIN): $(OBJ)
	$(CXX) $(OBJ) $(LDFLAGS) -o $@

build/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

run: $(BIN)
	./$(BIN)

screenshot: $(BIN)
	./$(BIN) --screenshot /tmp/manganana.bmp
	@echo "wrote /tmp/manganana.bmp"

package: $(BIN)
	rm -rf dist/manganana
	mkdir -p dist/manganana/assets
	cp $(BIN) dist/manganana/
	cp packaging/bananaos/run.sh packaging/bananaos/README.md dist/manganana/
	cp -R assets/. dist/manganana/assets/
	tar -C dist -czf dist/manganana-dev.tar.gz manganana
	@echo "dev package: dist/manganana-dev.tar.gz (host build, not target-verified)"

clean:
	rm -rf build $(BIN)

-include $(DEPS)

.PHONY: gpu-check smoke
gpu-check: $(BIN)
	./$(BIN) --gpu-check
smoke: $(BIN)
	./tests/smoke.sh

copy-smoke: $(BIN)
	./$(BIN) --copy-smoke
