# Simulador de Alocação de Memória com Huge Pages

Reescrita em C do Simulador de Alocação de Memória (First Fit, Best Fit, Worst Fit, Next Fit e `defrag` INIT/END/OPT) comparando páginas normais (4 KB) com Huge Pages (2 MB) no Linux.

## Compilar e Executar

```bash
make
./simulador
```

O menu interativo oferece:
- `1` — Testes do enunciado (`testes/01_basico_64b.cmd`, `02_nextfit_32b.cmd`, `03_defrag_64b.cmd`)
- `2` — Teste de desempenho comparando Normal vs. Huge Pages (`testes/04_desempenho.cmd`)
- `3` — Modo CLI interativo (`init`, `alloc`, `freeid`, `freeaddr`, `defrag`, `show`, `stats`)

Execução direta por flags:
```bash
./simulador --comparar [arquivo.cmd]
./simulador --script <arquivo.cmd>
./simulador --cli
./simulador --test
```

## Huge Pages no Linux

`memoria.c` tenta alocar via `MAP_HUGETLB` e faz fallback para Transparent Huge Pages (`madvise` com `MADV_HUGEPAGE`) caso não existam Huge Pages reservadas. Para garantir 100% de alocação explícita em 2 MB sem fallback por fragmentação física da RAM:

```bash
sudo sysctl -w vm.nr_hugepages=20
./simulador
# para liberar depois:
sudo sysctl -w vm.nr_hugepages=0
```

## Estrutura

- `memoria.h` / `memoria.c` — alocação via `mmap` (`MAP_HUGETLB` / `madvise`) e leitura de `/proc/self/smaps`
- `simulador.h` / `simulador.c` — algoritmos de alocação, coalescência e compactação (`memmove` real no buffer)
- `comparador.h` / `comparador.c` — execução de roteiros `.cmd` e comparação de tempo Normal vs. Huge Pages
- `main.c` — menu, CLI, executor de roteiros e testes unitários
- `testes/` — roteiros `.cmd` prontos
