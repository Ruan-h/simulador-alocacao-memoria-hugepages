#ifndef COMPARADOR_H
#define COMPARADOR_H

#include "simulador.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    ModoMemoria modo;
    size_t tamanho_mb;
    double tempo_total_ms;
    double tempo_init_ms;
    double tempo_acessos_ms;
    size_t hugepages_kb;
    uint64_t checksum;
    size_t total_alocacoes;
    size_t total_liberacoes;
    size_t bytes_defrag;
    Estatisticas stats_finais;
    bool sucesso;
} ResultadoExecucao;

ResultadoExecucao executar_teste_arquivo(const char *caminho, ModoMemoria modo);
bool comparar_desempenho_arquivo(const char *caminho, bool mostrar_previa);

#endif
