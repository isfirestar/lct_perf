# Build OpenAI demo executables (library: make -f openai.mk in lct_make/).
# make
# make clean
# OPENAI_API_KEY=sk-... make run
# OPENAI_API_KEY=sk-... make run-stream
# OPENAI_API_KEY=sk-... make run-tool-weather
# OPENAI_API_KEY=sk-... make run-tool-read-file
# OPENAI_API_KEY=sk-... make run-tool-read-file-stream
#
# Runtime: liblct.so, liblctm.so, liblctd_openai.so from /usr/local/lib (or LD_LIBRARY_PATH).

ROOT := $(shell pwd)
TARGET := lctiperf

LCT_INCLUDE_DIR := /usr/local/include/lct

CC ?= gcc
SYS_LIB_DIR ?= /usr/local/lib

CFLAGS ?= -Wall -Wextra -g -I$(ROOT) -I$(LCT_INCLUDE_DIR)
LCT_LDFLAGS := -L$(SYS_LIB_DIR) -Wl,-rpath-link,$(SYS_LIB_DIR)
LIBS := -llct

BUILD_DIR := build/
BIN_DIR := $(BUILD_DIR)bin/
OBJ_DIR := $(BUILD_DIR)objs/

SRCS := args.c entry.c statistic.c tcp_client.c tcp_server.c udp_client.c udp_server.c unix_domain_client.c unix_domain_server.c

OBJS := $(patsubst %.c,$(OBJ_DIR)%.o,$(SRCS))

.PHONY: all clean

all: $(TARGET) 

$(TARGET): $(OBJS) | $(BIN_DIR)
	$(CC) $(LCT_LDFLAGS) -o $@ $(OBJS) $(LIBS)

$(BIN_DIR) $(OBJ_DIR):
	@mkdir -p $@

$(OBJ_DIR)%.o: %.c | $(OBJ_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

