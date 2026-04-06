CXX = g++
CXXFLAGS = -std=c++17 -Wall -I. -I./mocks -I./mocks/freertos -I.. -DTESTING $(shell pkg-config --cflags gtest)
GTEST_FLAGS = $(shell pkg-config --libs gtest gtest_main) -pthread

# Rewrite tests — add source files here as they are created
REWRITE_TEST_SRCS = unit/types_compile_test.cpp \
                    unit/config_service_test.cpp \
                    unit/auth_service_test.cpp \
                    unit/calendar_service_test.cpp \
                    unit/bindicator_new_test.cpp \
                    unit/renderer_test.cpp \
                    unit/web_server_test.cpp \
                    unit/mailbox_test.cpp \
                    unit/app_test.cpp
REWRITE_IMPL_SRCS = ../services/config_service.cpp \
                    ../services/auth_service.cpp \
                    ../services/calendar_service.cpp \
                    ../services/web_server.cpp \
                    ../app/bindicator.cpp \
                    ../app/renderer.cpp \
                    ../app/app.cpp

REWRITE_OBJS = $(REWRITE_TEST_SRCS:.cpp=.o) $(REWRITE_IMPL_SRCS:.cpp=.o)
REWRITE_BIN = unit/rewrite_test_runner

# Legacy tests (kept until rewrite is complete)
LEGACY_TEST_SRCS = unit/utils_test.cpp \
            unit/bindicator_test.cpp \
            unit/time_manager_test.cpp \
            unit/config_manager_test.cpp \
            mocks/freertos_mock.cpp \
            mocks/Arduino.cpp \
            mocks/time_mock.cpp \
            ../utils.cpp \
            ../bindicator.cpp \
            ../time_manager.cpp \
            ../config_manager.cpp

LEGACY_OBJS = $(LEGACY_TEST_SRCS:.cpp=.o)
LEGACY_BIN = unit/test_runner

.PHONY: all clean test test-legacy test-rewrite

all: test

test: test-rewrite test-legacy

test-rewrite: $(REWRITE_BIN)
	./$(REWRITE_BIN)

test-legacy: $(LEGACY_BIN)
	./$(LEGACY_BIN)

$(REWRITE_BIN): $(REWRITE_OBJS)
	$(CXX) $(REWRITE_OBJS) -o $@ $(GTEST_FLAGS)

$(LEGACY_BIN): $(LEGACY_OBJS)
	$(CXX) $(LEGACY_OBJS) -o $@ $(GTEST_FLAGS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(REWRITE_OBJS) $(LEGACY_OBJS) $(REWRITE_BIN) $(LEGACY_BIN)
