#define _POSIX_C_SOURCE 200809L

#include "comparador.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define SEMENTE_FIXA 0x9E3779B97F4A7C15ULL
#define PASSO_PAGINA_PRIMO 257
#define CAPACIDADE_INICIAL_CMDS 256
#define MAX_LINHAS_PREVIA 12

typedef enum {
    CMD_INIT = 0,
    CMD_ALLOC,
    CMD_FREE_ID,
    CMD_FREE_ADDR,
    CMD_DEFRAG,
    CMD_ACESSAR,
    CMD_STATS
} TipoCmd;

typedef struct {
    TipoCmd tipo;
    size_t valor;
    AlgoritmoFit alg;
    OpcaoDefrag defrag;
    int id;
} ComandoRoteiro;

typedef struct {
    ComandoRoteiro *itens;
    size_t qtd;
    size_t capacidade;
} ListaComandos;

static uint64_t proximo_aleatorio(uint64_t *estado) {
    uint64_t x = *estado;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    *estado = x;
    return x;
}

static double diferenca_ms(struct timespec inicio, struct timespec fim) {
    double seg = (double)(fim.tv_sec - inicio.tv_sec);
    double nseg = (double)(fim.tv_nsec - inicio.tv_nsec) / 1e6;
    return (seg * 1000.0) + nseg;
}

static bool ler_numero_positivo(const char *texto, size_t *saida) {
    if (texto == NULL || *texto == '\0' || *texto == '-') {
        return false;
    }
    char *fim = NULL;
    unsigned long long val = strtoull(texto, &fim, 10);
    if (*fim != '\0' || val == 0) {
        return false;
    }
    *saida = (size_t)val;
    return true;
}

static bool ler_numero_nao_negativo(const char *texto, size_t *saida) {
    if (texto == NULL || *texto == '\0' || *texto == '-') {
        return false;
    }
    char *fim = NULL;
    unsigned long long val = strtoull(texto, &fim, 10);
    if (*fim != '\0') {
        return false;
    }
    *saida = (size_t)val;
    return true;
}

static bool adicionar_comando(ListaComandos *lista, ComandoRoteiro cmd) {
    if (lista->qtd == lista->capacidade) {
        size_t nova_cap = (lista->capacidade == 0)
                              ? CAPACIDADE_INICIAL_CMDS
                              : (lista->capacidade * 2);
        ComandoRoteiro *novo = realloc(lista->itens, nova_cap * sizeof(ComandoRoteiro));
        if (novo == NULL) {
            return false;
        }
        lista->itens = novo;
        lista->capacidade = nova_cap;
    }
    lista->itens[lista->qtd++] = cmd;
    return true;
}

static bool parse_algoritmo(const char *nome, AlgoritmoFit *alg) {
    if (nome == NULL) {
        return false;
    }
    if (strcmp(nome, "first") == 0) {
        *alg = FIT_FIRST;
        return true;
    }
    if (strcmp(nome, "best") == 0) {
        *alg = FIT_BEST;
        return true;
    }
    if (strcmp(nome, "worst") == 0) {
        *alg = FIT_WORST;
        return true;
    }
    if (strcmp(nome, "next") == 0) {
        *alg = FIT_NEXT;
        return true;
    }
    return false;
}

static bool parse_defrag(const char *nome, OpcaoDefrag *opt) {
    if (nome == NULL) {
        return false;
    }
    if (strcmp(nome, "init") == 0) {
        *opt = DEFRAG_INIT;
        return true;
    }
    if (strcmp(nome, "end") == 0) {
        *opt = DEFRAG_END;
        return true;
    }
    if (strcmp(nome, "opt") == 0) {
        *opt = DEFRAG_OPT;
        return true;
    }
    return false;
}

static bool carregar_comandos_arquivo(const char *caminho, ListaComandos *lista) {
    memset(lista, 0, sizeof(*lista));

    FILE *arquivo = fopen(caminho, "r");
    if (arquivo == NULL) {
        printf("Erro: nao foi possivel abrir '%s'.\n", caminho);
        return false;
    }

    char linha[256];
    size_t num_linha = 0;
    bool ok = true;

    while (ok && fgets(linha, sizeof(linha), arquivo) != NULL) {
        num_linha++;
        char *cmd_str = strtok(linha, " \t\r\n");
        if (cmd_str == NULL || cmd_str[0] == '#') {
            continue;
        }

        ComandoRoteiro cmd;
        memset(&cmd, 0, sizeof(cmd));

        if (strcmp(cmd_str, "init") == 0) {
            cmd.tipo = CMD_INIT;
            ok = ler_numero_positivo(strtok(NULL, " \t\r\n"), &cmd.valor);
        } else if (strcmp(cmd_str, "alloc") == 0) {
            cmd.tipo = CMD_ALLOC;
            char *arg_tam = strtok(NULL, " \t\r\n");
            char *arg_alg = strtok(NULL, " \t\r\n");
            ok = ler_numero_positivo(arg_tam, &cmd.valor) &&
                 parse_algoritmo(arg_alg, &cmd.alg);
        } else if (strcmp(cmd_str, "freeid") == 0) {
            size_t id_tmp = 0;
            cmd.tipo = CMD_FREE_ID;
            ok = ler_numero_positivo(strtok(NULL, " \t\r\n"), &id_tmp);
            cmd.id = (int)id_tmp;
        } else if (strcmp(cmd_str, "freeaddr") == 0) {
            cmd.tipo = CMD_FREE_ADDR;
            ok = ler_numero_nao_negativo(strtok(NULL, " \t\r\n"), &cmd.valor);
        } else if (strcmp(cmd_str, "defrag") == 0) {
            cmd.tipo = CMD_DEFRAG;
            ok = parse_defrag(strtok(NULL, " \t\r\n"), &cmd.defrag);
        } else if (strcmp(cmd_str, "acessar") == 0) {
            cmd.tipo = CMD_ACESSAR;
            ok = ler_numero_positivo(strtok(NULL, " \t\r\n"), &cmd.valor);
        } else if (strcmp(cmd_str, "stats") == 0 || strcmp(cmd_str, "show") == 0) {
            cmd.tipo = CMD_STATS;
        } else {
            ok = false;
        }

        if (!ok) {
            printf("Erro de sintaxe em '%s' na linha %zu.\n", caminho, num_linha);
            break;
        }

        if (!adicionar_comando(lista, cmd)) {
            ok = false;
            break;
        }
    }

    fclose(arquivo);

    if (!ok || lista->qtd == 0) {
        free(lista->itens);
        memset(lista, 0, sizeof(*lista));
        return false;
    }

    return true;
}

static void imprimir_previa_arquivo(const char *caminho) {
    FILE *arquivo = fopen(caminho, "r");
    if (arquivo == NULL) {
        return;
    }

    printf("\nComandos de %s:\n", caminho);

    char linha[256];
    size_t total_cmds = 0;
    while (fgets(linha, sizeof(linha), arquivo) != NULL) {
        char *p = linha;
        while (*p == ' ' || *p == '\t') {
            p++;
        }
        size_t len = strlen(p);
        while (len > 0 && (p[len - 1] == '\n' || p[len - 1] == '\r' ||
                           p[len - 1] == ' ' || p[len - 1] == '\t')) {
            p[--len] = '\0';
        }
        if (*p == '\0' || p[0] == '#') {
            continue;
        }

        total_cmds++;
        if (total_cmds <= MAX_LINHAS_PREVIA) {
            printf("> %s\n", p);
        }
    }

    if (total_cmds > MAX_LINHAS_PREVIA) {
        printf("... total de %zu comandos\n", total_cmds);
    }
    putchar('\n');

    fclose(arquivo);
}

/* Toca cada pagina de 4 KB para o SO alocar quadros fisicos reais na RAM. */
static void preencher_paginas_do_bloco(Simulador *sim, int id_bloco) {
    const Bloco *bloco = sim_buscar_bloco_por_id(sim, id_bloco);
    if (bloco == NULL) {
        return;
    }

    uint8_t padrao = (uint8_t)(id_bloco & 0xFF);
    for (size_t off = 0; off < bloco->tamanho; off += TAMANHO_PAGINA_NORMAL) {
        sim->memoria[bloco->inicio + off] = (uint8_t)(padrao ^ (off >> 12));
    }
    sim->memoria[bloco->inicio + bloco->tamanho - 1] = padrao;
}

static size_t coletar_enderecos_de_paginas(const Simulador *sim,
                                           size_t *paginas,
                                           size_t max_paginas) {
    size_t qtd = 0;
    for (size_t i = 0; i < sim->qtd_blocos; i++) {
        const Bloco *bloco = &sim->blocos[i];
        if (bloco->livre) {
            continue;
        }
        for (size_t off = 0;
             off + TAMANHO_PAGINA_NORMAL <= bloco->tamanho && qtd < max_paginas;
             off += TAMANHO_PAGINA_NORMAL) {
            paginas[qtd++] = bloco->inicio + off;
        }
    }
    return qtd;
}

/* Usa passo primo e o byte lido para evitar prefetcher e divisao por %. */
static uint64_t executar_acessos_espalhados(Simulador *sim,
                                            const size_t *paginas,
                                            size_t qtd_paginas,
                                            size_t qtd_acessos,
                                            uint64_t *rng,
                                            uint64_t checksum_atual) {
    if (qtd_paginas == 0 || qtd_acessos == 0) {
        return checksum_atual;
    }

    size_t idx = (size_t)(proximo_aleatorio(rng) % qtd_paginas);
    uint8_t ultimo_lido = (uint8_t)(checksum_atual & 0xFF);

    for (size_t i = 0; i < qtd_acessos; i++) {
        uint8_t ruido = (uint8_t)proximo_aleatorio(rng);
        idx += PASSO_PAGINA_PRIMO + (size_t)ultimo_lido + (size_t)ruido;
        while (idx >= qtd_paginas) {
            idx -= qtd_paginas;
        }

        size_t pos = paginas[idx];

        uint8_t valor = sim->memoria[pos];
        ultimo_lido = valor;
        checksum_atual = (checksum_atual * 1315423911ULL) ^ valor;
    }

    return checksum_atual;
}

static ResultadoExecucao executar_comandos(const ListaComandos *lista, ModoMemoria modo) {
    ResultadoExecucao res;
    memset(&res, 0, sizeof(res));
    res.modo = modo;

    Simulador sim;
    sim_preparar(&sim);

    size_t *paginas = NULL;
    size_t max_paginas = 0;
    uint64_t rng = SEMENTE_FIXA;
    uint64_t checksum = 0;
    bool viu_acessar = false;

    struct timespec t_inicio, t_primeiro_acesso, t_fim;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t_inicio);
    t_primeiro_acesso = t_inicio;

    for (size_t i = 0; i < lista->qtd; i++) {
        const ComandoRoteiro *cmd = &lista->itens[i];

        if (cmd->tipo == CMD_INIT) {
            if (!sim_init(&sim, cmd->valor, modo)) {
                free(paginas);
                sim_destruir(&sim);
                return res;
            }
            free(paginas);
            max_paginas = cmd->valor / TAMANHO_PAGINA_NORMAL;
            paginas = (max_paginas > 0) ? malloc(max_paginas * sizeof(size_t)) : NULL;
            if (max_paginas > 0 && paginas == NULL) {
                sim_destruir(&sim);
                return res;
            }
            continue;
        }

        if (!sim.inicializado) {
            free(paginas);
            return res;
        }

        switch (cmd->tipo) {
        case CMD_ALLOC: {
            int id = sim_alloc(&sim, cmd->valor, cmd->alg);
            if (id > 0) {
                res.total_alocacoes++;
                preencher_paginas_do_bloco(&sim, id);
            }
            break;
        }
        case CMD_FREE_ID:
            if (sim_free_id(&sim, cmd->id)) {
                res.total_liberacoes++;
            }
            break;
        case CMD_FREE_ADDR:
            if (sim_free_addr(&sim, cmd->valor)) {
                res.total_liberacoes++;
            }
            break;
        case CMD_DEFRAG: {
            ResultadoDefrag res_defrag = {0, 0};
            if (sim_defrag(&sim, cmd->defrag, &res_defrag)) {
                res.bytes_defrag += res_defrag.bytes_deslocados;
            }
            break;
        }
        case CMD_ACESSAR:
            if (!viu_acessar) {
                clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t_primeiro_acesso);
                viu_acessar = true;
            }
            if (paginas != NULL) {
                size_t qtd_paginas = coletar_enderecos_de_paginas(&sim, paginas, max_paginas);
                checksum = executar_acessos_espalhados(&sim, paginas, qtd_paginas,
                                                       cmd->valor, &rng, checksum);
            }
            break;
        case CMD_STATS:
            res.stats_finais = sim_calcular_stats(&sim);
            break;
        case CMD_INIT:
            break;
        }
    }

    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t_fim);
    if (!viu_acessar) {
        t_primeiro_acesso = t_fim;
    }

    if (sim.inicializado) {
        res.tamanho_mb = sim.tamanho_total / (1024ULL * 1024ULL);
        res.hugepages_kb = mem_ler_hugepages_kb(sim.memoria);
        res.stats_finais = sim_calcular_stats(&sim);
        res.sucesso = true;
    }

    res.tempo_init_ms = diferenca_ms(t_inicio, t_primeiro_acesso);
    res.tempo_acessos_ms = diferenca_ms(t_primeiro_acesso, t_fim);
    res.tempo_total_ms = diferenca_ms(t_inicio, t_fim);
    res.checksum = checksum;

    free(paginas);
    sim_destruir(&sim);
    return res;
}

ResultadoExecucao executar_teste_arquivo(const char *caminho, ModoMemoria modo) {
    ResultadoExecucao res;
    memset(&res, 0, sizeof(res));
    res.modo = modo;

    ListaComandos lista;
    if (!carregar_comandos_arquivo(caminho, &lista)) {
        return res;
    }

    res = executar_comandos(&lista, modo);
    free(lista.itens);
    return res;
}

static void imprimir_linha_resultado(const ResultadoExecucao *r) {
    size_t huge_mb = (r->hugepages_kb + 512) / 1024;
    printf("%-12s | %8.2f ms | %8.2f ms | %8.2f ms | %7zu MB\n",
           mem_nome_modo(r->modo),
           r->tempo_init_ms,
           r->tempo_acessos_ms,
           r->tempo_total_ms,
           huge_mb);
}

bool comparar_desempenho_arquivo(const char *caminho, bool mostrar_previa) {
    ListaComandos lista;
    if (!carregar_comandos_arquivo(caminho, &lista)) {
        return false;
    }

    printf("\n====================================================================\n");
    printf("Comparativo: %s\n", caminho);
    printf("====================================================================\n");
    if (mostrar_previa) {
        imprimir_previa_arquivo(caminho);
    }

    ResultadoExecucao normal = executar_comandos(&lista, MEM_NORMAL);
    ResultadoExecucao huge = executar_comandos(&lista, MEM_HUGEPAGES);
    free(lista.itens);

    if (!normal.sucesso || !huge.sucesso) {
        printf("Erro: falha ao executar o roteiro '%s'.\n", caminho);
        return false;
    }

    printf("%-12s | %11s | %11s | %11s | %10s\n",
           "Versao", "Alocacao", "Execucao", "Tempo Total", "Huge Pages");
    printf("-------------+-------------+-------------+-------------+-----------\n");
    imprimir_linha_resultado(&normal);
    imprimir_linha_resultado(&huge);
    printf("====================================================================\n");

    const Estatisticas *st = &huge.stats_finais;
    printf("Estado final: Ocupado %zu B | Livre %zu B | Buracos: %zu | Uso: %.2f%%\n",
           st->bytes_ocupados, st->bytes_livres, st->qtd_buracos, st->uso_efetivo_pct);

    if (huge.bytes_defrag >= 1024ULL * 1024ULL) {
        printf("Operacoes: %zu allocs, %zu frees, %.2f MB movidos no defrag\n",
               huge.total_alocacoes, huge.total_liberacoes,
               (double)huge.bytes_defrag / (1024.0 * 1024.0));
    } else {
        printf("Operacoes: %zu allocs, %zu frees, %zu B movidos no defrag\n",
               huge.total_alocacoes, huge.total_liberacoes, huge.bytes_defrag);
    }

    if (huge.tempo_total_ms > 0.0 && normal.tempo_total_ms > 0.0) {
        double diferenca = normal.tempo_total_ms - huge.tempo_total_ms;
        double ganho_pct = (diferenca / normal.tempo_total_ms) * 100.0;

        printf("Diferenca: %.2f ms\n", diferenca);
        printf("Melhora com Huge Pages: %.2f%%\n", ganho_pct);
    }

    if (huge.tamanho_mb >= 2 && huge.hugepages_kb == 0) {
        printf("Aviso: o Linux nao alocou Huge Pages para este teste.\n");
    }

    return (normal.checksum == huge.checksum);
}
