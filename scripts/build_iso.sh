#!/usr/bin/env bash
# Builds a minimal bootable Linux x86_64 VM ISO (~15-25 MB) for VirtualBox, VMware, or QEMU
# containing BusyBox + statically linked Q-Cloud OS interactive validator (qcos-demo).
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="$ROOT_DIR/build"
WORK_DIR="$BUILD_DIR/iso-work"
INITRD_DIR="$WORK_DIR/initramfs"
ISO_ROOT="$WORK_DIR/iso-root"
OUT_ISO="$BUILD_DIR/qcloudos-v0.2-x86_64.iso"

for tool in busybox cpio gzip grub-mkrescue xorriso; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "Missing required tool: $tool" >&2
        echo "Install on Ubuntu/Debian: sudo apt-get install -y busybox-static cpio grub-pc-bin grub-efi-amd64-bin xorriso mtools" >&2
        exit 1
    fi
done

KERNEL="${KERNEL_PATH:-}"
if [ -z "$KERNEL" ]; then
    KERNEL="$(ls -1 /boot/vmlinuz-* 2>/dev/null | sort -V | tail -n 1 || true)"
fi
if [ -z "$KERNEL" ] || [ ! -r "$KERNEL" ]; then
    echo "Readable Linux kernel (/boot/vmlinuz-*) not found. Set KERNEL_PATH=/path/to/vmlinuz." >&2
    exit 1
fi

if [ ! -x "$BUILD_DIR/qcos-demo-static" ]; then
    make -C "$ROOT_DIR" static
fi

rm -rf "$WORK_DIR"
mkdir -p "$INITRD_DIR"/{bin,dev,etc,opt/qcos,proc,sys,tmp}
mkdir -p "$ISO_ROOT/boot/grub"

cp "$(command -v busybox)" "$INITRD_DIR/bin/busybox"
chmod +x "$INITRD_DIR/bin/busybox"
for applet in sh ash ls cat echo mount umount clear uname true false sleep poweroff reboot mkdir rm cp mv grep awk head tail; do
    ln -sf busybox "$INITRD_DIR/bin/$applet"
done

cp "$BUILD_DIR/qcos-demo-static" "$INITRD_DIR/bin/qcos-demo"
chmod +x "$INITRD_DIR/bin/qcos-demo"
cp "$BUILD_DIR/mod_real.qos" "$INITRD_DIR/opt/qcos/mod_real.qos"

cat << 'INIT_EOF' > "$INITRD_DIR/init"
#!/bin/sh
export PATH=/bin
mount -t proc none /proc
mount -t sysfs none /sys
mount -t devtmpfs none /dev 2>/dev/null || true
mount -t tmpfs none /tmp

clear
echo "Booted Q-Cloud OS (QCOS) Minimal Linux Validation VM"
echo "----------------------------------------------------"
/bin/qcos-demo

echo ""
echo "Shell minimo disponivel. Digite 'qcos-demo' para voltar ao menu ou 'poweroff -f' para desligar."
exec /bin/sh
INIT_EOF
chmod +x "$INITRD_DIR/init"

(cd "$INITRD_DIR" && find . -print0 | cpio --null -ov --format=newc 2>/dev/null | gzip -9 > "$ISO_ROOT/boot/initramfs.cpio.gz")
cp "$KERNEL" "$ISO_ROOT/boot/vmlinuz"

cat << 'GRUB_EOF' > "$ISO_ROOT/boot/grub/grub.cfg"
set timeout=1
set default=0

menuentry "Q-Cloud OS (QCOS) v0.2 - Live Validation VM" {
    linux /boot/vmlinuz quiet console=tty0 console=ttyS0,115200
    initrd /boot/initramfs.cpio.gz
}
GRUB_EOF

grub-mkrescue -o "$OUT_ISO" "$ISO_ROOT"
ls -lh "$OUT_ISO"
echo "ISO pronto: $OUT_ISO"
echo "Teste com QEMU: qemu-system-x86_64 -cdrom $OUT_ISO -m 256M -nographic"
