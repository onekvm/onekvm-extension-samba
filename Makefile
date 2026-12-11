CXX ?= c++
CXXFLAGS ?= -O2 -pipe
CPPFLAGS ?=
LDFLAGS ?=
LDLIBS ?= -ljson-c

VERSION ?= 0.1.0
ARCH ?= all
PREFIX ?= /usr
RUNTIME_ROOT ?= /data/onekvm/privileged-runtimes/onekvm-samba-runtime
EXTENSION_ROOT ?= $(PREFIX)/lib/onekvm/extensions/samba/$(VERSION)

TEST_BUILD_DIR ?= build/tests

.PHONY: all clean install install-runtime install-extension test

all: onekvm-extension-samba onekvm-samba-manager

onekvm-extension-samba: src/cli.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 -Wall -Wextra -Wpedantic $< $(LDFLAGS) $(LDLIBS) -o $@

onekvm-samba-manager: src/manager.cpp src/change_watch.hpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 -Wall -Wextra -Wpedantic $< $(LDFLAGS) $(LDLIBS) -o $@

install-runtime: onekvm-samba-manager
	install -d $(addprefix $(DESTDIR)$(RUNTIME_ROOT)/,bin systemd tmpfiles.d sysusers.d)
	install -m 0755 onekvm-samba-manager $(DESTDIR)$(RUNTIME_ROOT)/bin/onekvm-samba-manager
	install -m 0644 packaging/onekvm-samba-manager.service $(DESTDIR)$(RUNTIME_ROOT)/systemd/
	install -m 0644 packaging/onekvm-samba-smbd.service $(DESTDIR)$(RUNTIME_ROOT)/systemd/
	install -m 0644 packaging/onekvm-samba.conf $(DESTDIR)$(RUNTIME_ROOT)/tmpfiles.d/
	install -m 0644 packaging/onekvm-samba.sysusers $(DESTDIR)$(RUNTIME_ROOT)/sysusers.d/onekvm-samba.conf

install-extension: onekvm-extension-samba
	install -d $(DESTDIR)$(EXTENSION_ROOT)/bin $(DESTDIR)$(EXTENSION_ROOT)/web
	install -m 0755 onekvm-extension-samba $(DESTDIR)$(EXTENSION_ROOT)/bin/
	install -m 0644 web/page.js $(DESTDIR)$(EXTENSION_ROOT)/web/
	sed -e 's/@VERSION@/$(VERSION)/g' -e 's/@ARCH@/$(ARCH)/g' manifest.json.in > $(DESTDIR)$(EXTENSION_ROOT)/manifest.json

install: install-runtime install-extension

test:
	mkdir -p '$(TEST_BUILD_DIR)'
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 -Wall -Wextra -Wpedantic tests/change_watch_test.cpp $(LDFLAGS) -o '$(TEST_BUILD_DIR)/change-watch'
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 -Wall -Wextra -Wpedantic tests/data_layout_test.cpp $(LDFLAGS) -Wl,--wrap=lstat,--wrap=getpwuid $(LDLIBS) -o '$(TEST_BUILD_DIR)/data-layout'
	'$(TEST_BUILD_DIR)/change-watch'
	'$(TEST_BUILD_DIR)/data-layout'

clean:
	rm -f onekvm-extension-samba onekvm-samba-manager
