#!/bin/bash

PROTOC="/root/.vcpkg/installed/x64-linux/tools/protobuf/protoc"

if [ ! -x "$PROTOC" ]; then
    echo "vcpkg protoc not found at $PROTOC"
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
    echo "Successfully compiled proto files"
else
    echo "Failed to compile proto files"
    exit 1
fi