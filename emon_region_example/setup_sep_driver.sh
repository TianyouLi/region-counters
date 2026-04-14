#!/bin/bash
# Setup script for SEP driver (required by EMON API)
# Must be run as root or with sudo.

VTUNE_DIR="/opt/intel/oneapi/vtune/2025.4"
SEPDK_DIR="$VTUNE_DIR/sepdk/src"

echo "=== SEP Driver Setup ==="

# Check if driver is already loaded
if lsmod | grep -q sep5; then
    echo "SEP driver is already loaded."
    lsmod | grep sep
    exit 0
fi

# Check if driver modules are built
if [ ! -f "$SEPDK_DIR/sep5.ko" ]; then
    echo "SEP driver not built. Building..."
    cd "$SEPDK_DIR" || exit 1
    ./build-driver -ni
    if [ $? -ne 0 ]; then
        echo "ERROR: Failed to build SEP driver."
        echo "Make sure kernel headers are installed:"
        echo "  sudo dnf install kernel-devel-$(uname -r)"
        exit 1
    fi
    echo "SEP driver built successfully."
fi

# Load the driver
echo "Loading SEP driver..."
cd "$SEPDK_DIR" || exit 1

# Use -g to grant access to the current user's group
USER_GROUP=$(id -gn)
./insmod-sep -g "$USER_GROUP"

if [ $? -eq 0 ]; then
    echo "SEP driver loaded. Granted access to group: $USER_GROUP"
    lsmod | grep sep
else
    echo "ERROR: Failed to load SEP driver."
    exit 1
fi

echo ""
echo "You can now run the EMON API example:"
echo "  cd $(dirname "$0")"
echo "  ./sample_workload emon_api_config.xml"
