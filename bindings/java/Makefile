# Build and test the SymC++ Java binding.
#
# Usage (from anywhere):
#   JAVA_HOME=/path/to/jdk make -C bindings/java SYMCPP_LIB_DIR=/abs/path/to/build test example
#
# Requirements: a JDK (9+ for --release 8; JNI headers) and a C compiler.

JAVA_DIR := $(patsubst %/,%,$(dir $(abspath $(lastword $(MAKEFILE_LIST)))))
ROOT_DIR := $(abspath $(JAVA_DIR)/../..)
SYMCPP_LIB_DIR ?= $(ROOT_DIR)/build
BUILD := $(JAVA_DIR)/build

JAVA_HOME ?= $(shell dirname $$(dirname $$(readlink -f $$(command -v javac 2>/dev/null))) 2>/dev/null)
JAVAC ?= $(JAVA_HOME)/bin/javac
JAVA ?= $(JAVA_HOME)/bin/java
JAR ?= $(JAVA_HOME)/bin/jar
CC ?= cc

UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S),Linux)
JNI_PLATFORM := linux
NATIVE_CFLAGS := -fPIC -shared
NATIVE_RPATH := -Wl,-rpath,$(abspath $(SYMCPP_LIB_DIR))
NATIVE_LIB := $(BUILD)/libsymcpp_java.so
SEP := :
else ifeq ($(UNAME_S),Darwin)
JNI_PLATFORM := darwin
NATIVE_CFLAGS := -fPIC -dynamiclib
NATIVE_RPATH := -Wl,-rpath,$(abspath $(SYMCPP_LIB_DIR))
NATIVE_LIB := $(BUILD)/libsymcpp_java.dylib
SEP := :
else
JNI_PLATFORM := win32
NATIVE_CFLAGS := -shared
NATIVE_RPATH :=
NATIVE_LIB := $(BUILD)/symcpp_java.dll
SEP := ;
endif

CLASSES := $(BUILD)/classes
TEST_CLASSES := $(BUILD)/test-classes
EXAMPLE_CLASSES := $(BUILD)/example-classes
JAR_FILE := $(BUILD)/symcpp-java.jar

JAVA_SOURCES := $(shell find "$(JAVA_DIR)/src" -name '*.java')
TEST_SOURCES := $(shell find "$(JAVA_DIR)/tests" -name '*.java')
EXAMPLE_SOURCES := $(shell find "$(JAVA_DIR)/examples" -name '*.java')

.PHONY: all native classes jar test example clean

all: $(NATIVE_LIB) $(JAR_FILE)

native: $(NATIVE_LIB)

$(NATIVE_LIB): $(JAVA_DIR)/native/symcpp_java.c $(ROOT_DIR)/include/symcpp/symcpp.h
	mkdir -p "$(BUILD)"
	$(CC) -O2 -std=c99 -Wall -Wextra $(NATIVE_CFLAGS) \
		-I"$(JAVA_HOME)/include" -I"$(JAVA_HOME)/include/$(JNI_PLATFORM)" \
		-I"$(ROOT_DIR)/include" $(NATIVE_RPATH) \
		-o "$@" "$<" -L"$(SYMCPP_LIB_DIR)" -lsymcpp_c

$(CLASSES)/.stamp: $(JAVA_SOURCES)
	mkdir -p "$(CLASSES)"
	"$(JAVAC)" --release 8 -Xlint:all -d "$(CLASSES)" $(JAVA_SOURCES)
	touch "$@"

classes: $(CLASSES)/.stamp

jar: $(JAR_FILE)

$(JAR_FILE): $(CLASSES)/.stamp
	"$(JAR)" cf "$@" -C "$(CLASSES)" .

$(TEST_CLASSES)/.stamp: $(CLASSES)/.stamp $(TEST_SOURCES)
	mkdir -p "$(TEST_CLASSES)"
	"$(JAVAC)" --release 8 -Xlint:all -cp "$(CLASSES)" -d "$(TEST_CLASSES)" $(TEST_SOURCES)
	touch "$@"

test: $(NATIVE_LIB) $(TEST_CLASSES)/.stamp
	"$(JAVA)" -Djava.library.path="$(BUILD)" -cp "$(CLASSES)$(SEP)$(TEST_CLASSES)" \
		symcpp.tests.SymCppTests

$(EXAMPLE_CLASSES)/.stamp: $(CLASSES)/.stamp $(EXAMPLE_SOURCES)
	mkdir -p "$(EXAMPLE_CLASSES)"
	"$(JAVAC)" --release 8 -Xlint:all -cp "$(CLASSES)" -d "$(EXAMPLE_CLASSES)" $(EXAMPLE_SOURCES)
	touch "$@"

example: $(NATIVE_LIB) $(EXAMPLE_CLASSES)/.stamp
	"$(JAVA)" -Djava.library.path="$(BUILD)" -cp "$(CLASSES)$(SEP)$(EXAMPLE_CLASSES)" \
		symcpp.examples.Basic

clean:
	rm -rf "$(BUILD)"
