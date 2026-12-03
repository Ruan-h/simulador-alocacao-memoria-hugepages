#ifndef MEMORIA_H
#define MEMORIA_H

#include <stddef.h>

#define TAMANHO_PAGINA_NORMAL ((size_t)4096)
#define TAMANHO_HUGE_PAGE ((size_t)(2 * 1024 * 1024))

typedef enum {
    MEM_NORMAL = 0,
    MEM_HUGEPAGES = 1
} ModoMemoria;

const char *mem_nome_modo(ModoMemoria modo);
void *mem_alocar(size_t bytes_pedidos, ModoMemoria modo, size_t *tamanho_mapeado);
void mem_liberar(void *ptr, size_t tamanho_mapeado);
size_t mem_ler_hugepages_kb(const void *ptr);

#endif
