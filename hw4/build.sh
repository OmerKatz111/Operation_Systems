#!/bin/bash
set -e

#output folder
mkdir -p output

#colors
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m'

print_status() {
    echo -e "${GREEN}[BUILD]${NC} $1"
}

print_error() {
    echo -e "${RED}[ERROR]${NC} $1"
}

#build main
print_status "Compiling main.c"
gcc -o output/analyzer main.c -ldl -lpthread || { print_error "Failed to compile main.c"; exit 1; }

#build each plugin
for plugin in logger uppercaser rotator flipper expander typewriter; do
    print_status "Building plugin: $plugin"
    gcc -fPIC -shared -o output/${plugin}.so \
        plugins/${plugin}.c \
        plugins/plugin_common.c \
        plugins/sync/monitor.c \
        plugins/sync/consumer_producer.c \
        -ldl -lpthread || { print_error "Failed to build $plugin"; exit 1; }
done