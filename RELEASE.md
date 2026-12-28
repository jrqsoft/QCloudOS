# Q-Cloud OS — Release v0.2

**Cut the loader tax. Keep the hot path resident.**

## ISO para download
- `qcloudos-v0.2-x86_64.iso` (30 MB, bootavel)
- https://github.com/jrqsoft/QCloudOS/releases/download/v0.2/qcloudos-v0.2-x86_64.iso
- SHA256: `b3fef08dfaffe52de156f623af55b8e82c59edc484e9a5190cf6c708dc7b7924`

Confira o hash antes de rodar:
```
sha256sum qcloudos-v0.2-x86_64.iso
```

## Como testar
- Maquina virtual (Linux dentro do Linux): veja `vm/README.md`, um comando so.
- Pendrive: grave a ISO, espete, aperte o reset e deixe carregar.

## O que tem dentro
- Motor residente C11, descritor packed64: 48 bits de tamanho + 16 bits de burocracia
  (tier RAM/L3/L2/L1, residente, shared lib, contexto root/user, pin).
- Tabela `motor.tbl` verificada: O_NOFOLLOW, dono root, checksum FNV-1a 64-bit.
  User nao finge root nem pede L1/L2 residente.
- `tools/elf2qos.py`: arranca o cabecalho ELF64 fora e gera a streamer
  `[packed64][codigo]...[0]`. Medido: /bin/true 26.936 -> 10.802 bytes (-59,9%).

## Numeros medidos (ver BENCHMARK.md)
- fork+exec /bin/true: 2.503,62 us | dlopen: 77,07 us
- Motor residente: 2,06 ns/chamada, zero page faults
- Stream mmap 17 MB: 6,90 ms (~2,46 GB/s)
- Verificacao independente: Antigravity @ 3b747d9, 2026-12-28

O usuario ganha velocidade. A nuvem ganha servidor fora da tomada.

Licenca MIT. JrQSoft.
