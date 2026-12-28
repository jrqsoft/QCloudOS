#!/usr/bin/env python3
"""Converte um arquivo .qos em header C para embutir no binario unico qcos-demo."""
import sys

if len(sys.argv) != 3:
    print(f'uso: {sys.argv[0]} <entrada.qos> <saida.h>')
    sys.exit(1)

with open(sys.argv[1], 'rb') as f:
    data = f.read()

with open(sys.argv[2], 'w', encoding='utf-8') as out:
    out.write('/* Auto-generated from mod_real.qos — do not edit manually. */\n')
    out.write('#ifndef QCOS_MOD_REAL_QOS_H\n#define QCOS_MOD_REAL_QOS_H\n\n')
    out.write(f'static const unsigned char k_mod_real_qos[{len(data)}] = {{\n')
    for i in range(0, len(data), 12):
        chunk = ', '.join(f'0x{b:02x}' for b in data[i:i + 12])
        out.write(f'    {chunk},\n')
    out.write('};\n\n#endif\n')
