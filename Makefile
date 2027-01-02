CXX ?= c++
RCC ?= $(shell pkg-config --variable=libexecdir Qt6Core)/rcc
QT := Qt6Widgets Qt6OpenGLWidgets Qt6Svg Qt6Concurrent Qt6DBus
CXXFLAGS ?= -O2
CXXFLAGS += -std=c++20 -fPIC -Wall -Wextra -fvisibility=hidden
TARGET := build/bloodfile
VIEW := build/libbloodfile-qt.so
MD := build/plugins/inspectors/markdown
TOOLS := archive-inspector.py duplicate-finder git-companion.py image-tools.py cloud-drives.py
PREFIX ?= $(HOME)/.local

all: build/portiko $(VIEW) bundled
build:
	mkdir -p build

$(TARGET): $(wildcard *.blood) native/linux.c Makefile | build
	blood build --release --opt s --lto full -o $@

build/portiko: $(TARGET)
	ln -fT $< $@

build/brand.cpp: native/brand.qrc $(wildcard assets/portiko/*.svg) | build
	$(RCC) --name portiko -o $@ $<

$(VIEW): $(wildcard native/*.hpp native/*.cpp) build/brand.cpp | build
	$(CXX) $(CXXFLAGS) -shared native/desktop.cpp build/brand.cpp -o $@ $$(pkg-config --cflags mpv) $$(pkg-config --cflags --libs $(QT)) -Wl,-z,defs

build/render-benchmark: tests/render_benchmark.cpp build/brand.cpp $(wildcard native/*.hpp native/*.cpp) | build
	$(CXX) $(CXXFLAGS) $< build/brand.cpp -o $@ $$(pkg-config --cflags mpv) $$(pkg-config --cflags --libs $(QT))

check: all build/test-inspector build/test-preferences build/test-extension-manifest build/test-trash
	build/test-trash
	build/test-extension-manifest
	QT_QPA_PLATFORM=offscreen build/test-inspector
	QT_QPA_PLATFORM=offscreen timeout 30 build/test-preferences
	QT_QPA_PLATFORM=offscreen timeout 30 build/test-preferences --test-media
	QT_QPA_PLATFORM=offscreen timeout 20 dbus-run-session -- sh -c 'export DBUS_SYSTEM_BUS_ADDRESS="$$DBUS_SESSION_BUS_ADDRESS"; exec build/test-preferences --test-storage'
	blood check
	blood lint
	blood test
	cd plugins/markdown && blood check && blood lint && blood test
	python3 scripts/benchmark_report.py --check docs/benchmarks
	python3 scripts/benchmark_report.py --check docs/benchmarks/dolphin-0.1.0
	python3 scripts/benchmark_report.py --check --min-reduction 10 docs/benchmarks/comparison
	python3 scripts/benchmark_kde_report.py --check docs/benchmarks/kde
	python3 scripts/benchmark_kde_report.py --check docs/benchmarks/kde/followup
	python3 scripts/benchmark_kde_report.py --check docs/benchmarks/kde/compact
	python3 scripts/benchmark_kde_report.py --check docs/benchmarks/kde/paint
	python3 scripts/benchmark_kde_report.py --check docs/benchmarks/kde/panels
	python3 scripts/benchmark_kde_report.py --check docs/benchmarks/kde/scroll
	python3 scripts/benchmark_kde_report.py --check docs/benchmarks/kde/names
	python3 scripts/benchmark_kde_report.py --check docs/benchmarks/kde/stream
	python3 scripts/benchmark_workflow_report.py --check --guard docs/benchmarks/workflows/runs.json
	python3 tests/benchmark_targets.py
	python3 tests/integration.py
	python3 tests/context.py
	python3 tests/duplicates.py
	python3 tests/image_tools.py
	python3 tests/cloud_drives.py
	python3 tests/git_companion.py
	python3 tests/archive_inspector.py
	bash tests/ui.sh

install: all
	DESTDIR="$(DESTDIR)" bash scripts/install-files.sh "$(PREFIX)"

bundle:
	bash scripts/package.sh

packages:
	bash packaging/build.sh
.PHONY: all check install bundle packages

.PHONY: bundled
bundled: $(MD) $(MD).json | build
	install -Dm755 "plugins/Storage breakdown" "build/plugins/Storage breakdown"
	install -Dm644 "plugins/Storage breakdown.json" "build/plugins/Storage breakdown.json"
	install -m755 $(addprefix plugins/bundled/,$(TOOLS)) build/plugins/
	install -m644 $(addprefix plugins/bundled/,$(addsuffix .json,$(TOOLS))) build/plugins/

$(MD): $(wildcard plugins/markdown/*.blood) plugins/markdown/package.lock
	mkdir -p $(@D)
	cd plugins/markdown && blood build --release -o ../../$@

$(MD).json: plugins/markdown/markdown.json
	install -Dm644 $< $@

build/test-inspector: tests/inspector.cpp native/inspector.hpp native/acceleration.hpp native/extensions.hpp native/source.hpp | build
	$(CXX) $(CXXFLAGS) $< -o $@ $$(pkg-config --cflags --libs Qt6Widgets Qt6OpenGLWidgets)

build/test-extension-manifest: tests/extension_manifest.cpp native/extensions.hpp | build
	$(CXX) $(CXXFLAGS) $< -o $@ $$(pkg-config --cflags --libs Qt6Widgets)

build/test-trash: tests/trash.cpp native/trash_store.hpp | build
	$(CXX) $(CXXFLAGS) $< -o $@ $$(pkg-config --cflags --libs Qt6Core)

build/test-preferences: tests/preferences.cpp tests/browse_checks.hpp tests/storage_checks.hpp tests/network_checks.hpp tests/sidebar_checks.hpp tests/design_checks.hpp tests/extension_checks.hpp tests/bundled_checks.hpp tests/rename_checks.hpp tests/media_checks.hpp tests/recent_store_checks.hpp tests/recent_checks.hpp build/brand.cpp $(wildcard native/*.hpp native/*.cpp) | build
	$(CXX) $(CXXFLAGS) -O0 $< build/brand.cpp -o $@ $$(pkg-config --cflags mpv) $$(pkg-config --cflags --libs $(QT) Qt6Test)
