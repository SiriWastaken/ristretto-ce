NAME = RISTRETO
DESCRIPTION = "Ristretto CE"
COMPRESSED = NO
HAS_PRINTF = NO

CFLAGS = -Wall -Wextra -Oz
CXXFLAGS = -Wall -Wextra -Oz

# With the CE toolchain on PATH, plain `make` builds bin/RISTRETO.8xp.
# Without it, only the targets below work.
ifneq ($(shell command -v cedev-config),)
include $(shell cedev-config --makefile)
endif

.PHONY: host check app

HOST_SOURCES = host/main.c $(filter-out src/main.c,$(wildcard src/*.c))

host: build/ristretto

build/ristretto: $(HOST_SOURCES) $(wildcard src/*.h)
	mkdir -p build
	cc -std=c11 -Wall -Wextra -g -fsanitize=address,undefined -Isrc $(HOST_SOURCES) -lm -o $@

check: host
	sh tests/run.sh

# make app JAVA=examples/Fib.java  ->  build/FIB.8xv
APP = $(shell basename "$(JAVA)" .java)
APP_VAR = $(shell echo "$(APP)" | tr a-z A-Z | cut -c1-8)

app:
	mkdir -p build
	javac --release 8 -Xlint:-options -d build $(JAVA)
	convbin -j bin -i build/$(APP).class -k 8xv -n $(APP_VAR) -o build/$(APP_VAR).8xv
