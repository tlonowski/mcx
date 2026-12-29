# mcx-amiga Makefile (m68k-amigaos-g++ / libnix)
PREFIX ?= $(HOME)/opt/amiga
CXX := $(PREFIX)/bin/m68k-amigaos-g++
STRIP := $(PREFIX)/bin/m68k-amigaos-strip
XDFTOOL := $(CURDIR)/.venv/bin/xdftool

CXXFLAGS := -Os -m68000 -noixemul -fno-exceptions -fno-rtti -std=c++17 \
            -Wall -Wextra -Wno-unused-parameter -fomit-frame-pointer \
            -Isrc

LDFLAGS := -noixemul -lamiga

SRCS := src/main.cpp src/AmigaFS.cpp src/AmigaFTP.cpp src/Tools.cpp src/AmigaUI.cpp
OBJS := $(patsubst src/%.cpp,build/%.o,$(SRCS))

TARGET := build/mcx
ADF := build/mcx_amiga.adf

.PHONY: all clean adf

all: $(TARGET)

build:
	@mkdir -p build

build/%.o: src/%.cpp src/*.hpp | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) $(OBJS) -o $@ $(LDFLAGS)
	$(STRIP) --strip-all $@
	@ls -lh $@

adf: $(TARGET)
	@rm -f $(ADF)
	python3 disk/make_icons.py build/mcx.info build/README.txt.info build/mcx_wb.info
	$(XDFTOOL) $(ADF) format "MCX_Amiga" ffs
	$(XDFTOOL) $(ADF) boot install
	$(XDFTOOL) $(ADF) makedir C
	$(XDFTOOL) $(ADF) makedir S
	$(XDFTOOL) $(ADF) write $(TARGET) C/mcx
	$(XDFTOOL) $(ADF) write $(TARGET) mcx
	$(XDFTOOL) $(ADF) write build/mcx.info mcx.info
	$(XDFTOOL) $(ADF) write build/mcx_wb.info mcx_wb.info
	$(XDFTOOL) $(ADF) write disk/Startup-Sequence S/Startup-Sequence
	$(XDFTOOL) $(ADF) write disk/README.txt README.txt
	$(XDFTOOL) $(ADF) write build/README.txt.info README.txt.info
	$(XDFTOOL) $(ADF) protect C/mcx +rwed
	$(XDFTOOL) $(ADF) protect mcx +rwed
	$(XDFTOOL) $(ADF) protect S/Startup-Sequence +rs
	$(XDFTOOL) $(ADF) list
	@ls -lh $(ADF)
	@mkdir -p /Users/tomasz/AmigaEmu/Floppies/Tools
	@cp -f $(ADF) /Users/tomasz/AmigaEmu/Floppies/Tools/
	@echo "Copied to /Users/tomasz/AmigaEmu/Floppies/Tools/mcx_amiga.adf"

clean:
	rm -rf build
