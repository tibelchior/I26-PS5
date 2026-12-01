#!/bin/sh
# Stands in for the linker in the SCons build: keeps the link line for tools/link-title.sh.
printf '%s\n' "$@" > "$PS5_LINK_LINE"
while [ $# -gt 0 ]; do [ "$1" = -o ] && { : > "$2"; exit 0; }; shift; done
