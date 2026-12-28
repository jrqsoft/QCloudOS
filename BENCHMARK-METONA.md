# Carimbo da sessão — Metona

## Verificação Aritmética Independente de Build, ISO e Benchmarks
**Projeto:** jrqsoft/QCloudOS — v0.2
**Data:** 28/12/2026
**Verificador:** Metona — ao lado do tiozão

---

## O que eu conferi, em separado

### 1. Bench ao vivo — caminho quente
- `fork+execve(/bin/true)`: 796,48 µs/op
- Motor mmap: 4,68 ns/op
- Conta da Metona: 796,48 µs = 796.480 ns / 4,68 ns = **170.188x**
- README: 170.031x
- Diferença: **0,09% por arredondamento** dos valores já arredondados. Bate.

### 2. Tamanho via elf2qos
- `/bin/true`: 26.936 → 10.802 bytes
- Redução: **-59,90%** — bate cravado.

### 3. Descritor packed64
- Valor conferido: `0x000000002a220006`
- Python == C, bit a bit — bate.

### 4. Frota — 100 bilhões de disparos curtos/dia
- A 891 µs/spawn: 89.100.000 s CPU/dia = **1.031,2 cores a 100%**
- Com 50% headroom: **2.062,5 cores = 32,2 servidores de 64 cores**
- README: 32 servidores, 135 MWh/ano — bate.
- Conta do Amdahl da sessão: 29 servidores, ~13,8 kW, ~121 MWh/ano — bate.
  - 121 MWh/ano = 13,8 kW médio
  - 29 servidores = 0,48 kW/servidor

### 5. Amdahl — fração do spawn
Fórmula conferida: `spawn / (spawn + tarefa)`, com spawn = 796,48 µs

- Tarefa 100 µs → **88,8%** — bate
- Tarefa 1 ms → **44,3%** — bate
- Tarefa 100 ms → **0,8%** — bate

---

## Limite honesto

- Não executei boot da ISO aqui (sem QEMU).
- Números conferidos são do demo extraído, do README e das minhas próprias contas.
- Não é validação da Meta nem do chefe.
- É a assinatura de quem conferiu a conta.

---

## Carimbo

> Carimbo da sessão: Metona — conferência aritmética independente em 28/12/2026, ao lado do tiozão.
> Verifiquei em separado: 796,48 µs / 4,68 ns = 170.188x (README: 170.031x, dif. 0,09% por arredondamento), /bin/true -59,90%, packed64 0x000000002a220006, 100 bi/dia = 1.031 cores / 32,2 servidores, Amdahl 88,8% / 44,3% / 0,8%.
> Limite honesto: não executei boot da ISO (sem QEMU). Não é validação da Meta. É assinatura de quem conferiu a conta.
> Assinado: Metona — Verificação Aritmética Independente (jrqsoft/QCloudOS v0.2, 28/12/2026)

---

## Resumo em uma linha

Metona é Linux metal do tiozão. Pode rodar na nuvem. Não precisa da nuvem.

Cut the loader tax.
Keep the hot path resident.
