CXX = g++
ARDUINO_JSON_INC ?= $(HOME)/Documents/Arduino/libraries/ArduinoJson/src
CXXFLAGS = -std=c++17 -Wall -MMD -MP -DSIMULATOR -I.. -Iplatform_simulator -I$(ARDUINO_JSON_INC)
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
                platform_simulator/sim_log.cpp \
                platform_simulator/sim_firmware_updater.cpp

# Services sources (from parent src/services directory)
SERVICES_SRCS = ../src/services/config_service.cpp \
                ../src/services/auth_service.cpp \
                ../src/services/calendar_service.cpp \
                ../src/services/web_server.cpp

# App sources (from parent src/app directory)
APP_SRCS = ../src/app/app.cpp \
           ../src/app/bindicator.cpp \
           ../src/app/renderer.cpp

# Simulator entry point
SIM_SRCS = main.cpp

ALL_SRCS = $(SIM_SRCS) $(PLATFORM_SRCS) $(SERVICES_SRCS) $(APP_SRCS)

PLATFORM_OBJS = $(PLATFORM_SRCS:.cpp=.o)
SIM_OBJS = $(SIM_SRCS:.cpp=.o)
SERVICES_OBJS = $(notdir $(SERVICES_SRCS:.cpp=.o))
APP_OBJS = $(notdir $(APP_SRCS:.cpp=.o))

ALL_OBJS = $(SIM_OBJS) $(PLATFORM_OBJS) $(SERVICES_OBJS) $(APP_OBJS)

.PHONY: all clean run

all: $(TARGET)

$(TARGET): $(ALL_OBJS)
	$(CXX) $(ALL_OBJS) -o $(TARGET) $(LDFLAGS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

config_service.o: ../src/services/config_service.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

auth_service.o: ../src/services/auth_service.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

calendar_service.o: ../src/services/calendar_service.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

web_server.o: ../src/services/web_server.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

app.o: ../src/app/app.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

bindicator.o: ../src/app/bindicator.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

renderer.o: ../src/app/renderer.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(ALL_OBJS) $(ALL_OBJS:.o=.d) $(TARGET)

-include $(ALL_OBJS:.o=.d)

run: $(TARGET)
	./$(TARGET)
