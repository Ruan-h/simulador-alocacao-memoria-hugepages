#ifndef SIMULADOR_H
#define SIMULADOR_H

#include "memoria.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    FIT_FIRST = 0,
    FIT_BEST = 1,
    FIT_WORST = 2,
    FIT_NEXT = 3
} AlgoritmoFit;

typedef enum {
    DEFRAG_INIT = 0,
    DEFRAG_END = 1,
    DEFRAG_OPT = 2
} OpcaoDefrag;

typedef struct {
    int id;
    size_t inicio;
    size_t tamanho;
    bool livre;
} Bloco;

typedef struct {
    size_t tamanho_total;
    size_t bytes_ocupados;
    size_t bytes_livres;
    size_t qtd_buracos;
    size_t maior_buraco;
    double uso_efetivo_pct;
} Estatisticas;

typedef struct {
    size_t blocos_movidos;
    size_t bytes_deslocados;
} ResultadoDefrag;

typedef struct {
    uint8_t *memoria;
    size_t tamanho_total;
    size_t tamanho_mapeado;
    ModoMemoria modo;

    Bloco *blocos;
    size_t qtd_blocos;
    size_t capacidade_blocos;

    int proximo_id;
    size_t ponteiro_next_fit;
    bool inicializado;
} Simulador;

void sim_preparar(Simulador *sim);
bool sim_init(Simulador *sim, size_t tamanho_bytes, ModoMemoria modo);
void sim_destruir(Simulador *sim);

int sim_alloc(Simulador *sim, size_t tamanho_bytes, AlgoritmoFit alg);
bool sim_free_id(Simulador *sim, int id);
bool sim_free_addr(Simulador *sim, size_t endereco);
bool sim_defrag(Simulador *sim, OpcaoDefrag opt, ResultadoDefrag *resultado);

Estatisticas sim_calcular_stats(const Simulador *sim);
void sim_imprimir_stats(const Simulador *sim);
void sim_imprimir_mapa(const Simulador *sim);
const Bloco *sim_buscar_bloco_por_id(const Simulador *sim, int id);

#endif
