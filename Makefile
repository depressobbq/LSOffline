CXX := x86_64-w64-mingw32-g++
CXXFLAGS := -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -DWIN32_LEAN_AND_MEAN -DNOMINMAX
LDFLAGS := -shared -s -static -static-libgcc -static-libstdc++ -Wl,--subsystem,windows

HOST_CXX := g++
HOST_CXXFLAGS := -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter

TARGET := build/LSO.asi
BACKEND := build/lso_backend
BACKEND_WIN := build/lso_backend.exe
SRCS := src/dllmain.cpp src/lso_main.cpp
HDRS := $(wildcard src/*.hpp)

all: $(TARGET) $(BACKEND) $(BACKEND_WIN)

$(TARGET): $(SRCS) $(HDRS)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRCS) -o $(TARGET) $(LDFLAGS) -luser32 -lkernel32 -lshell32 -lws2_32
	@ls -lh $(TARGET)

$(BACKEND): backend/lso_backend.cpp backend/admin_ui.hpp
	@mkdir -p build
	$(HOST_CXX) $(HOST_CXXFLAGS) backend/lso_backend.cpp -o $(BACKEND) -lpthread
	@ls -lh $(BACKEND)

$(BACKEND_WIN): backend/lso_backend.cpp backend/admin_ui.hpp
	@mkdir -p build
	$(CXX) -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -DWIN32_LEAN_AND_MEAN -DNOMINMAX backend/lso_backend.cpp -o $(BACKEND_WIN) -static -static-libgcc -static-libstdc++ -lws2_32 -lshell32
	@ls -lh $(BACKEND_WIN)

clean:
	rm -rf build

.PHONY: all clean
