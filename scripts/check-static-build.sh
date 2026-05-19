#!/bin/bash

bins=(
  libkvsWebrtcClient.a
)

for bin in ${bins[@]}
do
  # Expect to only have a dynamic link to musl's libc
  if ldd ${bin} | grep -v musl &> /dev/null; then
    echo "${bin}: failed"
    echo ""
    echo "Found dynamic links:"
    ldd ${bin}
    exit 1
  else
    echo "${bin}: passed"
  fi
done
