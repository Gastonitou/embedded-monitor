CXX      := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -O2
LDFLAGS  := -pthread

TARGET   := embedded-monitor
SRCS     := main.cpp sensor.cpp monitor.cpp logger.cpp database.cpp
OBJS     := $(SRCS:.cpp=.o)
LIBS     := -lsqlite3

.PHONY: all clean run

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS) $(LIBS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c -o $@ $<

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(OBJS) $(TARGET) sensor_data.csv sensor_data.db sensor_data.db-wal sensor_data.db-shm
