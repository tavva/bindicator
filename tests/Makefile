CXX = g++
ARDUINO_JSON_INC ?= $(HOME)/Documents/Arduino/libraries/ArduinoJson/src
CXXFLAGS = -std=c++17 -Wall -I. -I.. -I$(ARDUINO_JSON_INC) -DTESTING $(shell pkg-config --cflags gtest)
GTEST_FLAGS = $(shell pkg-config --libs gtest gtest_main) -pthread

TEST_SRCS = unit/types_compile_test.cpp \
            unit/config_service_test.cpp \
            unit/auth_service_test.cpp \
            unit/calendar_service_test.cpp \
            unit/bindicator_new_test.cpp \
            unit/renderer_test.cpp \
            unit/web_server_test.cpp \
            unit/mailbox_test.cpp \
            unit/app_test.cpp
IMPL_SRCS = ../src/services/config_service.cpp \
            ../src/services/auth_service.cpp \
            ../src/services/calendar_service.cpp \
            ../src/services/web_server.cpp \
            ../src/app/bindicator.cpp \
            ../src/app/renderer.cpp \
            ../src/app/app.cpp

OBJS = $(TEST_SRCS:.cpp=.o) $(IMPL_SRCS:.cpp=.o)
BIN = unit/test_runner

.PHONY: all clean test

all: test

test: $(BIN)
	./$(BIN)

$(BIN): $(OBJS)
	$(CXX) $(OBJS) -o $@ $(GTEST_FLAGS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(BIN)
