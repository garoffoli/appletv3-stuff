#!/bin/bash
D=/usr/lib/legacyappletv/apt
export DYLD_LIBRARY_PATH=$D/lib
exec $D/bin/http "$@"
