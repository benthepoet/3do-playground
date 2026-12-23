#!/bin/sh
# Print the image name. The tag is a hash of the Dockerfile, so a changed
# Dockerfile can never run in an old image.
set -e
cd "$(dirname "$0")"
if command -v sha256sum >/dev/null 2>&1; then
  hash=$(sha256sum < Dockerfile)
else
  hash=$(shasum -a 256 < Dockerfile)
fi
echo "3do-build:$(printf '%.12s' "$hash")"
