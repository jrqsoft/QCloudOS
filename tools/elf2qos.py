#!/usr/bin/env python3
"""Arranca o cabecalho ELF fora e vira streamer Q-Cloud OS:
[len 8 bytes][codigo]...[len zero encerra]"""
import struct, sys
def secoes(d):
    e_shoff,=struct.unpack_from('<Q',d,0x28)
    e_shentsize,e_shnum,e_shstrndx=struct.unpack_from('<HHH',d,0x3A)
    secs=[]
    for i in range(e_shnum):
        off=e_shoff+i*e_shentsize
        name,typ,flags,addr,offset,size=struct.unpack_from('<IIQQQQ',d,off)
        secs.append([name,offset,size,''])
    str_off=secs[e_shstrndx][1]; nomes=d[str_off:str_off+secs[e_shstrndx][2]]
    for s in secs:
        fim=nomes.find(b'\0',s[0]); s[3]=nomes[s[0]:fim].decode()
    return secs
def main():
    entrada,saida=sys.argv[1],sys.argv[2]
    d=open(entrada,'rb').read()
    assert d[:4]==b'\x7fELF', 'nao e ELF'
    with open(saida,'wb') as f:
        for name,offset,size,nm in secoes(d):
            if nm=='.text' and size>0:
                f.write(struct.pack('<Q',size))
                f.write(d[offset:offset+size])
                print(f'{nm}: {size} bytes -> streamer')
        f.write(struct.pack('<Q',0))
    print(f'{entrada} ({len(d)} bytes) -> {saida}')
if __name__=='__main__': main()
