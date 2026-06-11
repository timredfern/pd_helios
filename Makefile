# Makefile to build class 'helios' for Pure Data.

lib.name = helios

helios.class.sources = src/sdk/HeliosDac.cpp src/pd_helios.cpp src/helios.cpp

uname := $(shell uname)

ifeq ($(findstring $(uname), Linux GNU GNU/kFreeBSD), $(uname))
  system = Linux
endif

ifeq ($(uname), Darwin)
  system = Darwin
endif

ifeq ($(filter MINGW% MSYS%, $(uname)), $(uname))
  system = Windows
endif

# IDN network protocol sources
helios.class.sources += src/sdk/idn/idn.cpp src/sdk/idn/idnServerList.cpp
ifeq ($(system), Windows)
  helios.class.sources += src/sdk/idn/plt-windows.cpp
else
  helios.class.sources += src/sdk/idn/plt-posix.cpp
endif

# libusb — bundled binaries
ifeq ($(system), Darwin)
	ldlibs = libusb-1.0.0.dylib
else
	ldlibs = -lusb-1.0
endif

ldflags = -Wl,-rpath,@loader_path/

# pd-lib-builder 0.5.1 defaults to i386+x86_64 on Darwin; i386 is dead
ifeq ($(system), Darwin)
  override arch = x86_64 arm64
endif

include src/pd-lib-builder/Makefile.pdlibbuilder
