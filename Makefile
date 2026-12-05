CXX ?= g++
CXXFLAGS := -std=c++20 -O2 -Wall -Wextra -Werror -pedantic -pthread
SANFLAGS := -std=c++20 -O1 -g -Wall -Wextra -Werror -pedantic -pthread -fsanitize=address,undefined -fno-omit-frame-pointer

BUILD_DIR := build-linux
SAN_DIR := build-linux/san

CORE_SRCS := \
	src/AURA.Core/Configuration/SettingsModels.cpp \
	src/AURA.Core/Themes/ThemeEngine.cpp \
	src/AURA.Core/Display/DisplayModels.cpp \
	src/AURA.Core/Display/DisplayModeManager.cpp \
	src/AURA.Core/Animation/SpringPhysicsSolver.cpp \
	src/AURA.Core/Orchestrator/ActivityOrchestrator.cpp \
	src/AURA.Core/Timer/SteadyTimerService.cpp \
	src/AURA.Core/Providers/BuiltInProviders.cpp \
	src/AURA.Core/Diagnostics/DiagnosticsCollector.cpp \
	src/AURA.Persistence/Json/JsonValue.cpp \
	src/AURA.Persistence/Settings/SettingsStore.cpp \
	src/AURA.Persistence/Themes/ThemeJsonSerializer.cpp

CORE_OBJS := $(patsubst %.cpp,$(BUILD_DIR)/%.o,$(CORE_SRCS))
SAN_OBJS  := $(patsubst %.cpp,$(SAN_DIR)/%.o,$(CORE_SRCS))

.PHONY: all test sanitize clean

all: $(BUILD_DIR)/core_tests $(BUILD_DIR)/integration_tests $(BUILD_DIR)/ui_tests

$(BUILD_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(SAN_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(SANFLAGS) -c $< -o $@

$(BUILD_DIR)/core_tests: $(CORE_OBJS) tests/Core.Tests/CoreTestsMain.cpp tests/TestHarness.h
	$(CXX) $(CXXFLAGS) $(CORE_OBJS) tests/Core.Tests/CoreTestsMain.cpp -o $@

$(BUILD_DIR)/integration_tests: $(CORE_OBJS) tests/Integration.Tests/IntegrationTestsMain.cpp tests/TestHarness.h
	$(CXX) $(CXXFLAGS) $(CORE_OBJS) tests/Integration.Tests/IntegrationTestsMain.cpp -o $@

$(BUILD_DIR)/ui_tests: $(CORE_OBJS) tests/UI.Tests/UiTestsMain.cpp tests/TestHarness.h
	$(CXX) $(CXXFLAGS) $(CORE_OBJS) tests/UI.Tests/UiTestsMain.cpp -o $@

$(SAN_DIR)/core_tests: $(SAN_OBJS) tests/Core.Tests/CoreTestsMain.cpp tests/TestHarness.h
	$(CXX) $(SANFLAGS) $(SAN_OBJS) tests/Core.Tests/CoreTestsMain.cpp -o $@

$(SAN_DIR)/integration_tests: $(SAN_OBJS) tests/Integration.Tests/IntegrationTestsMain.cpp tests/TestHarness.h
	$(CXX) $(SANFLAGS) $(SAN_OBJS) tests/Integration.Tests/IntegrationTestsMain.cpp -o $@

$(SAN_DIR)/ui_tests: $(SAN_OBJS) tests/UI.Tests/UiTestsMain.cpp tests/TestHarness.h
	$(CXX) $(SANFLAGS) $(SAN_OBJS) tests/UI.Tests/UiTestsMain.cpp -o $@

test: all
	./$(BUILD_DIR)/core_tests
	./$(BUILD_DIR)/integration_tests
	./$(BUILD_DIR)/ui_tests

sanitize: $(SAN_DIR)/core_tests $(SAN_DIR)/integration_tests $(SAN_DIR)/ui_tests
	./$(SAN_DIR)/core_tests
	./$(SAN_DIR)/integration_tests
	./$(SAN_DIR)/ui_tests

clean:
	rm -rf $(BUILD_DIR)
