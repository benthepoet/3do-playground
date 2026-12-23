#!/bin/sh
# Build the pinned image. run.sh does this by itself when it is missing.
set -e
cd "$(dirname "$0")"
exec docker build --platform linux/amd64 -t "$(./tag.sh)" .
