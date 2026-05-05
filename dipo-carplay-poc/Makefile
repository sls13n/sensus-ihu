TOOLCHAIN_BIN ?= /opt/cegcc-arm/bin
CROSS ?= arm-mingw32ce

ifneq ("$(wildcard $(TOOLCHAIN_BIN)/$(CROSS)-gcc)","")
CC := $(TOOLCHAIN_BIN)/$(CROSS)-gcc
STRIP := $(TOOLCHAIN_BIN)/$(CROSS)-strip
else
CC := $(CROSS)-gcc
STRIP := $(CROSS)-strip
endif

TARGET := dipo-carplay-poc.exe
SRC := src/main.c
OBJ := build/main.o

CPPFLAGS += -D_WIN32_WCE=0x0700 -DWIN32 -DUNICODE -D_UNICODE
CFLAGS += -Os -Wall -Wextra -Wno-cast-function-type -ffunction-sections -fdata-sections
LDFLAGS += -Wl,--major-subsystem-version,7 -Wl,--minor-subsystem-version,0 -Wl,--gc-sections

.PHONY: all clean strip

all: $(TARGET)

build:
	mkdir -p $@

$(OBJ): $(SRC) | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(TARGET): $(OBJ)
	$(CC) $(LDFLAGS) $^ -o $@

strip: $(TARGET)
	$(STRIP) $(TARGET)

clean:
	rm -rf build $(TARGET)
