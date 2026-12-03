#include "simulador.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CAPACIDADE_INICIAL_BLOCOS 32
#define LIMITE_MAPA_VISUAL_BYTES 1024
#define LIMITE_LISTA_BLOCOS_ATIVOS 32

static bool garantir_capacidade_blocos(Simulador *sim, size_t capacidade_minima) {
    if (sim->capacidade_blocos >= capacidade_minima) {
        return true;
    }

    size_t nova_capacidade = sim->capacidade_blocos;
    if (nova_capacidade == 0) {
        nova_capacidade = CAPACIDADE_INICIAL_BLOCOS;
    }
    while (nova_capacidade < capacidade_minima) {
        if (nova_capacidade > SIZE_MAX / 2) {
            return false;
        }
        nova_capacidade *= 2;
    }

    Bloco *novo_vetor = realloc(sim->blocos, nova_capacidade * sizeof(Bloco));
    if (novo_vetor == NULL) {
        return false;
    }

    sim->blocos = novo_vetor;
    sim->capacidade_blocos = nova_capacidade;
    return true;
}

static ptrdiff_t escolher_buraco_next_fit(const Simulador *sim, size_t tamanho_bytes) {
    size_t indice_inicial = 0;

    for (size_t i = 0; i < sim->qtd_blocos; i++) {
        const Bloco *bloco = &sim->blocos[i];
        size_t fim_do_bloco = bloco->inicio + bloco->tamanho;
        if (bloco->livre && fim_do_bloco > sim->ponteiro_next_fit) {
            indice_inicial = i;
            break;
        }
    }

    for (size_t passo = 0; passo < sim->qtd_blocos; passo++) {
        size_t idx = (indice_inicial + passo) % sim->qtd_blocos;
        const Bloco *bloco = &sim->blocos[idx];
        if (bloco->livre && bloco->tamanho >= tamanho_bytes) {
            return (ptrdiff_t)idx;
        }
    }

    return -1;
}

static ptrdiff_t escolher_indice_buraco(const Simulador *sim,
                                        size_t tamanho_bytes,
                                        AlgoritmoFit alg) {
    if (alg == FIT_NEXT) {
        return escolher_buraco_next_fit(sim, tamanho_bytes);
    }

    ptrdiff_t melhor_idx = -1;

    for (size_t i = 0; i < sim->qtd_blocos; i++) {
        const Bloco *candidato = &sim->blocos[i];
        bool cabe = candidato->livre && (candidato->tamanho >= tamanho_bytes);
        if (!cabe) {
            continue;
        }

        if (alg == FIT_FIRST) {
            return (ptrdiff_t)i;
        }

        if (melhor_idx < 0) {
            melhor_idx = (ptrdiff_t)i;
            continue;
        }

        size_t tamanho_melhor = sim->blocos[melhor_idx].tamanho;
        bool eh_melhor_escolha =
            (alg == FIT_BEST && candidato->tamanho < tamanho_melhor) ||
            (alg == FIT_WORST && candidato->tamanho > tamanho_melhor);

        if (eh_melhor_escolha) {
            melhor_idx = (ptrdiff_t)i;
        }
    }

    return melhor_idx;
}

static void remover_bloco_no_indice(Simulador *sim, size_t idx) {
    size_t elementos_a_frente = sim->qtd_blocos - idx - 1;
    if (elementos_a_frente > 0) {
        memmove(&sim->blocos[idx], &sim->blocos[idx + 1],
                elementos_a_frente * sizeof(Bloco));
    }
    sim->qtd_blocos--;
}

static void liberar_e_coalescer(Simulador *sim, size_t idx) {
    sim->blocos[idx].livre = true;
    sim->blocos[idx].id = 0;

    /* Funde primeiro a direita para nao deslocar idx antes de checar a esquerda. */
    bool tem_direita_livre = (idx + 1 < sim->qtd_blocos) && sim->blocos[idx + 1].livre;
    if (tem_direita_livre) {
        sim->blocos[idx].tamanho += sim->blocos[idx + 1].tamanho;
        remover_bloco_no_indice(sim, idx + 1);
    }

    bool tem_esquerda_livre = (idx > 0) && sim->blocos[idx - 1].livre;
    if (tem_esquerda_livre) {
        sim->blocos[idx - 1].tamanho += sim->blocos[idx].tamanho;
        remover_bloco_no_indice(sim, idx);
    }
}

static size_t calcular_custo_defrag_para_k(const Bloco *alocados,
                                           size_t qtd_alocados,
                                           size_t tamanho_total,
                                           size_t k) {
    size_t bytes_deslocados = 0;

    size_t cursor_inicio = 0;
    for (size_t i = 0; i < k; i++) {
        if (alocados[i].inicio != cursor_inicio) {
            bytes_deslocados += alocados[i].tamanho;
        }
        cursor_inicio += alocados[i].tamanho;
    }

    size_t cursor_fim = tamanho_total;
    for (size_t i = qtd_alocados; i > k; i--) {
        size_t idx = i - 1;
        size_t nova_pos = cursor_fim - alocados[idx].tamanho;
        if (alocados[idx].inicio != nova_pos) {
            bytes_deslocados += alocados[idx].tamanho;
        }
        cursor_fim = nova_pos;
    }

    return bytes_deslocados;
}

static size_t escolher_corte_defrag(const Bloco *alocados,
                                    size_t qtd_alocados,
                                    size_t tamanho_total,
                                    OpcaoDefrag opt) {
    if (opt == DEFRAG_INIT) {
        return 0;
    }
    if (opt == DEFRAG_END) {
        return qtd_alocados;
    }

    size_t melhor_k = 0;
    size_t menor_custo = SIZE_MAX;

    for (size_t k = 0; k <= qtd_alocados; k++) {
        size_t custo = calcular_custo_defrag_para_k(alocados, qtd_alocados,
                                                    tamanho_total, k);
        /* Em empate de custo, vence o maior k. */
        if (custo <= menor_custo) {
            menor_custo = custo;
            melhor_k = k;
        }
    }

    return melhor_k;
}

void sim_preparar(Simulador *sim) {
    if (sim != NULL) {
        memset(sim, 0, sizeof(*sim));
    }
}

bool sim_init(Simulador *sim, size_t tamanho_bytes, ModoMemoria modo) {
    if (sim == NULL || tamanho_bytes == 0) {
        return false;
    }

    if (sim->inicializado) {
        sim_destruir(sim);
    }

    size_t tam_mapeado = 0;
    uint8_t *buffer = mem_alocar(tamanho_bytes, modo, &tam_mapeado);
    if (buffer == NULL) {
        return false;
    }

    Bloco *vetor_blocos = malloc(CAPACIDADE_INICIAL_BLOCOS * sizeof(Bloco));
    if (vetor_blocos == NULL) {
        mem_liberar(buffer, tam_mapeado);
        return false;
    }

    vetor_blocos[0] = (Bloco){
        .id = 0,
        .inicio = 0,
        .tamanho = tamanho_bytes,
        .livre = true
    };

    sim->memoria = buffer;
    sim->tamanho_total = tamanho_bytes;
    sim->tamanho_mapeado = tam_mapeado;
    sim->modo = modo;
    sim->blocos = vetor_blocos;
    sim->qtd_blocos = 1;
    sim->capacidade_blocos = CAPACIDADE_INICIAL_BLOCOS;
    sim->proximo_id = 1;
    sim->ponteiro_next_fit = 0;
    sim->inicializado = true;

    return true;
}

void sim_destruir(Simulador *sim) {
    if (sim == NULL) {
        return;
    }

    mem_liberar(sim->memoria, sim->tamanho_mapeado);
    free(sim->blocos);
    memset(sim, 0, sizeof(*sim));
}

int sim_alloc(Simulador *sim, size_t tamanho_bytes, AlgoritmoFit alg) {
    bool entrada_invalida = (sim == NULL) || (!sim->inicializado) || (tamanho_bytes == 0);
    if (entrada_invalida) {
        return -1;
    }

    ptrdiff_t idx_buraco = escolher_indice_buraco(sim, tamanho_bytes, alg);
    if (idx_buraco < 0) {
        return -1;
    }

    size_t idx = (size_t)idx_buraco;
    Bloco buraco_original = sim->blocos[idx];
    bool precisa_dividir = (buraco_original.tamanho > tamanho_bytes);

    if (precisa_dividir && !garantir_capacidade_blocos(sim, sim->qtd_blocos + 1)) {
        return -1;
    }

    int novo_id = sim->proximo_id;
    sim->proximo_id++;

    if (precisa_dividir) {
        size_t elementos_a_frente = sim->qtd_blocos - idx - 1;
        if (elementos_a_frente > 0) {
            memmove(&sim->blocos[idx + 2], &sim->blocos[idx + 1],
                    elementos_a_frente * sizeof(Bloco));
        }

        sim->blocos[idx + 1] = (Bloco){
            .id = 0,
            .inicio = buraco_original.inicio + tamanho_bytes,
            .tamanho = buraco_original.tamanho - tamanho_bytes,
            .livre = true
        };
        sim->qtd_blocos++;
    }

    sim->blocos[idx] = (Bloco){
        .id = novo_id,
        .inicio = buraco_original.inicio,
        .tamanho = tamanho_bytes,
        .livre = false
    };

    sim->ponteiro_next_fit = buraco_original.inicio + tamanho_bytes;
    return novo_id;
}

bool sim_free_id(Simulador *sim, int id) {
    bool entrada_invalida = (sim == NULL) || (!sim->inicializado) || (id <= 0);
    if (entrada_invalida) {
        return false;
    }

    for (size_t i = 0; i < sim->qtd_blocos; i++) {
        if (!sim->blocos[i].livre && sim->blocos[i].id == id) {
            liberar_e_coalescer(sim, i);
            return true;
        }
    }

    return false;
}

bool sim_free_addr(Simulador *sim, size_t endereco) {
    if (sim == NULL || !sim->inicializado) {
        return false;
    }

    for (size_t i = 0; i < sim->qtd_blocos; i++) {
        if (!sim->blocos[i].livre && sim->blocos[i].inicio == endereco) {
            liberar_e_coalescer(sim, i);
            return true;
        }
    }

    return false;
}

bool sim_defrag(Simulador *sim, OpcaoDefrag opt, ResultadoDefrag *resultado) {
    if (sim == NULL || !sim->inicializado) {
        return false;
    }

    ResultadoDefrag resumo = {0, 0};

    Bloco *alocados = malloc(sim->qtd_blocos * sizeof(Bloco));
    if (alocados == NULL) {
        return false;
    }

    size_t qtd_alocados = 0;
    size_t bytes_ocupados = 0;
    for (size_t i = 0; i < sim->qtd_blocos; i++) {
        if (!sim->blocos[i].livre) {
            alocados[qtd_alocados++] = sim->blocos[i];
            bytes_ocupados += sim->blocos[i].tamanho;
        }
    }

    size_t bytes_livres = sim->tamanho_total - bytes_ocupados;
    if (qtd_alocados == 0 || bytes_livres == 0) {
        free(alocados);
        sim->ponteiro_next_fit = 0;
        if (resultado != NULL) {
            *resultado = resumo;
        }
        return true;
    }

    size_t k = escolher_corte_defrag(alocados, qtd_alocados, sim->tamanho_total, opt);

    /* Os k primeiros blocos so recuam; mover da esquerda para a direita evita sobrescrita. */
    size_t cursor_inicio = 0;
    for (size_t i = 0; i < k; i++) {
        size_t pos_antiga = alocados[i].inicio;
        size_t tam = alocados[i].tamanho;
        if (pos_antiga != cursor_inicio) {
            memmove(sim->memoria + cursor_inicio, sim->memoria + pos_antiga, tam);
            resumo.blocos_movidos++;
            resumo.bytes_deslocados += tam;
            alocados[i].inicio = cursor_inicio;
        }
        cursor_inicio += tam;
    }

    /* Os restantes so avancam; mover da direita para a esquerda evita sobrescrita. */
    size_t cursor_fim = sim->tamanho_total;
    for (size_t i = qtd_alocados; i > k; i--) {
        size_t idx = i - 1;
        size_t pos_antiga = alocados[idx].inicio;
        size_t tam = alocados[idx].tamanho;
        size_t nova_pos = cursor_fim - tam;
        if (pos_antiga != nova_pos) {
            memmove(sim->memoria + nova_pos, sim->memoria + pos_antiga, tam);
            resumo.blocos_movidos++;
            resumo.bytes_deslocados += tam;
            alocados[idx].inicio = nova_pos;
        }
        cursor_fim = nova_pos;
    }

    size_t idx_destino = 0;
    for (size_t i = 0; i < k; i++) {
        sim->blocos[idx_destino++] = alocados[i];
    }

    sim->blocos[idx_destino++] = (Bloco){
        .id = 0,
        .inicio = cursor_inicio,
        .tamanho = bytes_livres,
        .livre = true
    };

    for (size_t i = k; i < qtd_alocados; i++) {
        sim->blocos[idx_destino++] = alocados[i];
    }

    sim->qtd_blocos = idx_destino;
    sim->ponteiro_next_fit = 0;

    free(alocados);

    if (resultado != NULL) {
        *resultado = resumo;
    }
    return true;
}

Estatisticas sim_calcular_stats(const Simulador *sim) {
    Estatisticas stats = {0, 0, 0, 0, 0, 0.0};
    if (sim == NULL || !sim->inicializado) {
        return stats;
    }

    stats.tamanho_total = sim->tamanho_total;

    for (size_t i = 0; i < sim->qtd_blocos; i++) {
        const Bloco *bloco = &sim->blocos[i];
        if (bloco->livre) {
            stats.bytes_livres += bloco->tamanho;
            stats.qtd_buracos++;
            if (bloco->tamanho > stats.maior_buraco) {
                stats.maior_buraco = bloco->tamanho;
            }
        } else {
            stats.bytes_ocupados += bloco->tamanho;
        }
    }

    if (stats.tamanho_total > 0) {
        stats.uso_efetivo_pct =
            ((double)stats.bytes_ocupados / (double)stats.tamanho_total) * 100.0;
    }

    return stats;
}

void sim_imprimir_stats(const Simulador *sim) {
    if (sim == NULL || !sim->inicializado) {
        printf("Erro: memoria nao inicializada. Use 'init <tamanho>' primeiro.\n");
        return;
    }

    Estatisticas stats = sim_calcular_stats(sim);
    printf("== Estatisticas ==\n");
    printf("Tamanho total: %zu bytes\n", stats.tamanho_total);
    printf("Ocupado: %zu bytes | Livre: %zu bytes\n",
           stats.bytes_ocupados, stats.bytes_livres);
    printf("Buracos (fragmentacao externa): %zu\n", stats.qtd_buracos);
    printf("Maior buraco livre: %zu bytes\n", stats.maior_buraco);
    printf("Uso efetivo: %.2f%%\n", stats.uso_efetivo_pct);
}

static char simbolo_do_bloco(int id) {
    if (id >= 1 && id <= 9) {
        return (char)('0' + id);
    }
    return (char)('A' + ((id - 10) % 26));
}

void sim_imprimir_mapa(const Simulador *sim) {
    if (sim == NULL || !sim->inicializado) {
        printf("Erro: memoria nao inicializada. Use 'init <tamanho>' primeiro.\n");
        return;
    }

    printf("Mapa de Memoria (%zu bytes)\n", sim->tamanho_total);

    if (sim->tamanho_total <= LIMITE_MAPA_VISUAL_BYTES) {
        for (size_t i = 0; i < sim->tamanho_total + 2; i++) {
            putchar('-');
        }
        putchar('\n');

        putchar('[');
        for (size_t i = 0; i < sim->qtd_blocos; i++) {
            char simbolo = sim->blocos[i].livre ? '.' : '#';
            for (size_t b = 0; b < sim->blocos[i].tamanho; b++) {
                putchar(simbolo);
            }
        }
        printf("]\n");

        putchar('[');
        for (size_t i = 0; i < sim->qtd_blocos; i++) {
            char simbolo = sim->blocos[i].livre ? '.' : simbolo_do_bloco(sim->blocos[i].id);
            for (size_t b = 0; b < sim->blocos[i].tamanho; b++) {
                putchar(simbolo);
            }
        }
        printf("]\n");

        for (size_t i = 0; i < sim->tamanho_total + 2; i++) {
            putchar('-');
        }
        putchar('\n');
    } else {
        printf("Mapa omitido para memorias maiores que %d bytes.\n",
               LIMITE_MAPA_VISUAL_BYTES);
    }

    printf("Blocos ativos:");
    size_t qtd_ativos = 0;
    for (size_t i = 0; i < sim->qtd_blocos; i++) {
        if (!sim->blocos[i].livre) {
            if (qtd_ativos < LIMITE_LISTA_BLOCOS_ATIVOS) {
                printf("%s [id=%d] @%zu +%zuB (usado=%zuB)",
                       (qtd_ativos > 0) ? " |" : "",
                       sim->blocos[i].id,
                       sim->blocos[i].inicio,
                       sim->blocos[i].tamanho,
                       sim->blocos[i].tamanho);
            }
            qtd_ativos++;
        }
    }
    if (qtd_ativos == 0) {
        printf(" nenhum");
    } else if (qtd_ativos > LIMITE_LISTA_BLOCOS_ATIVOS) {
        printf(" | ... e mais %zu blocos", qtd_ativos - LIMITE_LISTA_BLOCOS_ATIVOS);
    }
    putchar('\n');

    sim_imprimir_stats(sim);
}

const Bloco *sim_buscar_bloco_por_id(const Simulador *sim, int id) {
    if (sim == NULL || !sim->inicializado || id <= 0) {
        return NULL;
    }

    for (size_t i = 0; i < sim->qtd_blocos; i++) {
        if (!sim->blocos[i].livre && sim->blocos[i].id == id) {
            return &sim->blocos[i];
        }
    }
    return NULL;
}
