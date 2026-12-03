/*
 * Copyright (c) 2026, tty-pt
 *
 * Permission to use, copy, modify, and/or distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 */

#include "../include/ttypt/stl_job.h"
#include "../include/ttypt/wq.h"

#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#define STL_JOB_MAX_SLOTS 256u
#define STL_JOB_SLOT_MASK (STL_JOB_MAX_SLOTS - 1u)
#define STL_JOB_MAX_WORKERS 8u

#if defined(__wasm__)
ISO_IMPORT(int32_t, stele, stl_host_job_init,
	const char *url, uint32_t url_len, uint32_t max_workers);
ISO_IMPORT(uint32_t, stele, stl_host_job_submit,
	uint32_t kind, const void *in_ptr, uint32_t in_len, uint32_t out_cap);
ISO_IMPORT(uint32_t, stele, stl_host_job_poll, uint32_t job_id);
ISO_IMPORT(int32_t, stele, stl_host_job_take,
	uint32_t job_id, void *dst_ptr, uint32_t dst_cap);
#endif

typedef struct {
	stl_job_id_t     id;          /* 0 = free; else (gen << 8) | slot_idx */
	uint32_t         kind;
	void            *in_buf;
	uint32_t         in_len;
	void            *out_buf;
	uint32_t         out_cap;
	int32_t          result_len;
	_Atomic uint8_t  status;      /* stl_job_status_t */
#if !defined(__wasm__)
	stl_wq_task_t    wq_task;
#endif
} stl_job_slot_t;

typedef struct {
	bool             initialized;
	bool             use_host;
	unsigned int     workers;
	uint32_t         next_gen;
	uint32_t         alloc_cursor;
	stl_job_exec_fn  exec_fn;
#if !defined(__wasm__)
	stl_wq_t        *wq;
#endif
	/* Cooperative FIFO ring used when workers == 0 (native or WASM fallback) */
	uint16_t         coop_ring[STL_JOB_MAX_SLOTS];
	uint32_t         coop_head;
	uint32_t         coop_tail;
	stl_job_slot_t   slots[STL_JOB_MAX_SLOTS];
} stl_job_pool_t;

static stl_job_pool_t s_job_pool;

static void stl_job_run_slot(void *arg)
{
	stl_job_slot_t *slot = (stl_job_slot_t *)arg;
	stl_job_exec_fn fn = s_job_pool.exec_fn;
	if (!slot || !fn) {
		if (slot) {
			slot->result_len = -1;
			atomic_store_explicit(&slot->status, (uint8_t)STL_JOB_ERROR,
				memory_order_release);
		}
		return;
	}

	int32_t rc = fn(slot->kind, slot->in_buf, slot->in_len,
		slot->out_buf, slot->out_cap);
	if (rc < 0 || (uint32_t)rc > slot->out_cap) {
		slot->result_len = -1;
		atomic_store_explicit(&slot->status, (uint8_t)STL_JOB_ERROR,
			memory_order_release);
	} else {
		slot->result_len = rc;
		atomic_store_explicit(&slot->status, (uint8_t)STL_JOB_READY,
			memory_order_release);
	}
}

static void stl_job_release_slot(stl_job_slot_t *slot)
{
	if (!slot)
		return;
	free(slot->in_buf);
	free(slot->out_buf);
	slot->in_buf = NULL;
	slot->in_len = 0;
	slot->out_buf = NULL;
	slot->out_cap = 0;
	slot->result_len = 0;
	slot->kind = 0;
	slot->id = 0;
	atomic_store_explicit(&slot->status, (uint8_t)STL_JOB_INVALID,
		memory_order_release);
}

static stl_job_slot_t *stl_job_lookup(stl_job_id_t id)
{
	if (id == 0)
		return NULL;
	uint32_t idx = id & STL_JOB_SLOT_MASK;
	stl_job_slot_t *slot = &s_job_pool.slots[idx];
	if (slot->id != id)
		return NULL;
	return slot;
}

STL_JOB_API int stl_job_init(
	const char *worker_url, unsigned int max_workers,
	stl_job_exec_fn native_exec)
{
	if (s_job_pool.initialized)
		return 0;

	memset(&s_job_pool, 0, sizeof(s_job_pool));
	s_job_pool.exec_fn = native_exec;
	s_job_pool.next_gen = 1u;

	if (max_workers > STL_JOB_MAX_WORKERS)
		max_workers = STL_JOB_MAX_WORKERS;

#if defined(__wasm__)
	if (worker_url && worker_url[0] && max_workers > 0u) {
		uint32_t url_len = (uint32_t)strlen(worker_url);
		int32_t nw = stl_host_job_init(worker_url, url_len, max_workers);
		if (nw > 0) {
			s_job_pool.use_host = true;
			s_job_pool.workers = (unsigned int)nw;
		}
	}
#else
	(void)worker_url;
	if (max_workers > 0u) {
		unsigned int cpus = stl_cpu_count();
		unsigned int n = (cpus > 1u) ? (cpus - 1u) : 1u;
		if (n > max_workers)
			n = max_workers;
		s_job_pool.wq = stl_wq_create("stl_job", n, STL_JOB_MAX_SLOTS);
		if (s_job_pool.wq)
			s_job_pool.workers = stl_wq_thread_count(s_job_pool.wq);
	}
#endif

	s_job_pool.initialized = true;
	return 0;
}

STL_JOB_API unsigned int stl_job_worker_count(void)
{
	return s_job_pool.initialized ? s_job_pool.workers : 0u;
}

STL_JOB_API stl_job_id_t stl_job_submit(
	uint32_t kind, const void *in_buf, uint32_t in_len, uint32_t out_cap)
{
	if (!s_job_pool.initialized)
		return 0u;

#if defined(__wasm__)
	if (s_job_pool.use_host) {
		return (stl_job_id_t)stl_host_job_submit(kind, in_buf, in_len, out_cap);
	}
#endif

	if (!s_job_pool.exec_fn)
		return 0u;

	/* Find a free slot starting from alloc_cursor to keep cache locality even */
	stl_job_slot_t *slot = NULL;
	uint32_t idx = 0u;
	for (uint32_t i = 0; i < STL_JOB_MAX_SLOTS; i++) {
		uint32_t cand = (s_job_pool.alloc_cursor + i) & STL_JOB_SLOT_MASK;
		if (s_job_pool.slots[cand].id == 0u) {
			idx = cand;
			slot = &s_job_pool.slots[cand];
			s_job_pool.alloc_cursor = (cand + 1u) & STL_JOB_SLOT_MASK;
			break;
		}
	}
	if (!slot)
		return 0u;

	void *in_copy = NULL;
	if (in_len > 0u) {
		if (!in_buf)
			return 0u;
		in_copy = malloc(in_len);
		if (!in_copy)
			return 0u;
		memcpy(in_copy, in_buf, in_len);
	}

	void *out_copy = NULL;
	if (out_cap > 0u) {
		out_copy = malloc(out_cap);
		if (!out_copy) {
			free(in_copy);
			return 0u;
		}
	}

	uint32_t gen = s_job_pool.next_gen++;
	if ((gen & 0x00FFFFFFu) == 0u) {
		s_job_pool.next_gen = 2u;
		gen = 1u;
	}
	stl_job_id_t id = (gen << 8) | (idx & STL_JOB_SLOT_MASK);

	slot->id = id;
	slot->kind = kind;
	slot->in_buf = in_copy;
	slot->in_len = in_len;
	slot->out_buf = out_copy;
	slot->out_cap = out_cap;
	slot->result_len = 0;
	atomic_store_explicit(&slot->status, (uint8_t)STL_JOB_PENDING,
		memory_order_release);

#if !defined(__wasm__)
	if (s_job_pool.wq) {
		stl_wq_task_init(&slot->wq_task);
		if (stl_wq_submit(s_job_pool.wq, &slot->wq_task, stl_job_run_slot, slot) < 0) {
			stl_job_release_slot(slot);
			return 0u;
		}
		return id;
	}
#endif

	/* Cooperative single-threaded ring */
	if ((s_job_pool.coop_head - s_job_pool.coop_tail) >= STL_JOB_MAX_SLOTS) {
		stl_job_release_slot(slot);
		return 0u;
	}
	s_job_pool.coop_ring[s_job_pool.coop_head & STL_JOB_SLOT_MASK] = (uint16_t)idx;
	s_job_pool.coop_head++;
	return id;
}

STL_JOB_API stl_job_status_t stl_job_poll(stl_job_id_t id)
{
	if (!s_job_pool.initialized || id == 0u)
		return STL_JOB_INVALID;

#if defined(__wasm__)
	if (s_job_pool.use_host) {
		uint32_t st = stl_host_job_poll(id);
		if (st > (uint32_t)STL_JOB_ERROR)
			return STL_JOB_INVALID;
		return (stl_job_status_t)st;
	}
#endif

	stl_job_slot_t *slot = stl_job_lookup(id);
	if (!slot)
		return STL_JOB_INVALID;
	return (stl_job_status_t)atomic_load_explicit(&slot->status,
		memory_order_acquire);
}

STL_JOB_API int32_t stl_job_take(
	stl_job_id_t id, void *dst, uint32_t dst_cap)
{
	if (!s_job_pool.initialized || id == 0u)
		return -1;

#if defined(__wasm__)
	if (s_job_pool.use_host) {
		return stl_host_job_take(id, dst, dst_cap);
	}
#endif

	stl_job_slot_t *slot = stl_job_lookup(id);
	if (!slot)
		return -1;

	stl_job_status_t st = (stl_job_status_t)atomic_load_explicit(
		&slot->status, memory_order_acquire);
	if (st == STL_JOB_PENDING || st == STL_JOB_INVALID)
		return -1;

	if (st == STL_JOB_ERROR) {
		stl_job_release_slot(slot);
		return -1;
	}

	int32_t len = slot->result_len;
	if (dst && dst_cap > 0u && len > 0) {
		uint32_t to_copy = (uint32_t)len;
		if (to_copy > dst_cap)
			to_copy = dst_cap;
		memcpy(dst, slot->out_buf, to_copy);
	}
	stl_job_release_slot(slot);
	return len;
}

STL_JOB_API unsigned int stl_job_step(unsigned int max_jobs)
{
	if (!s_job_pool.initialized || s_job_pool.workers > 0u)
		return 0u;

	if (max_jobs == 0u)
		max_jobs = STL_JOB_MAX_SLOTS;

	unsigned int ran = 0u;
	while (ran < max_jobs && s_job_pool.coop_tail != s_job_pool.coop_head) {
		uint16_t idx = s_job_pool.coop_ring[s_job_pool.coop_tail & STL_JOB_SLOT_MASK];
		s_job_pool.coop_tail++;
		if (idx < STL_JOB_MAX_SLOTS && s_job_pool.slots[idx].id != 0u) {
			stl_job_run_slot(&s_job_pool.slots[idx]);
			ran++;
		}
	}
	return ran;
}

STL_JOB_API void stl_job_shutdown(void)
{
	if (!s_job_pool.initialized)
		return;

#if !defined(__wasm__)
	if (s_job_pool.wq) {
		stl_wq_destroy(s_job_pool.wq);
		s_job_pool.wq = NULL;
	}
#endif

	for (uint32_t i = 0; i < STL_JOB_MAX_SLOTS; i++) {
		if (s_job_pool.slots[i].id != 0u)
			stl_job_release_slot(&s_job_pool.slots[i]);
	}

	memset(&s_job_pool, 0, sizeof(s_job_pool));
}
