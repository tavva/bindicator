CXX = g++
CXXFLAGS = -std=c++17 -Wall -DSIMULATOR -I.. -Iplatform_simulator
LDFLAGS = -pthread -lcurl -lncurses

TARGET = simulator

# Simulator platform sources
PLATFORM_SRCS = platform_simulator/sim_display.cpp \
                platform_simulator/sim_network.cpp \
                platform_simulator/sim_http_server.cpp \
                platform_simulator/sim_storage.cpp \
                platform_simulator/sim_input.cpp \
                platform_simulator/sim_clock.cpp \
                platform_simulator/sim_task_runner.cpp \
                platform_simulator/sim_log.cpp

# Services sources (from parent directory)
SERVICES_SRCS = ../services/config_service.cpp \
                ../services/auth_service.cpp \
                ../services/calendar_service.cpp \
                ../services/web_server.cpp

# App sources (from parent directory)
APP_SRCS = ../app/app.cpp \
           ../app/bindicator.cpp \
           ../app/renderer.cpp

# Simulator entry point
SIM_SRCS = main.cpp

ALL_SRCS = $(SIM_SRCS) $(PLATFORM_SRCS) $(SERVICES_SRCS) $(APP_SRCS)

# Build objects in place (platform_simulator/ and local), services/app in CWD
PLATFORM_OBJS = $(PLATFORM_SRCS:.cpp=.o)
SIM_OBJS = $(SIM_SRCS:.cpp=.o)
SERVICES_OBJS = $(notdir $(SERVICES_SRCS:.cpp=.o))
APP_OBJS = $(notdir $(APP_SRCS:.cpp=.o))

ALL_OBJS = $(SIM_OBJS) $(PLATFORM_OBJS) $(SERVICES_OBJS) $(APP_OBJS)

.PHONY: all clean run

all: $(TARGET)

$(TARGET): $(ALL_OBJS)
	$(CXX) $(ALL_OBJS) -o $(TARGET) $(LDFLAGS)

# Local and platform_simulator objects
%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Service objects (compile from parent services/ directory)
config_service.o: ../services/config_service.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

auth_service.o: ../services/auth_service.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

calendar_service.o: ../services/calendar_service.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

web_server.o: ../services/web_server.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

# App objects (compile from parent app/ directory)
app.o: ../app/app.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

bindicator.o: ../app/bindicator.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

renderer.o: ../app/renderer.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(ALL_OBJS) $(TARGET)

run: $(TARGET)
	./$(TARGET)
