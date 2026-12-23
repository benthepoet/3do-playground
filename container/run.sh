#!/bin/sh
# Run a command in the pinned image, with this checkout mounted at /work.
#   container/run.sh make iso
#   container/run.sh sh -c 'grep -ril mapcel $TDO_DEVKIT_PATH/docs/3dosdk'
# Only this checkout is mounted. In a worktree, .git points outside it, so
# run git on the host, not in here.
set -e
here=$(cd "$(dirname "$0")" && pwd)
root=$(dirname "$here")
image=$("$here/tag.sh")
if ! docker image inspect "$image" >/dev/null 2>&1; then
  echo "Building $image (first time only, several minutes)" >&2
  "$here/build.sh" >&2
fi
exec docker run --rm --init --platform linux/amd64 \
  -u "$(id -u):$(id -g)" -e HOME=/tmp \
  -v "$root:/work" -w /work "$image" "$@"
