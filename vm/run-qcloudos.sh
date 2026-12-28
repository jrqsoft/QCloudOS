#!/bin/sh
# Roda a ISO do Q-Cloud OS numa maquina virtual QEMU
set -eu

DISPLAY_FLAGS="-serial stdio"
if [ "${1:-}" = "--nographic" ]; then
    DISPLAY_FLAGS="-nographic"
    shift
fi

ISO="${1:-qcloudos-v0.2-x86_64.iso}"
if [ ! -f "$ISO" ] && [ -f "build/$ISO" ]; then
    ISO="build/$ISO"
elif [ ! -f "$ISO" ] && [ -f "../build/$ISO" ]; then
    ISO="../build/$ISO"
fi
if [ ! -f "$ISO" ]; then
    echo "ISO nao encontrada: $ISO" >&2
    echo "Baixe em: https://github.com/jrqsoft/QCloudOS/releases/download/v0.2/qcloudos-v0.2-x86_64.iso" >&2
    exit 1
fi

ACCEL=""
if [ -r /dev/kvm ] && [ -w /dev/kvm ]; then
    ACCEL="-enable-kvm -cpu host"
fi

# shellcheck disable=SC2086
exec qemu-system-x86_64 $ACCEL -m 1024 -smp 2 -cdrom "$ISO" -boot d $DISPLAY_FLAGS
