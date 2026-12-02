CC = gcc
WARNFLAGS = -Wall -Wextra -std=c11
INCLUDES = -Iinclude
DEPFLAGS = -MMD -MP

CFLAGS = $(WARNFLAGS) -O2 -DNDEBUG $(DEPFLAGS)

SRC_DIR = src
BUILD_DIR = build

SOURCES = $(wildcard $(SRC_DIR)/*.c)
OBJECTS = $(SOURCES:$(SRC_DIR)/%.c=$(BUILD_DIR)/%.o)

TARGET = clox

all: $(BUILD_DIR) $(TARGET)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(TARGET): $(OBJECTS)
	$(CC) $(OBJECTS) -o $(TARGET)
	@echo "Build complete! Run with ./$(TARGET)"

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

debug: CFLAGS = $(WARNFLAGS) -O0 -g $(DEPFLAGS)
debug: clean all

clean:
	rm -rf $(BUILD_DIR) $(TARGET)
	@echo "Clean complete!"

rebuild: clean all

-include $(OBJECTS:.o=.d)

.PHONY: all clean rebuild debug