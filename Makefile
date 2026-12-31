CXX ?= c++
QT := Qt6Widgets Qt6Network Qt6Svg Qt6Concurrent
CXXFLAGS ?= -O2
CXXFLAGS += -std=c++20 -fPIC -Wall -Wextra -fvisibility=hidden
TARGET := build/bloodfile
VIEW := build/libbloodfile-qt.so
MD := build/plugins/inspectors/markdown
PREFIX ?= $(HOME)/.local

all: $(TARGET) $(VIEW) bundled
build:
	mkdir -p build

$(TARGET): $(wildcard *.blood) native/linux.c | build
	blood build --release -o $@

$(VIEW): $(wildcard native/*.hpp native/*.cpp) | build
	$(CXX) $(CXXFLAGS) -shared native/desktop.cpp -o $@ $$(pkg-config --cflags --libs $(QT)) -Wl,-z,defs

check: all build/test-inspector
	QT_QPA_PLATFORM=offscreen build/test-inspector
	blood check
	blood lint
	blood test
	cd plugins/markdown && blood check && blood lint && blood test
	python3 tests/integration.py
	bash tests/ui.sh

install: all
	install -Dm755 $(TARGET) "$(DESTDIR)$(PREFIX)/lib/bloodfile/bloodfile"
	install -Dm755 $(VIEW) "$(DESTDIR)$(PREFIX)/lib/bloodfile/libbloodfile-qt.so"
	install -Dm755 "plugins/Storage breakdown" "$(DESTDIR)$(PREFIX)/lib/bloodfile/plugins/Storage breakdown"
	install -Dm755 $(MD) "$(DESTDIR)$(PREFIX)/lib/bloodfile/plugins/inspectors/markdown"
	install -Dm644 $(MD).json "$(DESTDIR)$(PREFIX)/lib/bloodfile/plugins/inspectors/markdown.json"
	install -d "$(DESTDIR)$(PREFIX)/bin"
	ln -sfn ../lib/bloodfile/bloodfile "$(DESTDIR)$(PREFIX)/bin/bloodfile"
	install -Dm644 bloodfile.svg "$(DESTDIR)$(PREFIX)/share/icons/hicolor/scalable/apps/bloodfile.svg"
	sed 's|^Exec=.*|Exec=$(if $(word 2,$(PREFIX)),"$(PREFIX)/bin/bloodfile",$(PREFIX)/bin/bloodfile) %f|' bloodfile.desktop > build/bloodfile.desktop
	install -Dm644 build/bloodfile.desktop "$(DESTDIR)$(PREFIX)/share/applications/bloodfile.desktop"
.PHONY: all check install

.PHONY: bundled
bundled: $(MD) $(MD).json | build
	install -Dm755 "plugins/Storage breakdown" "build/plugins/Storage breakdown"

$(MD): $(wildcard plugins/markdown/*.blood) plugins/markdown/package.lock
	mkdir -p $(@D)
	cd plugins/markdown && blood build --release -o ../../$@

$(MD).json: plugins/markdown/markdown.json
	install -Dm644 $< $@

build/test-inspector: tests/inspector.cpp native/inspector.hpp | build
	$(CXX) $(CXXFLAGS) $< -o $@ $$(pkg-config --cflags --libs Qt6Widgets)
