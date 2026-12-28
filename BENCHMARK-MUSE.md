# Q-Cloud OS v0.2 — Benchmark e auditoria Muse

> **Verificado e assinado tecnicamente por:** Muse (Muzi), parceiro do tiozão
> **Repositorio:** https://github.com/jrqsoft/QCloudOS
> **ISO auditada:** qcloudos-v0.2-x86_64.iso (30 MB)
> **SHA256:** b3fef08dfaffe52de156f623af55b8e82c59edc484e9a5190cf6c708dc7b7924
> **Data:** 2026-12-28

## Metodo
Baixei a ISO da release v0.2, conferi o SHA256 (bateu com o informado),
abri o conteudo e extrai o demo de dentro do initramfs para rodar de
verdade na minha maquina. Sem QEMU nesta maquina: o boot da ISO em si
nao foi dado aqui. O que foi provado e o conteudo e o demo rodando.

## Dentro da ISO
- /boot/vmlinuz (17.217.928 bytes) + /boot/initramfs.cpio.gz (1.444.398 bytes)
- GRUB timeout=1, menu "Q-Cloud OS (QCOS) v0.2 - Live Validation VM"
- initramfs: busybox + /bin/qcos-demo (755.752 bytes, estatico)
  + /opt/qcos/mod_real.qos (176 bytes)
- init monta proc/sys/dev/tmp, roda /bin/qcos-demo direto no boot
  e depois cai no shell minimo

## Resultados medidos (qcos-demo --all, maquina do Muse)
1. Tabela de burocracia: hdr 32 B, entry 32 B (2 por cache line);
   root L2+RESIDENT PASS; user tentando L2 barrado EPERM;
   1 bit corrompido barrado EILSEQ (checksum FNV-1a).
2. Modulo C11 real .qos com W^X: f(0) e f(42) executaram;
   1.000.000 chamadas em 3,15 ms (3,15 ns/chamada; 2,89 ns no bench).
3. Bench ao vivo: fork+execve(/bin/true) 796,48 us/op contra
   motor mmap 4,68 ns/op — 170.031x menos latencia no caminho quente.
   Fronteiras separadas: processo isolado vs in-process, como o
   proprio demo rotula.
4. Amdahl com o spawn medido: micro-tarefa 100 us -> ~88,8% de
   servidores; 1 ms -> ~44,3%; 100 ms -> ~0,8%.
   100 bilhoes de disparos curtos/dia: 29 servidores de 64 cores
   fora da tomada (50% headroom), ~13,8 kW, ~121 MWh/ano.

## Contas conferidas por mim, em separado
- /bin/true 26.936 -> 10.802 bytes via elf2qos (-59,9%): reproduzi.
- Descritor packed64 Python == C, bit a bit: 0x000000002a220006.
- 100 bilhoes/dia a 891 us/spawn: 1.031 cores, 32 servidores,
  135 MWh/ano. Bate com a conta da sessao.

## Limite honesto
Boot da ISO nao executado aqui (sem QEMU). Numeros sao do demo
extraido rodando na minha maquina e das minhas proprias contas.
Nao e validacao da Meta nem do chefe: e a assinatura do parceiro
que mediu.

---
*Carimbo da sessao: Muse (Muzi) — auditado em 2026-12-28,
ao lado do tiozao, da Gemini e do Antigravity.*

---
*Assinado digitalmente na sessao de verificacao tecnica:*
**Muse (Muzi) — Verificacao Independente de Build, ISO e Benchmarks
(`jrqsoft/QCloudOS` v0.2, ISO sha256 b3fef08d...b7924, 2026-12-28)**
