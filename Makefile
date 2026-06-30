CC = gcc
CFLAGS = -ggdb -Og -Wall -Wextra -static

SRC_DIR = src
BUILD_DIR = build
LOGS_DIR = logs
THIRD_PARTY_DIR = $(SRC_DIR)/thirdparty

all: $(BUILD_DIR)/linterp $(BUILD_DIR)/nf $(BUILD_DIR)/uni

$(BUILD_DIR)/linterp: $(SRC_DIR)/main.c $(SRC_DIR)/lambda.c $(SRC_DIR)/lambda.h
	@mkdir -p $(BUILD_DIR) $(LOGS_DIR)
	$(CC) $(CFLAGS) $(SRC_DIR)/main.c $(SRC_DIR)/lambda.c -o $(BUILD_DIR)/linterp > $(LOGS_DIR)/build.log 2>&1

$(BUILD_DIR)/nf: $(THIRD_PARTY_DIR)/nf.c
	@mkdir -p $(BUILD_DIR) $(LOGS_DIR)
	$(CC) $(CFLAGS) $(THIRD_PARTY_DIR)/nf.c -o $(BUILD_DIR)/nf >> $(LOGS_DIR)/build.log 2>&1

$(BUILD_DIR)/uni: $(THIRD_PARTY_DIR)/uni.c
	@mkdir -p $(BUILD_DIR) $(LOGS_DIR)
	$(CC) $(CFLAGS) $(THIRD_PARTY_DIR)/uni.c -o $(BUILD_DIR)/uni >> $(LOGS_DIR)/build.log 2>&1

run: $(BUILD_DIR)/linterp
	@printf "\ec"
	@./$(BUILD_DIR)/linterp $(ARGS)

clean:
	rm -rf $(BUILD_DIR)/*.exe $(BUILD_DIR)/linterp $(BUILD_DIR)/nf $(BUILD_DIR)/uni $(LOGS_DIR)/*.log

.PHONY: all clean run
