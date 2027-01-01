/**
 * @file pool.h
 * @author you
 * @brief Fixed-size pool allocator exercise.
 *
 * If you've tackled arenas, this one should
 * come naturally to you also. With an arena
 * we handed out variable sized chunks. Well,
 * a memory pool is conceptually similar, except
 * we hand out fixed-size chunks. We can also free
 * chunks and re-use them later!
 *
 * You can't do this in an arena because there is
 * no bookkeeping; no way to know the individual
 * object allocation size, and the pointer just
 * increments. But with memory pools we add an
 * extra bit of bookkeeping called a 'free list'
 * to keep track of the chunks which have been
 * freed. Because everything is fixed-size,
 * this is rather easy and avoids
 * memory fragmentation.
 *
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

typedef enum
{
    POOL_ERR_OK,
    POOL_ERR_ALLOC,
    POOL_ERR_IVARG,
    POOL_ERR_INTERNAL,
    POOL_ERR_NOTFOUND
} pool_err_e;

/**
 * @brief Block of memory with random size
 */
typedef struct chunk_s chunk_t;

struct chunk_s
{
    chunk_t *next;
};

/**
 * @brief Fixed number of slots that can be returned and reused individually.
 * @req
 * - `pool_err_e err`: Status of the last call, including `POOL_ERR_OK`.
 */
typedef struct pool_s pool_t;

struct pool_s
{
    pool_err_e err;
    size_t number_slots;
    size_t stride;            // Distance in bytes between two slots
    chunk_t *free_chunk;      // First free slot
    unsigned char *chunk_arr; // Start of the storage
};

/**
 * @brief Initialize a pool in caller-provided storage.
 * @param[out] pool Uninitialized or destroyed pool.
 * @param[in] n Positive number of slots.
 * @param[in] chunk Positive slot size in bytes.
 * @post Reject zero sizes or overflow of n slots or n slot pointers with POOL_ERR_IVARG.
 * @post On allocation failure, release partial storage and set err to POOL_ERR_ALLOC.
 */
static inline void pool_pinit(pool_t *const pool, const size_t n, const size_t chunk)
{
    *pool = (pool_t){.err = POOL_ERR_OK};

    const size_t unit = sizeof(chunk);

    if (n == 0 || chunk == 0 || chunk > SIZE_MAX - (unit - 1))
    {
        pool->err = POOL_ERR_IVARG;
        return;
    }

    const size_t stride = (chunk + unit - 1) / unit * unit;

    if (n > SIZE_MAX / stride)
    {
        pool->err = POOL_ERR_IVARG;
        return;
    }

    pool->chunk_arr = malloc(n * stride);
    if (pool->chunk_arr == NULL)
    {
        pool->err = POOL_ERR_ALLOC;
        return;
    }

    pool->number_slots = n;
    pool->stride = stride;

    for (size_t i = n; i-- > 0;)
    {
        chunk_t *slot = (void *)(pool->chunk_arr + i * stride);
        slot->next = pool->free_chunk;
        pool->free_chunk = slot;
    }
}

/**
 * @brief Allocate and initialize a pool with all slots available.
 * @param[in] n Positive number of slots.
 * @param[in] chunk Positive slot size in bytes.
 * @return Pool with status from pool_pinit, or NULL if the object cannot be allocated.
 */
static inline pool_t *pool_init(const size_t n, const size_t chunk)
{
    pool_t *pool = malloc(sizeof(pool_t));
    if (pool == NULL)
        return NULL;

    pool_pinit(pool, n, chunk);
    return pool;
}

/**
 * @brief Release all pool storage, including slots still in use.
 * @param[in,out] pool Initialized pool or NULL.
 * @param[in] free_self Free the pool object if true or reset it if false.
 */
static inline void pool_destroy(pool_t *const pool, const bool free_self)
{
    if (pool == NULL)
        return;

    free(pool->chunk_arr);

    if (free_self)
    {
        free(pool);
    }

    else
    {
        *pool = (pool_t){.err = POOL_ERR_OK};
    }
}

/**
 * @brief Reserve one distinct writable slot without moving other slots.
 * @param[in,out] pool Initialized pool.
 * @return A slot of chunk bytes, or NULL with POOL_ERR_INTERNAL if exhausted.
 * @post For chunk equal to sizeof(T), each slot must meet the alignment of T
 * for types up to and including max_align_t.
 */
static inline void *pool_alloc(pool_t *const pool)
{
    if (pool == NULL)
        return NULL;

    if (pool->free_chunk == NULL)
    {
        pool->err = POOL_ERR_INTERNAL;
        return NULL;
    }

    chunk_t *result = pool->free_chunk;
    pool->free_chunk = pool->free_chunk->next;
    pool->err = POOL_ERR_OK;
    return result;
}

/**
 * @brief Validate a slot in constant time and release it without disturbing other live slots.
 * @param[in,out] pool Initialized pool.
 * @param[in] obj Start of a live slot returned by pool_alloc.
 * @post Foreign and interior pointers set POOL_ERR_NOTFOUND without making a slot available.
 */
static inline void pool_free(pool_t *const pool, void *const obj)
{
    if (pool == NULL)
        return;

    const size_t stride = pool->stride;
    const uintptr_t start = (uintptr_t)pool->chunk_arr;
    const uintptr_t end = start + pool->number_slots * stride;
    const uintptr_t address = (uintptr_t)obj;

    bool foreign = address < start || address >= end;
    if (foreign || (address - start) % stride != 0)
    {
        pool->err = POOL_ERR_NOTFOUND;
        return;
    }

    chunk_t *freed = obj;
    freed->next = pool->free_chunk;
    pool->free_chunk = freed;
    pool->err = POOL_ERR_OK;
}
