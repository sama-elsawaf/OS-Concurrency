#!/bin/bash
# Supplied test input. Run in this directory.
set -eu
umask 077
mkdir -p www
printf 'Small file for the web server project.\n' > www/small.txt
dd if=/dev/zero of=www/large.bin bs=1048576 count=2 2>/dev/null
printf 'Created www/small.txt and www/large.bin.\n'
