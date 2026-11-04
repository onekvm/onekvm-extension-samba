CXX ?= c++
CXXFLAGS ?= -O2 -pipe
CPPFLAGS ?=
LDFLAGS ?=
LDLIBS ?= -ljson-c

VERSION ?= 0.1.0
ARCH ?= all
PREFIX ?= /usr
LIBEXECDIR ?= $(PREFIX)/libexec
EXTENSION_ROOT ?= $(PREFIX)/lib/onekvm/extensions/samba/$(VERSION)

.PHONY: all clean install install-runtime install-extension

all: onekvm-extension-samba onekvm-samba-manager

onekvm-extension-samba: src/cli.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 -Wall -Wextra -Wpedantic $< $(LDFLAGS) $(LDLIBS) -o $@

onekvm-samba-manager: src/manager.cpp src/change_watch.hpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 -Wall -Wextra -Wpedantic $< $(LDFLAGS) $(LDLIBS) -o $@

install-runtime: onekvm-samba-manager
	install -d $(DESTDIR)$(LIBEXECDIR) $(DESTDIR)$(PREFIX)/lib/systemd/system $(DESTDIR)$(PREFIX)/lib/tmpfiles.d
	install -m 0755 onekvm-samba-manager $(DESTDIR)$(LIBEXECDIR)/onekvm-samba-manager
	install -m 0644 packaging/onekvm-samba-manager.service $(DESTDIR)$(PREFIX)/lib/systemd/system/
	install -m 0644 packaging/onekvm-samba-smbd.service $(DESTDIR)$(PREFIX)/lib/systemd/system/
	install -m 0644 packaging/onekvm-samba.conf $(DESTDIR)$(PREFIX)/lib/tmpfiles.d/

install-extension: onekvm-extension-samba
	install -d $(DESTDIR)$(EXTENSION_ROOT)/bin $(DESTDIR)$(EXTENSION_ROOT)/web
	install -m 0755 onekvm-extension-samba $(DESTDIR)$(EXTENSION_ROOT)/bin/
	install -m 0644 web/page.js $(DESTDIR)$(EXTENSION_ROOT)/web/
	sed -e 's/@VERSION@/$(VERSION)/g' -e 's/@ARCH@/$(ARCH)/g' manifest.json.in > $(DESTDIR)$(EXTENSION_ROOT)/manifest.json

install: install-runtime install-extension

clean:
	rm -f onekvm-extension-samba onekvm-samba-manager
