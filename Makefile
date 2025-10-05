# Secure Chat Client Makefile
# Based on openHiTLS and commercial cryptography

# Compiler and flags
CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2 -pthread
DEBUG_FLAGS = -g -DDEBUG -O0

# Directories
SRC_DIR = src
INC_DIR = include
BUILD_DIR = build
OUTPUT_DIR = output
CERTS_DIR = certs

# Source files
SOURCES = $(wildcard $(SRC_DIR)/*.cpp) main.cpp
OBJECTS = $(SOURCES:%.cpp=$(BUILD_DIR)/%.o)
TARGET = $(OUTPUT_DIR)/secure_chat_client

# Libraries
LIBS = -pthread -lssl -lcrypto

# openHiTLS paths (adjust according to your installation)
HITLS_INC = /usr/local/include/hitls
HITLS_LIB = /usr/local/lib

# Include paths
INCLUDES = -I$(INC_DIR) -I$(HITLS_INC)
LIBPATHS = -L$(HITLS_LIB)

# openHiTLS libraries
HITLS_LIBS = -lhitls_tls -lhitls_crypto -lhitls_bsl -lboundscheck

# Default target
all: directories $(TARGET)

# Create necessary directories
directories:
	@mkdir -p $(BUILD_DIR)/$(SRC_DIR)
	@mkdir -p $(OUTPUT_DIR)
	@mkdir -p $(CERTS_DIR)

# Build target
$(TARGET): $(OBJECTS)
	$(CXX) $(CXXFLAGS) $(OBJECTS) -o $@ $(LIBPATHS) $(LIBS) $(HITLS_LIBS)
	@echo "Build complete: $(TARGET)"

# Compile source files
$(BUILD_DIR)/%.o: %.cpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

# Debug build
debug: CXXFLAGS += $(DEBUG_FLAGS)
debug: all

# Release build
release: CXXFLAGS += -DNDEBUG -O3
release: all

# Clean build artifacts
clean:
	rm -rf $(BUILD_DIR)
	rm -f $(TARGET)
	@echo "Clean complete"

# Clean everything (including output)
distclean: clean
	rm -rf $(OUTPUT_DIR)
	rm -rf $(CERTS_DIR)
	@echo "Distclean complete"

# Install the program
install: all
	@echo "Installing secure chat client..."
	@cp $(TARGET) /usr/local/bin/ 2>/dev/null || echo "Please run 'sudo make install' to install system-wide"

# Generate test certificates
generate_certs:
	@echo "Generating test certificates..."
	@mkdir -p $(CERTS_DIR)
	@openssl genrsa -out $(CERTS_DIR)/ca.key 2048
	@openssl req -new -x509 -days 365 -key $(CERTS_DIR)/ca.key -out $(CERTS_DIR)/ca.crt -subj "/C=CN/ST=Beijing/L=Beijing/O=SecureChat/OU=CA/CN=SecureChat-CA"
	@openssl genrsa -out $(CERTS_DIR)/server.key 2048
	@openssl req -new -key $(CERTS_DIR)/server.key -out $(CERTS_DIR)/server.csr -subj "/C=CN/ST=Beijing/L=Beijing/O=SecureChat/OU=Server/CN=localhost"
	@openssl x509 -req -days 365 -in $(CERTS_DIR)/server.csr -CA $(CERTS_DIR)/ca.crt -CAkey $(CERTS_DIR)/ca.key -CAcreateserial -out $(CERTS_DIR)/server.crt
	@openssl genrsa -out $(CERTS_DIR)/client.key 2048
	@openssl req -new -key $(CERTS_DIR)/client.key -out $(CERTS_DIR)/client.csr -subj "/C=CN/ST=Beijing/L=Beijing/O=SecureChat/OU=Client/CN=client"
	@openssl x509 -req -days 365 -in $(CERTS_DIR)/client.csr -CA $(CERTS_DIR)/ca.crt -CAkey $(CERTS_DIR)/ca.key -CAcreateserial -out $(CERTS_DIR)/client.crt
	@rm -f $(CERTS_DIR)/*.csr
	@echo "Certificates generated in $(CERTS_DIR)/"

# Run the program
run: all
	@echo "Starting secure chat client..."
	@$(TARGET)

# Development helpers
format:
	@echo "Formatting code..."
	@find $(SRC_DIR) $(INC_DIR) -name "*.cpp" -o -name "*.h" | xargs clang-format -i
	@echo "Code formatted"

lint:
	@echo "Running static analysis..."
	@cppcheck --enable=all --suppress=missingIncludeSystem $(SRC_DIR) $(INC_DIR) 2>&1 | grep -v "Checking\|files checked"
	@echo "Static analysis complete"

# Test target
test: all
	@echo "Running tests..."
	@echo "Test suite not implemented yet"

# Show help
help:
	@echo "Secure Chat Client Build System"
	@echo ""
	@echo "Available targets:"
	@echo "  all         - Build the program (default)"
	@echo "  debug       - Build with debug symbols"
	@echo "  release     - Build optimized release version"
	@echo "  clean       - Remove build artifacts"
	@echo "  distclean   - Remove all generated files"
	@echo "  install     - Install the program system-wide"
	@echo "  generate_certs - Generate test certificates"
	@echo "  run         - Build and run the program"
	@echo "  format      - Format source code"
	@echo "  lint        - Run static analysis"
	@echo "  test        - Run test suite"
	@echo "  help        - Show this help"
	@echo ""
	@echo "Requirements:"
	@echo "  - g++ with C++17 support"
	@echo "  - pthread library"
	@echo "  - openssl library"
	@echo "  - openHiTLS library"

# Phony targets
.PHONY: all debug release clean distclean install generate_certs run format lint test help directories