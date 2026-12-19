#!/bin/bash
clear
set -e

echo "=== RPC Project Build Script ==="

export VCPKG_ROOT="/root/.vcpkg"
PROTOC="/root/.vcpkg/installed/x64-linux/tools/protobuf/protoc"

echo "Step 1: Compiling Proto Files..."
cd protos

if [ ! -x "$PROTOC" ]; then
    echo "ERROR: vcpkg protoc not found at $PROTOC"
    exit 1
fi

PROTOC_VERSION=$("$PROTOC" --version | cut -d' ' -f2)
echo "Using protoc version: $PROTOC_VERSION"

rm -f *.pb.h *.pb.cc

"$PROTOC" \
    --cpp_out=. \
    --proto_path=. \
    --experimental_allow_proto3_optional \
    *.proto

if [ $? -eq 0 ]; then
    echo "✓ Successfully compiled proto files"
else
    echo "✗ Failed to compile proto files"
    exit 1
fi

cd ..

echo "Step 2: Building Project..."
rm -rf build
mkdir -p build
cd build

cmake .. \
    -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"

if [ "$(uname)" = "Darwin" ]; then
    cmake --build . -j$(sysctl -n hw.ncpu)
else
    cmake --build . -j$(nproc)
fi

echo "✓ Build completed successfully!"


