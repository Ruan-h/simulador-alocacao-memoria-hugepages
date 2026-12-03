#define _GNU_SOURCE

#include "memoria.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

static size_t arredondar_para_multiplo_huge_page(size_t bytes_pedidos) {
    size_t resto = bytes_pedidos % TAMANHO_HUGE_PAGE;
    if (resto == 0) {
        return bytes_pedidos;
    }

    size_t falta_para_completar_pagina = TAMANHO_HUGE_PAGE - resto;
    if (bytes_pedidos > SIZE_MAX - falta_para_completar_pagina) {
        return 0;
    }

    return bytes_pedidos + falta_para_completar_pagina;
}

static uintptr_t alinhar_endereco_para_huge_page(uintptr_t endereco) {
    uintptr_t resto = endereco % TAMANHO_HUGE_PAGE;
    if (resto == 0) {
        return endereco;
    }
    return endereco + (TAMANHO_HUGE_PAGE - resto);
}

const char *mem_nome_modo(ModoMemoria modo) {
    return (modo == MEM_HUGEPAGES) ? "Huge Pages" : "Normal";
}

void *mem_alocar(size_t bytes_pedidos, ModoMemoria modo, size_t *tamanho_mapeado) {
    bool parametros_invalidos = (bytes_pedidos == 0) || (tamanho_mapeado == NULL);
    if (parametros_invalidos) {
        return NULL;
    }

    size_t bytes_em_huge_pages = arredondar_para_multiplo_huge_page(bytes_pedidos);
    size_t limite_para_folga = SIZE_MAX - TAMANHO_HUGE_PAGE;
    bool tamanho_maior_que_suportado = (bytes_em_huge_pages == 0) ||
                                       (bytes_em_huge_pages > limite_para_folga);
    if (tamanho_maior_que_suportado) {
        return NULL;
    }

    if (modo == MEM_HUGEPAGES) {
        void *ptr_hugetlb = mmap(NULL, bytes_em_huge_pages, PROT_READ | PROT_WRITE,
                                 MAP_PRIVATE | MAP_ANONYMOUS | MAP_HUGETLB, -1, 0);
        if (ptr_hugetlb != MAP_FAILED) {
            *tamanho_mapeado = bytes_em_huge_pages;
            return ptr_hugetlb;
        }
    }

    /* Reserva 2 MB extras para alinhar o ponteiro inicial a uma Huge Page. */
    size_t bytes_com_folga = bytes_em_huge_pages + TAMANHO_HUGE_PAGE;
    void *regiao_bruta = mmap(NULL, bytes_com_folga, PROT_READ | PROT_WRITE,
                              MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (regiao_bruta == MAP_FAILED) {
        return NULL;
    }

    uintptr_t endereco_inicial = (uintptr_t)regiao_bruta;
    uintptr_t endereco_alinhado = alinhar_endereco_para_huge_page(endereco_inicial);

    size_t sobra_antes = (size_t)(endereco_alinhado - endereco_inicial);
    size_t sobra_depois = bytes_com_folga - sobra_antes - bytes_em_huge_pages;

    if (sobra_antes > 0) {
        munmap((void *)endereco_inicial, sobra_antes);
    }
    if (sobra_depois > 0) {
        munmap((void *)(endereco_alinhado + bytes_em_huge_pages), sobra_depois);
    }

    void *ptr_alinhado = (void *)endereco_alinhado;
    int conselho = (modo == MEM_HUGEPAGES) ? MADV_HUGEPAGE : MADV_NOHUGEPAGE;
    (void)madvise(ptr_alinhado, bytes_em_huge_pages, conselho);

    *tamanho_mapeado = bytes_em_huge_pages;
    return ptr_alinhado;
}

void mem_liberar(void *ptr, size_t tamanho_mapeado) {
    if (ptr != NULL && tamanho_mapeado > 0) {
        munmap(ptr, tamanho_mapeado);
    }
}

size_t mem_ler_hugepages_kb(const void *ptr) {
    if (ptr == NULL) {
        return 0;
    }

    FILE *arquivo = fopen("/proc/self/smaps", "r");
    if (arquivo == NULL) {
        return 0;
    }

    uintptr_t alvo = (uintptr_t)ptr;
    char linha[512];
    bool esta_na_regiao = false;
    size_t huge_kb = 0;

    while (fgets(linha, sizeof(linha), arquivo) != NULL) {
        unsigned long inicio = 0;
        unsigned long fim = 0;
        char perms[8];

        if (sscanf(linha, "%lx-%lx %7s", &inicio, &fim, perms) == 3) {
            if (esta_na_regiao) {
                break;
            }
            esta_na_regiao = (alvo >= (uintptr_t)inicio && alvo < (uintptr_t)fim);
            continue;
        }

        if (esta_na_regiao) {
            size_t valor_kb = 0;
            if (strncmp(linha, "AnonHugePages:", 14) == 0 &&
                sscanf(linha + 14, " %zu kB", &valor_kb) == 1) {
                huge_kb += valor_kb;
            } else if (strncmp(linha, "Private_Hugetlb:", 16) == 0 &&
                       sscanf(linha + 16, " %zu kB", &valor_kb) == 1) {
                huge_kb += valor_kb;
            }
        }
    }

    fclose(arquivo);
    return huge_kb;
}
