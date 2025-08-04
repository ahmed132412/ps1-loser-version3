CXX = g++
CXXFLAGS = -Iheaders
LDLIBS = -lmingw32 -lSDL2main -lSDL2
LDFLAGS = -Wl,-subsystem,console

all:
	$(CXX) $(CXXFLAGS) cpu.cpp memory.cpp dma.cpp dma_channels.cpp gpu.cpp -o test.exe $(LDLIBS) $(LDFLAGS)

clean:
	del /q *.o *.exe
