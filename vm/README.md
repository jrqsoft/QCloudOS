# Q-Cloud OS em maquina virtual

Linux dentro do Linux: teste sem formatar nada.

## Baixar a ISO (v0.2, 30 MB)
https://github.com/jrqsoft/QCloudOS/releases/download/v0.2/qcloudos-v0.2-x86_64.iso

SHA256: b3fef08dfaffe52de156f623af55b8e82c59edc484e9a5190cf6c708dc7b7924

Confira antes de rodar:
sha256sum qcloudos-v0.2-x86_64.iso

## Rodar
Instale o QEMU (Debian: sudo apt install qemu-system-x86) e:
./run-qcloudos.sh qcloudos-v0.2-x86_64.iso
