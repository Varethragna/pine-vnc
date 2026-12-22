SHELL=/bin/bash
export SOURCE_DATE_EPOCH ?= 1797811200
# Pine VNC • GPL-2.0-or-later
T=vendor/tigervnc-1.16.2
D=$(T)/unix/w0vncserver
OUT=build
SYSROOT?=$(if $(wildcard dep/sysroot/usr/include),$(CURDIR)/dep/sysroot,)
INC=$(SYSROOT)/usr/include
MULTI=$(shell $(CC) -print-multiarch)
SCANNER=$(SYSROOT)/usr/bin/wayland-scanner
FLAGS=-fstack-protector-strong -D_FORTIFY_SOURCE=2 -fPIE -fvisibility=hidden -ffunction-sections -fdata-sections -O2 -g0 -DNDEBUG -fno-strict-aliasing
GTKINC=$(addprefix -I$(INC)/,gtk-3.0 glib-2.0 atk-1.0 pango-1.0 gdk-pixbuf-2.0 cairo harfbuzz freetype2 libpng16 gio-unix-2.0 pipewire-0.3 spa-0.2) -I$(SYSROOT)/usr/lib/$(MULTI)/glib-2.0/include
BASE=-I. -I$(T)/common -I$(T)/unix -I$(T)/unix/common -I$(T)/unix/tx -I$(OUT) -I$(INC) -I$(INC)/$(MULTI) -I$(INC)/pixman-1 -DHAVE_CONFIG_H -DHAVE_NETTLE -DHAVE_XTEST -DHAVE_XDAMAGE -DHAVE_XFIXES -DHAVE_XRANDR -DHAVE_SYS_SELECT_H
CPPFLAGS+=$(FLAGS) $(BASE)
CXXFLAGS+=-std=c++17 -pthread
LINK=-pthread -pie -Wl,-z,now,-z,relro,-z,noexecstack,--gc-sections,--as-needed
RFBLIB=-l:libjpeg.so.62 -l:libz.so.1 -l:libpixman-1.so.0 -l:libhogweed.so.6 -l:libnettle.so.8 -l:libgmp.so.10
GLIB=-l:libgio-2.0.so.0 -l:libgobject-2.0.so.0 -l:libglib-2.0.so.0
GTK=-l:libgtk-3.so.0 -l:libgdk-3.so.0 -l:libcairo.so.2 -l:libgdk_pixbuf-2.0.so.0 $(GLIB)
X11=-l:libX11.so.6 -l:libXext.so.6 -l:libXtst.so.6 -l:libXdamage.so.1 -l:libXfixes.so.3 -l:libXrandr.so.2
WAY=-l:libwayland-client.so.0 -l:libpipewire-0.3.so.0 -l:libuuid.so.1 -l:libxkbcommon.so.0 $(GLIB)
COMMON=$(shell find $(T)/common/{core,rdr,rfb,network} -maxdepth 1 \( -name '*.cxx' -o -name '*.c' \) | grep -vE 'WinPasswd|H264|TLS')
XFILES=$(wildcard $(T)/unix/x0vncserver/*.cxx $(T)/unix/x0vncserver/*.c) $(T)/unix/tx/TXWindow.cxx $(T)/unix/vncconfig/QueryConnectDialog.cxx $(T)/unix/common/randr.cxx
WFILES=$(filter-out %/w0vncserver-forget.cxx,$(shell find $(D) -name '*.cxx' -o -name '*.c'))
PROTO=$(notdir $(basename $(wildcard $(D)/wayland/protocols/*.xml)))
OBJECTS=$(addprefix $(OUT)/,$(addsuffix .o,$(1)))
.PHONY: all engines clean packages
all: $(OUT)/pine-viewer $(OUT)/pine-server engines
engines: $(OUT)/pine-x11 $(OUT)/pine-wayland
$(OUT)/pine-viewer: $(OUT)/viewer.cxx.o $(OUT)/core.a
	$(CXX) $(LINK) -o $@ $^ $(RFBLIB) $(GTK)
$(OUT)/pine-server: $(OUT)/server.cxx.o
	$(CXX) $(LINK) -o $@ $^ $(GTK) -l:libcrypto.so.3
$(OUT)/pine-x11: $(call OBJECTS,$(XFILES)) $(OUT)/core.a
	$(CXX) $(LINK) -o $@ $^ $(RFBLIB) -l:libpam.so.0 $(X11)
$(OUT)/pine-wayland: $(call OBJECTS,$(WFILES)) $(addsuffix .o,$(addprefix $(OUT)/,$(PROTO))) $(OUT)/core.a
	$(CXX) $(LINK) -o $@ $^ $(RFBLIB) -l:libpam.so.0 $(WAY)
$(OUT)/core.a: $(call OBJECTS,$(COMMON))
	ar rcs $@ $^
$(call OBJECTS,$(WFILES)): $(addprefix $(OUT)/,$(addsuffix .h,$(PROTO)))
$(call OBJECTS,$(WFILES)) $(OUT)/viewer.cxx.o $(OUT)/server.cxx.o: CPPFLAGS+=$(GTKINC)
$(OUT)/%.h: $(D)/wayland/protocols/%.xml
	@mkdir -p $(@D)
	$(SCANNER) client-header $< $@
$(OUT)/%.o: $(D)/wayland/protocols/%.xml
	@mkdir -p $(@D)
	$(SCANNER) private-code $< $(OUT)/$*.c
	$(CC) $(CPPFLAGS) -c $(OUT)/$*.c -o $@
$(OUT)/%.cxx.o: %.cxx config.h
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@
$(OUT)/%.c.o: %.c config.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -c $< -o $@
packages: all
	bash package.sh
clean:
	rm -rf build
-include $(shell find build -type f -name '*.d' 2>/dev/null)
