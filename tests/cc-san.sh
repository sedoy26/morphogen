#!/bin/sh
# the host simulator built with AddressSanitizer and UndefinedBehaviorSanitizer (tests/run.sh: CC=tests/cc-san.sh)
exec cc -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=undefined "$@"
