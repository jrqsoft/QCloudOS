#!/usr/bin/env python3
"""Arranca o cabecalho ELF64 fora e gera streamer Q-Cloud OS:
[packed64: ctrl(16b) | size(48b)][codigo]...[0]"""
import struct, sys

JQ_SIZE_48_MASK = (1 << 48) - 1
JQ_FLAG_RESIDENT = 1 << 2
JQ_TIER_L2 = 2

def pack_desc(ctrl: int, size: int) -> int:
    return (ctrl & 0xFFFF) | ((size & JQ_SIZE_48_MASK) << 16)

def secoes(d: bytes):
    e_shoff, = struct.unpack_from('<Q', d, 0x28)
    e_shentsize, e_shnum, e_shstrndx = struct.unpack_from('<HHH', d, 0x3A)
    if e_shoff == 0 or e_shnum == 0 or e_shstrndx >= e_shnum:
        raise ValueError('tabela de secoes invalida ou ausente')

    secs = []
    for i in range(e_shnum):
        off = e_shoff + i * e_shentsize
        name, typ, flags, addr, offset, size = struct.unpack_from('<IIQQQQ', d, off)
        secs.append([name, offset, size, ''])

    str_off = secs[e_shstrndx][1]
    nomes = d[str_off:str_off + secs[e_shstrndx][2]]
    for s in secs:
        fim = nomes.find(b'\0', s[0])
        s[3] = nomes[s[0]:fim].decode('utf-8', errors='replace')
    return secs

def main():
    if len(sys.argv) < 3:
        print(f'uso: {sys.argv[0]} <entrada.elf> <saida.qcos>')
        sys.exit(1)

    entrada, saida = sys.argv[1], sys.argv[2]
    with open(entrada, 'rb') as inp:
        d = inp.read()

    assert d[:4] == b'\x7fELF', 'nao e ELF'
    assert d[4] == 2 and d[5] == 1, 'esperado ELF64 little-endian'

    ctrl = JQ_TIER_L2 | JQ_FLAG_RESIDENT

    with open(saida, 'wb') as f:
        for _, offset, size, nm in secoes(d):
            if nm == '.text' and size > 0:
                f.write(struct.pack('<Q', pack_desc(ctrl, size)))
                f.write(d[offset:offset + size])
                print(f'{nm}: {size} bytes (ctrl=0x{ctrl:04x}) -> streamer')
        f.write(struct.pack('<Q', 0))

    print(f'{entrada} ({len(d)} bytes) -> {saida}')

if __name__ == '__main__':
    main()
