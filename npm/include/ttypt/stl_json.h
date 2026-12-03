/*
 * Copyright (c) 2026, tty-pt
 *
 * Permission to use, copy, modify, and/or distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 */

#ifndef TTYPT_STL_JSON_H
#define TTYPT_STL_JSON_H

/**
 * @file stl_json.h
 * @brief Lightweight single-owner JSON DOM and growing streaming writer.
 *
 * Zero third-party dependencies. Built on <ttypt/iso_json.h> primitives.
 * Objects store contiguous insertion-ordered key/value entries; values are
 * single-owner trees freed via stl_json_free() and copied via stl_json_clone().
 */

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
	STL_JSON_NULL = 0,
	STL_JSON_BOOL,
	STL_JSON_INT,
	STL_JSON_DOUBLE,
	STL_JSON_STRING,
	STL_JSON_ARRAY,
	STL_JSON_OBJECT
} stl_json_type_t;

typedef struct stl_json stl_json_t;

typedef struct {
	char *key;
	stl_json_t *val;
} stl_json_kv_t;

struct stl_json {
	stl_json_type_t type;
	union {
		bool b;
		int64_t i;
		double d;
		struct {
			char *ptr;
			size_t len;
		} s;
		struct {
			stl_json_t **items;
			size_t len;
			size_t cap;
		} arr;
		struct {
			stl_json_kv_t *entries;
			size_t len;
			size_t cap;
		} obj;
	} u;
};

/* Stringify / buffer writer flags */
#define STL_JSON_PLAIN     0u
#define STL_JSON_HTML_SAFE (1u << 0) /* escape '<' -> \u003c and '/' -> \/ */
#define STL_JSON_PRETTY    (1u << 1) /* 2-space indented multi-line output */

/* =========================================================================
 * 1. DOM Constructors & Lifecycle
 * ========================================================================= */

stl_json_t *stl_json_new_null(void);
stl_json_t *stl_json_new_bool(bool v);
stl_json_t *stl_json_new_int(int64_t v);
stl_json_t *stl_json_new_double(double v);
stl_json_t *stl_json_new_str(const char *s);
stl_json_t *stl_json_new_strn(const char *s, size_t len);
stl_json_t *stl_json_new_arr(void);
stl_json_t *stl_json_new_obj(void);

stl_json_t *stl_json_clone(const stl_json_t *v);
void stl_json_free(stl_json_t *v);

/* =========================================================================
 * 2. Type Inspection & Scalar Accessors
 * ========================================================================= */

static inline stl_json_type_t stl_json_type(const stl_json_t *v)
{
	return v ? v->type : STL_JSON_NULL;
}

static inline bool stl_json_is_type(const stl_json_t *v, stl_json_type_t t)
{
	if (!v)
		return t == STL_JSON_NULL;
	return v->type == t;
}

bool stl_json_get_bool(const stl_json_t *v);
int stl_json_get_int(const stl_json_t *v);
int64_t stl_json_get_int64(const stl_json_t *v);
double stl_json_get_double(const stl_json_t *v);
const char *stl_json_get_str(const stl_json_t *v);
size_t stl_json_get_str_len(const stl_json_t *v);

/* Return string pointer directly for STL_JSON_STRING, or format INT/DOUBLE/BOOL
 * into buf[cap] and return buf; returns NULL for NULL/ARRAY/OBJECT/error. */
const char *stl_json_to_str_buf(const stl_json_t *v, char *buf, size_t cap);

/* =========================================================================
 * 3. Object Operations (insertion-ordered, replace-on-duplicate)
 * ========================================================================= */

/* Takes ownership of val (even on error, freeing val if insertion fails). */
int stl_json_obj_set(stl_json_t *obj, const char *key, stl_json_t *val);
int stl_json_obj_set_str(stl_json_t *obj, const char *key, const char *s);
int stl_json_obj_set_strn(stl_json_t *obj, const char *key, const char *s, size_t len);
int stl_json_obj_set_int(stl_json_t *obj, const char *key, int64_t v);
int stl_json_obj_set_double(stl_json_t *obj, const char *key, double v);
int stl_json_obj_set_bool(stl_json_t *obj, const char *key, bool v);
int stl_json_obj_set_null(stl_json_t *obj, const char *key);

stl_json_t *stl_json_obj_get(const stl_json_t *obj, const char *key);
bool stl_json_obj_get_ex(const stl_json_t *obj, const char *key, stl_json_t **out);
const char *stl_json_obj_get_str(const stl_json_t *obj, const char *key);
bool stl_json_obj_del(stl_json_t *obj, const char *key);

size_t stl_json_obj_len(const stl_json_t *obj);
const char *stl_json_obj_key_at(const stl_json_t *obj, size_t idx);
stl_json_t *stl_json_obj_val_at(const stl_json_t *obj, size_t idx);

/* =========================================================================
 * 4. Array Operations
 * ========================================================================= */

/* Takes ownership of val (even on error, freeing val if append fails). */
int stl_json_arr_add(stl_json_t *arr, stl_json_t *val);
size_t stl_json_arr_len(const stl_json_t *arr);
stl_json_t *stl_json_arr_get(const stl_json_t *arr, size_t idx);
int stl_json_arr_del(stl_json_t *arr, size_t idx, size_t count);
void stl_json_arr_sort(stl_json_t *arr, int (*cmp)(const void *, const void *));

/* =========================================================================
 * 5. Parse & Stringify
 * ========================================================================= */

stl_json_t *stl_json_parse(const char *src);
stl_json_t *stl_json_parse_len(const char *src, size_t len);

/* Caller owns returned heap string and must free() it. */
char *stl_json_stringify(const stl_json_t *v);
char *stl_json_stringify_ext(const stl_json_t *v, unsigned flags);

/* =========================================================================
 * 6. Growing Streaming Writer (zero per-node DOM allocation)
 * ========================================================================= */

#define STL_JSON_BUF_MAX_DEPTH 128

typedef struct {
	char *data;
	size_t len;
	size_t cap;
	int depth;
	uint8_t need_comma[STL_JSON_BUF_MAX_DEPTH];
	uint8_t in_key[STL_JSON_BUF_MAX_DEPTH];
	unsigned flags;
	int err;
} stl_json_buf_t;

void stl_json_buf_init(stl_json_buf_t *b, unsigned flags);
void stl_json_buf_free(stl_json_buf_t *b);
char *stl_json_buf_take(stl_json_buf_t *b);

void stl_json_buf_obj_begin(stl_json_buf_t *b);
void stl_json_buf_obj_end(stl_json_buf_t *b);
void stl_json_buf_arr_begin(stl_json_buf_t *b);
void stl_json_buf_arr_end(stl_json_buf_t *b);
void stl_json_buf_key(stl_json_buf_t *b, const char *k);
void stl_json_buf_str(stl_json_buf_t *b, const char *s);
void stl_json_buf_strn(stl_json_buf_t *b, const char *s, size_t n);
void stl_json_buf_int(stl_json_buf_t *b, int64_t v);
void stl_json_buf_double(stl_json_buf_t *b, double v);
void stl_json_buf_bool(stl_json_buf_t *b, bool v);
void stl_json_buf_null(stl_json_buf_t *b);
void stl_json_buf_raw(stl_json_buf_t *b, const char *raw, size_t n);
void stl_json_buf_val(stl_json_buf_t *b, const stl_json_t *v);

static inline void stl_json_buf_kv_str(stl_json_buf_t *b, const char *k, const char *v)
{
	stl_json_buf_key(b, k);
	stl_json_buf_str(b, v);
}

static inline void stl_json_buf_kv_int(stl_json_buf_t *b, const char *k, int64_t v)
{
	stl_json_buf_key(b, k);
	stl_json_buf_int(b, v);
}

static inline void stl_json_buf_kv_double(stl_json_buf_t *b, const char *k, double v)
{
	stl_json_buf_key(b, k);
	stl_json_buf_double(b, v);
}

static inline void stl_json_buf_kv_bool(stl_json_buf_t *b, const char *k, bool v)
{
	stl_json_buf_key(b, k);
	stl_json_buf_bool(b, v);
}

static inline void stl_json_buf_kv_null(stl_json_buf_t *b, const char *k)
{
	stl_json_buf_key(b, k);
	stl_json_buf_null(b);
}

#ifdef __cplusplus
}
#endif

#endif /* TTYPT_STL_JSON_H */
