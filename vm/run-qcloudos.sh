#!/bin/sh
# Roda a ISO do Q-Cloud OS numa maquina virtual QEMU
ISO="${1:-qcloudos-v0.2-x86_64.iso}"
exec qemu-system-x86_64 -m 1024 -smp 2 -cdrom "$ISO" -boot d -serial stdio
