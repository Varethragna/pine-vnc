#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
echo '88a070aad8bca22e0d190e95a6cf078347bb86722f89070ace45939ee8833045  vendor/tigervnc_1.16.2+dfsg.orig.tar.xz'|sha256sum -c
if [ ! -d vendor/tigervnc-1.16.2 ];then tar -xJf vendor/tigervnc_1.16.2+dfsg.orig.tar.xz -C vendor;fi
python3 tweak.py
make -j"${JOBS:-4}" packages
bash verify.sh
