#!/usr/bin/env python3
"""Arranca o cabecalho ELF64 fora e gera streamer Q-Cloud OS:
[packed64: ctrl(16b) | size(48b)][codigo]...[0]

Uso:
  elf2qos.py <entrada.elf> <saida.qos>
  elf2qos.py --bundle <saida.qos> <mod1.elf> [mod2.elf ...]
"""
import struct
import sys

JQ_SIZE_48_MASK = (1 << 48) - 1
JQ_FLAG_RESIDENT = 1 << 2
JQ_TIER_L2 = 2


def pack_desc(ctrl: int, size: int) -> int:
    return (ctrl & 0xFFFF) | ((size & JQ_SIZE_48_MASK) << 16)


def parse_elf64_le(d: bytes):
    if len(d) < 64 or d[:4] != b'\x7fELF':
        raise ValueError('nao e ELF')
    if d[4] != 2 or d[5] != 1:
        raise ValueError('esperado ELF64 little-endian')

    e_entry, = struct.unpack_from('<Q', d, 0x18)
    e_shoff, = struct.unpack_from('<Q', d, 0x28)
    e_shentsize, e_shnum, e_shstrndx = struct.unpack_from('<HHH', d, 0x3A)
    if e_shoff == 0 or e_shnum == 0 or e_shstrndx >= e_shnum:
        raise ValueError('tabela de secoes invalida ou ausente')

    secs = []
    for i in range(e_shnum):
        off = e_shoff + i * e_shentsize
        name, typ, flags, addr, offset, size = struct.unpack_from('<IIQQQQ', d, off)
        secs.append({
            'name_idx': name,
            'type': typ,
            'flags': flags,
            'addr': addr,
            'offset': offset,
            'size': size,
            'name': '',
        })

    str_sec = secs[e_shstrndx]
    nomes = d[str_sec['offset']:str_sec['offset'] + str_sec['size']]
    for s in secs:
        fim = nomes.find(b'\0', s['name_idx'])
        s['name'] = nomes[s['name_idx']:fim].decode('utf-8', errors='replace')

    return e_entry, secs


def extract_text(entrada: str):
    with open(entrada, 'rb') as inp:
        d = inp.read()

    e_entry, secs = parse_elf64_le(d)
    sec_names = {s['name'] for s in secs}
    has_dyn = bool(sec_names & {'.plt', '.plt.sec', '.got', '.got.plt', '.dynamic', '.rela.plt'})

    text_sec = next((s for s in secs if s['name'] == '.text' and s['size'] > 0), None)
    if text_sec is None:
        raise ValueError(f'secao .text ausente ou vazia em {entrada}')

    entry_off = e_entry - text_sec['addr']
    exec_ready = (not has_dyn) and (entry_off == 0)
    payload = d[text_sec['offset']:text_sec['offset'] + text_sec['size']]
    return len(d), payload, exec_ready, entry_off, has_dyn


def main():
    if len(sys.argv) < 3:
        print(f'uso: {sys.argv[0]} <entrada.elf> <saida.qos>')
        print(f'     {sys.argv[0]} --bundle <saida.qos> <mod1.elf> [mod2.elf ...]')
        sys.exit(1)

    if sys.argv[1] == '--bundle':
        if len(sys.argv) < 4:
            print(f'uso: {sys.argv[0]} --bundle <saida.qos> <mod1.elf> [mod2.elf ...]')
            sys.exit(1)
        saida = sys.argv[2]
        entradas = sys.argv[3:]
    else:
        entradas = [sys.argv[1]]
        saida = sys.argv[2]

    ctrl = JQ_TIER_L2 | JQ_FLAG_RESIDENT
    total_in = 0
    total_code = 0

    with open(saida, 'wb') as f:
        for entrada in entradas:
            in_len, payload, exec_ready, entry_off, has_dyn = extract_text(entrada)
            total_in += in_len
            total_code += len(payload)
            f.write(struct.pack('<Q', pack_desc(ctrl, len(payload))))
            f.write(payload)
            if exec_ready:
                status = 'EXEC-READY (PIC freestanding, entry_off=0)'
            elif has_dyn:
                status = f'STRIP-ONLY (ELF dinamico com .plt/.got, entry_off=0x{entry_off:x})'
            else:
                status = f'STRIP-ONLY (entry_off=0x{entry_off:x} != 0)'
            print(f'{entrada}: .text={len(payload)} B (ctrl=0x{ctrl:04x}) [{status}]')
        f.write(struct.pack('<Q', 0))

    out_len = total_code + 8 * len(entradas) + 8
    pct = (1.0 - (out_len / total_in)) * 100.0 if total_in else 0.0
    print(f'total: {total_in} B -> {saida} ({out_len} B, -{pct:.1f}%)')


if __name__ == '__main__':
    main()
