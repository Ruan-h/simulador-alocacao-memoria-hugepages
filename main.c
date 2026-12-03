#include "comparador.h"
#include "simulador.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ARQUIVO_TESTE_DESEMPENHO "testes/04_desempenho.cmd"

static bool ler_inteiro_positivo(const char *texto, size_t *saida) {
    if (texto == NULL || *texto == '\0' || *texto == '-') {
        return false;
    }
    char *fim = NULL;
    unsigned long long valor = strtoull(texto, &fim, 10);
    if (*fim != '\0' || valor == 0) {
        return false;
    }
    *saida = (size_t)valor;
    return true;
}

static bool ler_tamanho_nao_negativo(const char *texto, size_t *saida) {
    if (texto == NULL || *texto == '\0' || *texto == '-') {
        return false;
    }
    char *fim = NULL;
    unsigned long long valor = strtoull(texto, &fim, 10);
    if (*fim != '\0') {
        return false;
    }
    *saida = (size_t)valor;
    return true;
}

static char *limpar_espacos(char *texto) {
    while (*texto == ' ' || *texto == '\t') {
        texto++;
    }
    size_t len = strlen(texto);
    while (len > 0 && (texto[len - 1] == '\n' || texto[len - 1] == '\r' ||
                       texto[len - 1] == ' ' || texto[len - 1] == '\t')) {
        texto[--len] = '\0';
    }
    return texto;
}

static bool converter_algoritmo(const char *nome, AlgoritmoFit *alg) {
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

static bool converter_defrag(const char *nome, OpcaoDefrag *opt) {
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

static void imprimir_ajuda_cli(void) {
    printf("Comandos disponiveis:\n");
    printf("  init <tamanho> [normal|huge]         Inicializa memoria\n");
    printf("  alloc <tamanho> <first|best|worst|next>\n");
    printf("  freeid <id>                          Libera bloco pelo ID\n");
    printf("  freeaddr <endereco>                  Libera bloco pelo endereco inicial\n");
    printf("  defrag <init|end|opt>                Compacta memoria e move bytes reais\n");
    printf("  show                                 Exibe mapa visual, blocos e stats\n");
    printf("  stats                                Exibe estatisticas de fragmentacao\n");
    printf("  quit / exit                          Volta / encerra a CLI\n");
}

static void processar_comando(Simulador *sim,
                              char *linha,
                              ModoMemoria modo_padrao_init,
                              bool *continuar) {
    char *cmd = strtok(linha, " \t\r\n");
    if (cmd == NULL || cmd[0] == '#') {
        return;
    }

    if (strcmp(cmd, "quit") == 0 || strcmp(cmd, "exit") == 0) {
        *continuar = false;
        return;
    }
    if (strcmp(cmd, "help") == 0) {
        imprimir_ajuda_cli();
        return;
    }

    if (strcmp(cmd, "init") == 0) {
        char *arg_tam = strtok(NULL, " \t\r\n");
        char *arg_modo = strtok(NULL, " \t\r\n");
        size_t tamanho = 0;

        if (!ler_inteiro_positivo(arg_tam, &tamanho)) {
            printf("Erro: uso esperado -> init <tamanho> [normal|huge]\n");
            return;
        }

        ModoMemoria modo = modo_padrao_init;
        if (arg_modo != NULL && strcmp(arg_modo, "normal") == 0) {
            modo = MEM_NORMAL;
        } else if (arg_modo != NULL && strcmp(arg_modo, "huge") == 0) {
            modo = MEM_HUGEPAGES;
        } else if (arg_modo != NULL) {
            printf("Erro: modo invalido '%s'. Use normal ou huge.\n", arg_modo);
            return;
        }

        if (sim_init(sim, tamanho, modo)) {
            printf("Memoria inicializada com %zu bytes\n", tamanho);
        } else {
            printf("Erro: falha ao alocar memoria no sistema operacional\n");
        }
        return;
    }

    if (!sim->inicializado) {
        printf("Erro: memoria nao inicializada. Use 'init <tamanho>' primeiro.\n");
        return;
    }

    if (strcmp(cmd, "alloc") == 0) {
        char *arg_tam = strtok(NULL, " \t\r\n");
        char *arg_alg = strtok(NULL, " \t\r\n");
        size_t tamanho = 0;
        AlgoritmoFit alg = FIT_FIRST;

        if (!ler_inteiro_positivo(arg_tam, &tamanho) ||
            !converter_algoritmo(arg_alg, &alg)) {
            printf("Erro: uso esperado -> alloc <tamanho> <first|best|worst|next>\n");
            return;
        }

        int id = sim_alloc(sim, tamanho, alg);
        if (id < 0) {
            Estatisticas stats = sim_calcular_stats(sim);
            printf("Erro: sem espaco contiguo para %zu bytes | livre total: %zu | maior buraco: %zu\n",
                   tamanho, stats.bytes_livres, stats.maior_buraco);
        } else {
            const Bloco *b = sim_buscar_bloco_por_id(sim, id);
            printf("Alocado id=%d @%zu +%zuB - %s\n",
                   id, b->inicio, b->tamanho, arg_alg);
        }
    } else if (strcmp(cmd, "freeid") == 0) {
        char *arg_id = strtok(NULL, " \t\r\n");
        size_t id_lido = 0;
        if (!ler_inteiro_positivo(arg_id, &id_lido)) {
            printf("Erro: uso esperado -> freeid <id>\n");
            return;
        }
        if (sim_free_id(sim, (int)id_lido)) {
            printf("Bloco id=%zu liberado\n", id_lido);
        } else {
            printf("Erro: id %zu inexistente\n", id_lido);
        }
    } else if (strcmp(cmd, "freeaddr") == 0) {
        char *arg_addr = strtok(NULL, " \t\r\n");
        size_t addr = 0;
        if (!ler_tamanho_nao_negativo(arg_addr, &addr)) {
            printf("Erro: uso esperado -> freeaddr <endereco>\n");
            return;
        }
        if (sim_free_addr(sim, addr)) {
            printf("Bloco no endereco @%zu liberado\n", addr);
        } else {
            printf("Erro: nenhum bloco alocado inicia no endereco %zu\n", addr);
        }
    } else if (strcmp(cmd, "defrag") == 0) {
        char *arg_opt = strtok(NULL, " \t\r\n");
        OpcaoDefrag opt = DEFRAG_END;
        if (!converter_defrag(arg_opt, &opt)) {
            printf("Erro: uso esperado -> defrag <init|end|opt>\n");
            return;
        }
        ResultadoDefrag res = {0, 0};
        if (sim_defrag(sim, opt, &res)) {
            printf("Defrag %s: %zu blocos movidos, %zu bytes deslocados\n",
                   arg_opt, res.blocos_movidos, res.bytes_deslocados);
        }
    } else if (strcmp(cmd, "show") == 0) {
        sim_imprimir_mapa(sim);
    } else if (strcmp(cmd, "stats") == 0) {
        sim_imprimir_stats(sim);
    } else {
        printf("Comando desconhecido '%s'. Digite 'help'.\n", cmd);
    }
}

static int executar_cli(void) {
    Simulador sim;
    sim_preparar(&sim);

    printf("Modo CLI. Digite 'help' para ver os comandos.\n");

    char linha[256];
    bool continuar = true;
    while (continuar) {
        printf("> ");
        fflush(stdout);
        if (fgets(linha, sizeof(linha), stdin) == NULL) {
            break;
        }
        processar_comando(&sim, linha, MEM_HUGEPAGES, &continuar);
    }

    sim_destruir(&sim);
    return 0;
}

static int executar_roteiro(const char *caminho, ModoMemoria modo) {
    FILE *arquivo = fopen(caminho, "r");
    if (arquivo == NULL) {
        printf("Erro: nao foi possivel abrir o arquivo '%s'.\n", caminho);
        return 1;
    }

    printf("\n=== Roteiro: %s ===\n", caminho);

    Simulador sim;
    sim_preparar(&sim);

    char linha[256];
    bool continuar = true;
    while (continuar && fgets(linha, sizeof(linha), arquivo) != NULL) {
        char *limpa = limpar_espacos(linha);
        if (*limpa == '\0' || limpa[0] == '#') {
            continue;
        }
        printf("> %s\n", limpa);
        processar_comando(&sim, limpa, modo, &continuar);
    }

    sim_destruir(&sim);
    fclose(arquivo);
    return 0;
}

static bool verificar(bool condicao, const char *descricao) {
    if (!condicao) {
        printf("  [FALHOU] %s\n", descricao);
        return false;
    }
    return true;
}

static bool teste_exemplo_64_bytes(void) {
    bool ok = true;
    Simulador sim;
    sim_preparar(&sim);

    ok &= verificar(sim_init(&sim, 64, MEM_NORMAL), "init 64");
    int id1 = sim_alloc(&sim, 10, FIT_FIRST);
    int id2 = sim_alloc(&sim, 8, FIT_FIRST);
    ok &= verificar(id1 == 1 && id2 == 2, "ids sequenciais 1 e 2");
    ok &= verificar(sim_free_id(&sim, 2), "freeid 2");
    int id3 = sim_alloc(&sim, 6, FIT_BEST);
    ok &= verificar(id3 == 3, "alloc 6 best gera id 3");

    const Bloco *b1 = sim_buscar_bloco_por_id(&sim, 1);
    const Bloco *b3 = sim_buscar_bloco_por_id(&sim, 3);
    ok &= verificar(b1 != NULL && b1->inicio == 0 && b1->tamanho == 10, "bloco 1 em @0 +10B");
    ok &= verificar(b3 != NULL && b3->inicio == 10 && b3->tamanho == 6, "bloco 3 em @10 +6B");

    Estatisticas stats = sim_calcular_stats(&sim);
    ok &= verificar(stats.bytes_ocupados == 16 && stats.bytes_livres == 48, "ocupado 16 / livre 48");
    ok &= verificar(stats.qtd_buracos == 1 && stats.maior_buraco == 48, "1 buraco de 48B");

    sim_destruir(&sim);
    return ok;
}

static bool teste_exemplo_next_fit_32_bytes(void) {
    bool ok = true;
    Simulador sim;
    sim_preparar(&sim);

    ok &= verificar(sim_init(&sim, 32, MEM_NORMAL), "init 32");
    ok &= verificar(sim_alloc(&sim, 8, FIT_NEXT) == 1, "next fit id=1");
    ok &= verificar(sim_alloc(&sim, 8, FIT_NEXT) == 2, "next fit id=2");
    ok &= verificar(sim_alloc(&sim, 8, FIT_NEXT) == 3, "next fit id=3");
    ok &= verificar(sim.ponteiro_next_fit == 24, "ponteiro em @24");

    ok &= verificar(sim_free_id(&sim, 1), "freeid 1");
    ok &= verificar(sim.ponteiro_next_fit == 24, "free nao move ponteiro");

    ok &= verificar(sim_alloc(&sim, 4, FIT_NEXT) == 4, "id=4 aloca em @24");
    ok &= verificar(sim_buscar_bloco_por_id(&sim, 4)->inicio == 24, "id=4 inicio @24");
    ok &= verificar(sim.ponteiro_next_fit == 28, "ponteiro em @28");

    ok &= verificar(sim_alloc(&sim, 6, FIT_NEXT) == 5, "id=5 da a volta para @0");
    ok &= verificar(sim_buscar_bloco_por_id(&sim, 5)->inicio == 0, "id=5 inicio @0");
    ok &= verificar(sim.ponteiro_next_fit == 6, "ponteiro final em @6");

    Estatisticas stats = sim_calcular_stats(&sim);
    ok &= verificar(stats.bytes_ocupados == 26 && stats.bytes_livres == 6, "ocupado 26 / livre 6");
    ok &= verificar(stats.qtd_buracos == 2 && stats.maior_buraco == 4, "2 buracos, maior 4B");

    sim_destruir(&sim);
    return ok;
}

static void preparar_cenario_defrag(Simulador *sim) {
    sim_init(sim, 64, MEM_HUGEPAGES);
    int id1 = sim_alloc(sim, 10, FIT_FIRST);
    sim_alloc(sim, 8, FIT_FIRST);
    int id3 = sim_alloc(sim, 6, FIT_FIRST);

    const Bloco *b1 = sim_buscar_bloco_por_id(sim, id1);
    const Bloco *b3 = sim_buscar_bloco_por_id(sim, id3);
    memset(sim->memoria + b1->inicio, 'A', b1->tamanho);
    memset(sim->memoria + b3->inicio, 'C', b3->tamanho);

    sim_free_id(sim, 2);
}

static bool bloco_tem_bytes_iguais(const Simulador *sim, int id, uint8_t esperado) {
    const Bloco *b = sim_buscar_bloco_por_id(sim, id);
    if (b == NULL) {
        return false;
    }
    for (size_t i = 0; i < b->tamanho; i++) {
        if (sim->memoria[b->inicio + i] != esperado) {
            return false;
        }
    }
    return true;
}

static bool teste_defrag_e_preservacao_de_bytes(void) {
    bool ok = true;
    Simulador sim;
    ResultadoDefrag res;

    sim_preparar(&sim);
    preparar_cenario_defrag(&sim);
    ok &= verificar(sim_defrag(&sim, DEFRAG_INIT, &res), "defrag INIT");
    ok &= verificar(res.blocos_movidos == 2 && res.bytes_deslocados == 16, "INIT move 2 blocos / 16B");
    ok &= verificar(sim_buscar_bloco_por_id(&sim, 1)->inicio == 48, "INIT id=1 em @48");
    ok &= verificar(sim_buscar_bloco_por_id(&sim, 3)->inicio == 58, "INIT id=3 em @58");
    ok &= verificar(bloco_tem_bytes_iguais(&sim, 1, 'A'), "INIT preserva bytes id=1");
    ok &= verificar(bloco_tem_bytes_iguais(&sim, 3, 'C'), "INIT preserva bytes id=3");
    sim_destruir(&sim);

    sim_preparar(&sim);
    preparar_cenario_defrag(&sim);
    ok &= verificar(sim_defrag(&sim, DEFRAG_END, &res), "defrag END");
    ok &= verificar(res.blocos_movidos == 1 && res.bytes_deslocados == 6, "END move 1 bloco / 6B");
    ok &= verificar(sim_buscar_bloco_por_id(&sim, 1)->inicio == 0, "END id=1 em @0");
    ok &= verificar(sim_buscar_bloco_por_id(&sim, 3)->inicio == 10, "END id=3 em @10");
    ok &= verificar(bloco_tem_bytes_iguais(&sim, 3, 'C'), "END preserva bytes id=3");
    sim_destruir(&sim);

    sim_preparar(&sim);
    preparar_cenario_defrag(&sim);
    ok &= verificar(sim_defrag(&sim, DEFRAG_OPT, &res), "defrag OPT");
    ok &= verificar(res.blocos_movidos == 1 && res.bytes_deslocados == 6, "OPT move 1 bloco / 6B");
    ok &= verificar(sim_buscar_bloco_por_id(&sim, 1)->inicio == 0, "OPT desempate k=2 id=1 @0");
    ok &= verificar(sim_buscar_bloco_por_id(&sim, 3)->inicio == 10, "OPT desempate k=2 id=3 @10");
    ok &= verificar(sim.ponteiro_next_fit == 0, "defrag reseta ponteiro Next Fit para 0");
    sim_destruir(&sim);

    return ok;
}

static bool teste_coalescencia_worst_fit_e_erros(void) {
    bool ok = true;
    Simulador sim;
    sim_preparar(&sim);

    sim_init(&sim, 40, MEM_NORMAL);
    sim_alloc(&sim, 10, FIT_FIRST); /* id=1 @0 */
    sim_alloc(&sim, 10, FIT_FIRST); /* id=2 @10 */
    sim_alloc(&sim, 5, FIT_FIRST);  /* id=3 @20 */

    /* Libera extremos e depois o meio para testar coalescencia. */
    ok &= verificar(sim_free_addr(&sim, 0), "freeaddr @0");
    ok &= verificar(sim_free_addr(&sim, 20), "freeaddr @20");
    ok &= verificar(!sim_free_addr(&sim, 12), "freeaddr no meio do bloco falha");
    ok &= verificar(sim_free_id(&sim, 2), "freeid 2 une vizinhos");
    ok &= verificar(sim_calcular_stats(&sim).qtd_buracos == 1, "coalescencia completa gera 1 buraco");
    ok &= verificar(sim_calcular_stats(&sim).maior_buraco == 40, "buraco unido tem 40B");

    sim_alloc(&sim, 10, FIT_FIRST); /* id=4 @0 */
    sim_alloc(&sim, 10, FIT_FIRST); /* id=5 @10 */
    sim_free_id(&sim, 4);           /* buraco @0 +10B e @20 +20B */
    int id_worst = sim_alloc(&sim, 5, FIT_WORST);
    ok &= verificar(id_worst == 6 && sim_buscar_bloco_por_id(&sim, 6)->inicio == 20,
                    "Worst Fit escolhe o maior buraco @20");

    int proximo_antes = sim.proximo_id;
    size_t ptr_antes = sim.ponteiro_next_fit;
    ok &= verificar(sim_alloc(&sim, 100, FIT_WORST) == -1, "alloc maior que memoria falha");
    ok &= verificar(sim.proximo_id == proximo_antes, "falha nao consome id");
    ok &= verificar(sim.ponteiro_next_fit == ptr_antes, "falha nao move ponteiro");
    ok &= verificar(sim_alloc(&sim, 5, FIT_FIRST) == proximo_antes,
                    "proximo alloc apos falha recebe o id preservado");

    sim_destruir(&sim);
    return ok;
}

static bool teste_backend_hugepages(void) {
    bool ok = true;
    size_t tam_mapeado = 0;

    size_t bytes = 4 * 1024 * 1024;
    uint8_t *normal = mem_alocar(bytes, MEM_NORMAL, &tam_mapeado);
    ok &= verificar(normal != NULL, "mem_alocar normal 4 MB");
    if (normal != NULL) {
        memset(normal, 1, bytes);
        ok &= verificar(mem_ler_hugepages_kb(normal) == 0,
                        "MEM_NORMAL nao usa AnonHugePages");
        mem_liberar(normal, tam_mapeado);
    }

    uint8_t *huge = mem_alocar(bytes, MEM_HUGEPAGES, &tam_mapeado);
    ok &= verificar(huge != NULL, "mem_alocar hugepages 4 MB");
    if (huge != NULL) {
        memset(huge, 2, bytes);
        size_t huge_kb = mem_ler_hugepages_kb(huge);
        ok &= verificar(huge_kb > 0, "MEM_HUGEPAGES mapeia AnonHugePages > 0 kB");
        mem_liberar(huge, tam_mapeado);
    }

    return ok;
}

static int executar_testes(void) {
    printf("Executando bateria de testes unitarios...\n");

    struct {
        const char *nome;
        bool (*fn)(void);
    } casos[] = {
        {"Exemplo 64B - First e Best Fit", teste_exemplo_64_bytes},
        {"Exemplo 32B - Next Fit", teste_exemplo_next_fit_32_bytes},
        {"Defrag INIT, END, OPT e memmove", teste_defrag_e_preservacao_de_bytes},
        {"Coalescencia, Worst Fit e erros", teste_coalescencia_worst_fit_e_erros},
        {"Backend Normal vs Huge Pages", teste_backend_hugepages}
    };

    size_t total = sizeof(casos) / sizeof(casos[0]);
    size_t passaram = 0;

    for (size_t i = 0; i < total; i++) {
        bool passou = casos[i].fn();
        printf("[%s] %s\n", passou ? "OK" : "ERRO", casos[i].nome);
        if (passou) {
            passaram++;
        }
    }

    printf("Resumo: %zu/%zu suites passaram.\n", passaram, total);
    return (passaram == total) ? 0 : 1;
}

static bool ler_linha_menu(char *buffer, size_t tamanho) {
    if (fgets(buffer, (int)tamanho, stdin) == NULL) {
        return false;
    }
    return true;
}

static void executar_menu_roteiros(void) {
    static const char *arquivos[] = {
        "testes/01_basico_64b.cmd",
        "testes/02_nextfit_32b.cmd",
        "testes/03_defrag_64b.cmd"
    };

    printf("\n--- Testes do Prof. Trinta ---\n");
    printf("  1 - %s\n", arquivos[0]);
    printf("  2 - %s\n", arquivos[1]);
    printf("  3 - %s\n", arquivos[2]);
    printf("  4 - Rodar todos\n");
    printf("  5 - Outro arquivo\n");
    printf("  0 - Voltar\n");
    printf("Escolha: ");
    fflush(stdout);

    char entrada[256];
    if (!ler_linha_menu(entrada, sizeof(entrada))) {
        return;
    }

    char *opcao = limpar_espacos(entrada);
    if (strcmp(opcao, "0") == 0 || *opcao == '\0') {
        return;
    }

    if (strcmp(opcao, "1") == 0 || strcmp(opcao, "2") == 0 || strcmp(opcao, "3") == 0) {
        size_t idx = (size_t)(opcao[0] - '1');
        if (executar_roteiro(arquivos[idx], MEM_HUGEPAGES) == 0) {
            comparar_desempenho_arquivo(arquivos[idx], false);
        }
        return;
    }

    if (strcmp(opcao, "4") == 0) {
        for (size_t i = 0; i < 3; i++) {
            if (executar_roteiro(arquivos[i], MEM_HUGEPAGES) == 0) {
                comparar_desempenho_arquivo(arquivos[i], false);
            }
        }
        return;
    }

    if (strcmp(opcao, "5") == 0) {
        printf("Caminho do arquivo: ");
        fflush(stdout);
        if (!ler_linha_menu(entrada, sizeof(entrada))) {
            return;
        }
        char *caminho = limpar_espacos(entrada);
        if (*caminho != '\0' && executar_roteiro(caminho, MEM_HUGEPAGES) == 0) {
            comparar_desempenho_arquivo(caminho, false);
        }
        return;
    }

    printf("Opcao invalida.\n");
}

static int executar_menu_principal(void) {
    char entrada[256];

    while (true) {
        printf("\n========================================\n");
        printf("Simulador de Alocacao de Memoria\n");
        printf("========================================\n");
        printf("  1 - Testes do Prof. Trinta\n");
        printf("  2 - Teste de desempenho\n");
        printf("  3 - Modo CLI\n");
        printf("  0 - Sair\n");
        printf("Escolha: ");
        fflush(stdout);

        if (!ler_linha_menu(entrada, sizeof(entrada))) {
            printf("\n");
            break;
        }

        char *opcao = limpar_espacos(entrada);
        if (strcmp(opcao, "0") == 0) {
            break;
        }

        if (strcmp(opcao, "1") == 0) {
            executar_menu_roteiros();
        } else if (strcmp(opcao, "2") == 0) {
            const char *caminho = ARQUIVO_TESTE_DESEMPENHO;
            printf("Arquivo ou Enter para %s: ", ARQUIVO_TESTE_DESEMPENHO);
            fflush(stdout);

            if (ler_linha_menu(entrada, sizeof(entrada))) {
                char *texto_caminho = limpar_espacos(entrada);
                if (*texto_caminho != '\0') {
                    caminho = texto_caminho;
                }
            }
            comparar_desempenho_arquivo(caminho, true);
        } else if (strcmp(opcao, "3") == 0) {
            executar_cli();
        } else {
            printf("Opcao invalida. Escolha entre 0 e 3.\n");
        }
    }

    return 0;
}

static void imprimir_uso(const char *prog) {
    printf("Uso:\n");
    printf("  %s                    Abre o menu interativo\n", prog);
    printf("  %s --comparar [arquivo] Roda teste comparativo usando %s por padrao\n",
           prog, ARQUIVO_TESTE_DESEMPENHO);
    printf("  %s --script <arquivo> Executa um arquivo de comandos\n", prog);
    printf("  %s --cli              Abre a interface interativa de comandos\n", prog);
    printf("  %s --test             Executa as verificacoes automaticas\n", prog);
}

int main(int argc, char *argv[]) {
    if (argc == 1) {
        return executar_menu_principal();
    }

    if (strcmp(argv[1], "--comparar") == 0 || strcmp(argv[1], "--bench") == 0) {
        const char *caminho = (argc >= 3) ? argv[2] : ARQUIVO_TESTE_DESEMPENHO;
        return comparar_desempenho_arquivo(caminho, true) ? 0 : 1;
    }

    if (strcmp(argv[1], "--script") == 0) {
        if (argc < 3) {
            printf("Erro: informe o caminho do arquivo. Ex.: %s --script testes/01_basico_64b.cmd\n",
                   argv[0]);
            return 1;
        }
        if (executar_roteiro(argv[2], MEM_HUGEPAGES) != 0) {
            return 1;
        }
        return comparar_desempenho_arquivo(argv[2], false) ? 0 : 1;
    }

    if (strcmp(argv[1], "--cli") == 0) {
        return executar_cli();
    }

    if (strcmp(argv[1], "--test") == 0) {
        return executar_testes();
    }

    if (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0) {
        imprimir_uso(argv[0]);
        return 0;
    }

    imprimir_uso(argv[0]);
    return 1;
}
