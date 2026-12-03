/*
 * Copyright (c) 2026, tty-pt
 *
 * Permission to use, copy, modify, and/or distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 */

#include "ttypt/stl_json.h"
#include "ttypt/iso_json.h"

#include <errno.h>
#include <locale.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STL_JSON_PARSE_MAX_DEPTH 128

/* =========================================================================
 * 1. DOM Constructors & Lifecycle
 * ========================================================================= */

static stl_json_t *alloc_node(stl_json_type_t type)
{
	stl_json_t *v = (stl_json_t *)calloc(1, sizeof(*v));
	if (v)
		v->type = type;
	return v;
}

stl_json_t *stl_json_new_null(void)
{
	return alloc_node(STL_JSON_NULL);
}

stl_json_t *stl_json_new_bool(bool b)
{
	stl_json_t *v = alloc_node(STL_JSON_BOOL);
	if (v)
		v->u.b = b;
	return v;
}

stl_json_t *stl_json_new_int(int64_t i)
{
	stl_json_t *v = alloc_node(STL_JSON_INT);
	if (v)
		v->u.i = i;
	return v;
}

stl_json_t *stl_json_new_double(double d)
{
	stl_json_t *v = alloc_node(STL_JSON_DOUBLE);
	if (v)
		v->u.d = d;
	return v;
}

stl_json_t *stl_json_new_strn(const char *s, size_t len)
{
	stl_json_t *v = alloc_node(STL_JSON_STRING);
	if (!v)
		return NULL;
	if (!s)
		len = 0;
	char *copy = (char *)malloc(len + 1);
	if (!copy) {
		free(v);
		return NULL;
	}
	if (len > 0)
		memcpy(copy, s, len);
	copy[len] = '\0';
	v->u.s.ptr = copy;
	v->u.s.len = len;
	return v;
}

stl_json_t *stl_json_new_str(const char *s)
{
	return stl_json_new_strn(s ? s : "", s ? strlen(s) : 0);
}

stl_json_t *stl_json_new_arr(void)
{
	return alloc_node(STL_JSON_ARRAY);
}

stl_json_t *stl_json_new_obj(void)
{
	return alloc_node(STL_JSON_OBJECT);
}

void stl_json_free(stl_json_t *v)
{
	if (!v)
		return;
	switch (v->type) {
	case STL_JSON_STRING:
		free(v->u.s.ptr);
		break;
	case STL_JSON_ARRAY:
		for (size_t i = 0; i < v->u.arr.len; i++)
			stl_json_free(v->u.arr.items[i]);
		free(v->u.arr.items);
		break;
	case STL_JSON_OBJECT:
		for (size_t i = 0; i < v->u.obj.len; i++) {
			free(v->u.obj.entries[i].key);
			stl_json_free(v->u.obj.entries[i].val);
		}
		free(v->u.obj.entries);
		break;
	default:
		break;
	}
	free(v);
}

stl_json_t *stl_json_clone(const stl_json_t *v)
{
	if (!v)
		return NULL;
	switch (v->type) {
	case STL_JSON_NULL:
		return stl_json_new_null();
	case STL_JSON_BOOL:
		return stl_json_new_bool(v->u.b);
	case STL_JSON_INT:
		return stl_json_new_int(v->u.i);
	case STL_JSON_DOUBLE:
		return stl_json_new_double(v->u.d);
	case STL_JSON_STRING:
		return stl_json_new_strn(v->u.s.ptr, v->u.s.len);
	case STL_JSON_ARRAY: {
		stl_json_t *a = stl_json_new_arr();
		if (!a)
			return NULL;
		for (size_t i = 0; i < v->u.arr.len; i++) {
			stl_json_t *child = stl_json_clone(v->u.arr.items[i]);
			if (!child || stl_json_arr_add(a, child) != 0) {
				stl_json_free(a);
				return NULL;
			}
		}
		return a;
	}
	case STL_JSON_OBJECT: {
		stl_json_t *o = stl_json_new_obj();
		if (!o)
			return NULL;
		for (size_t i = 0; i < v->u.obj.len; i++) {
			stl_json_t *child = stl_json_clone(v->u.obj.entries[i].val);
			if (!child ||
			    stl_json_obj_set(o, v->u.obj.entries[i].key, child) != 0) {
				stl_json_free(o);
				return NULL;
			}
		}
		return o;
	}
	}
	return NULL;
}

/* =========================================================================
 * 2. Scalar Accessors
 * ========================================================================= */

bool stl_json_get_bool(const stl_json_t *v)
{
	if (!v)
		return false;
	switch (v->type) {
	case STL_JSON_BOOL:   return v->u.b;
	case STL_JSON_INT:    return v->u.i != 0;
	case STL_JSON_DOUBLE: return v->u.d != 0.0;
	case STL_JSON_STRING: return v->u.s.len > 0;
	default:              return false;
	}
}

int64_t stl_json_get_int64(const stl_json_t *v)
{
	if (!v)
		return 0;
	switch (v->type) {
	case STL_JSON_INT:    return v->u.i;
	case STL_JSON_DOUBLE: return (int64_t)v->u.d;
	case STL_JSON_BOOL:   return v->u.b ? 1 : 0;
	default:              return 0;
	}
}

int stl_json_get_int(const stl_json_t *v)
{
	return (int)stl_json_get_int64(v);
}

double stl_json_get_double(const stl_json_t *v)
{
	if (!v)
		return 0.0;
	switch (v->type) {
	case STL_JSON_DOUBLE: return v->u.d;
	case STL_JSON_INT:    return (double)v->u.i;
	case STL_JSON_BOOL:   return v->u.b ? 1.0 : 0.0;
	default:              return 0.0;
	}
}

const char *stl_json_get_str(const stl_json_t *v)
{
	if (!v || v->type != STL_JSON_STRING)
		return NULL;
	return v->u.s.ptr;
}

size_t stl_json_get_str_len(const stl_json_t *v)
{
	if (!v || v->type != STL_JSON_STRING)
		return 0;
	return v->u.s.len;
}

static size_t format_double(double d, char *out, size_t cap)
{
	if (isnan(d) || isinf(d)) {
		if (cap < 5)
			return 0;
		memcpy(out, "null", 5);
		return 4;
	}
	if (d == 0.0)
		d = 0.0;
	int n = snprintf(out, cap, "%.15g", d);
	if (n < 0 || (size_t)n >= cap)
		return 0;
	for (int i = 0; i < n; i++) {
		if (out[i] == ',')
			out[i] = '.';
	}
	return (size_t)n;
}

const char *stl_json_to_str_buf(const stl_json_t *v, char *buf, size_t cap)
{
	if (!v)
		return NULL;
	if (v->type == STL_JSON_STRING)
		return v->u.s.ptr;
	if (!buf || cap == 0)
		return NULL;
	switch (v->type) {
	case STL_JSON_INT:
		snprintf(buf, cap, "%lld", (long long)v->u.i);
		return buf;
	case STL_JSON_DOUBLE:
		if (format_double(v->u.d, buf, cap) == 0)
			return NULL;
		return buf;
	case STL_JSON_BOOL:
		snprintf(buf, cap, "%s", v->u.b ? "true" : "false");
		return buf;
	default:
		return NULL;
	}
}

/* =========================================================================
 * 3. Object Operations
 * ========================================================================= */

int stl_json_obj_set(stl_json_t *obj, const char *key, stl_json_t *val)
{
	if (!obj || obj->type != STL_JSON_OBJECT || !key) {
		stl_json_free(val);
		return -1;
	}
	if (!val) {
		val = stl_json_new_null();
		if (!val)
			return -1;
	}
	for (size_t i = 0; i < obj->u.obj.len; i++) {
		if (strcmp(obj->u.obj.entries[i].key, key) == 0) {
			stl_json_free(obj->u.obj.entries[i].val);
			obj->u.obj.entries[i].val = val;
			return 0;
		}
	}
	if (obj->u.obj.len == obj->u.obj.cap) {
		size_t ncap = obj->u.obj.cap ? obj->u.obj.cap * 2 : 8;
		stl_json_kv_t *ne = (stl_json_kv_t *)realloc(
			obj->u.obj.entries, ncap * sizeof(*ne));
		if (!ne) {
			stl_json_free(val);
			return -1;
		}
		obj->u.obj.entries = ne;
		obj->u.obj.cap = ncap;
	}
	size_t klen = strlen(key);
	char *kcopy = (char *)malloc(klen + 1);
	if (!kcopy) {
		stl_json_free(val);
		return -1;
	}
	memcpy(kcopy, key, klen + 1);
	obj->u.obj.entries[obj->u.obj.len].key = kcopy;
	obj->u.obj.entries[obj->u.obj.len].val = val;
	obj->u.obj.len++;
	return 0;
}

int stl_json_obj_set_str(stl_json_t *obj, const char *key, const char *s)
{
	stl_json_t *v = stl_json_new_str(s);
	return v ? stl_json_obj_set(obj, key, v) : -1;
}

int stl_json_obj_set_strn(stl_json_t *obj, const char *key, const char *s, size_t len)
{
	stl_json_t *v = stl_json_new_strn(s, len);
	return v ? stl_json_obj_set(obj, key, v) : -1;
}

int stl_json_obj_set_int(stl_json_t *obj, const char *key, int64_t i)
{
	stl_json_t *v = stl_json_new_int(i);
	return v ? stl_json_obj_set(obj, key, v) : -1;
}

int stl_json_obj_set_double(stl_json_t *obj, const char *key, double d)
{
	stl_json_t *v = stl_json_new_double(d);
	return v ? stl_json_obj_set(obj, key, v) : -1;
}

int stl_json_obj_set_bool(stl_json_t *obj, const char *key, bool b)
{
	stl_json_t *v = stl_json_new_bool(b);
	return v ? stl_json_obj_set(obj, key, v) : -1;
}

int stl_json_obj_set_null(stl_json_t *obj, const char *key)
{
	stl_json_t *v = stl_json_new_null();
	return v ? stl_json_obj_set(obj, key, v) : -1;
}

stl_json_t *stl_json_obj_get(const stl_json_t *obj, const char *key)
{
	if (!obj || obj->type != STL_JSON_OBJECT || !key)
		return NULL;
	for (size_t i = 0; i < obj->u.obj.len; i++) {
		if (strcmp(obj->u.obj.entries[i].key, key) == 0)
			return obj->u.obj.entries[i].val;
	}
	return NULL;
}

bool stl_json_obj_get_ex(const stl_json_t *obj, const char *key, stl_json_t **out)
{
	if (out)
		*out = NULL;
	if (!obj || obj->type != STL_JSON_OBJECT || !key)
		return false;
	for (size_t i = 0; i < obj->u.obj.len; i++) {
		if (strcmp(obj->u.obj.entries[i].key, key) == 0) {
			if (out)
				*out = obj->u.obj.entries[i].val;
			return true;
		}
	}
	return false;
}

const char *stl_json_obj_get_str(const stl_json_t *obj, const char *key)
{
	return stl_json_get_str(stl_json_obj_get(obj, key));
}

bool stl_json_obj_del(stl_json_t *obj, const char *key)
{
	if (!obj || obj->type != STL_JSON_OBJECT || !key)
		return false;
	for (size_t i = 0; i < obj->u.obj.len; i++) {
		if (strcmp(obj->u.obj.entries[i].key, key) == 0) {
			free(obj->u.obj.entries[i].key);
			stl_json_free(obj->u.obj.entries[i].val);
			if (i + 1 < obj->u.obj.len) {
				memmove(&obj->u.obj.entries[i],
					&obj->u.obj.entries[i + 1],
					(obj->u.obj.len - i - 1) * sizeof(stl_json_kv_t));
			}
			obj->u.obj.len--;
			return true;
		}
	}
	return false;
}

size_t stl_json_obj_len(const stl_json_t *obj)
{
	if (!obj || obj->type != STL_JSON_OBJECT)
		return 0;
	return obj->u.obj.len;
}

const char *stl_json_obj_key_at(const stl_json_t *obj, size_t idx)
{
	if (!obj || obj->type != STL_JSON_OBJECT || idx >= obj->u.obj.len)
		return NULL;
	return obj->u.obj.entries[idx].key;
}

stl_json_t *stl_json_obj_val_at(const stl_json_t *obj, size_t idx)
{
	if (!obj || obj->type != STL_JSON_OBJECT || idx >= obj->u.obj.len)
		return NULL;
	return obj->u.obj.entries[idx].val;
}

/* =========================================================================
 * 4. Array Operations
 * ========================================================================= */

int stl_json_arr_add(stl_json_t *arr, stl_json_t *val)
{
	if (!arr || arr->type != STL_JSON_ARRAY) {
		stl_json_free(val);
		return -1;
	}
	if (!val) {
		val = stl_json_new_null();
		if (!val)
			return -1;
	}
	if (arr->u.arr.len == arr->u.arr.cap) {
		size_t ncap = arr->u.arr.cap ? arr->u.arr.cap * 2 : 8;
		stl_json_t **ni = (stl_json_t **)realloc(
			arr->u.arr.items, ncap * sizeof(*ni));
		if (!ni) {
			stl_json_free(val);
			return -1;
		}
		arr->u.arr.items = ni;
		arr->u.arr.cap = ncap;
	}
	arr->u.arr.items[arr->u.arr.len++] = val;
	return 0;
}

size_t stl_json_arr_len(const stl_json_t *arr)
{
	if (!arr || arr->type != STL_JSON_ARRAY)
		return 0;
	return arr->u.arr.len;
}

stl_json_t *stl_json_arr_get(const stl_json_t *arr, size_t idx)
{
	if (!arr || arr->type != STL_JSON_ARRAY || idx >= arr->u.arr.len)
		return NULL;
	return arr->u.arr.items[idx];
}

int stl_json_arr_del(stl_json_t *arr, size_t idx, size_t count)
{
	if (!arr || arr->type != STL_JSON_ARRAY)
		return -1;
	if (idx >= arr->u.arr.len || count == 0)
		return 0;
	if (count > arr->u.arr.len - idx)
		count = arr->u.arr.len - idx;
	for (size_t i = 0; i < count; i++)
		stl_json_free(arr->u.arr.items[idx + i]);
	size_t tail = arr->u.arr.len - (idx + count);
	if (tail > 0) {
		memmove(&arr->u.arr.items[idx],
			&arr->u.arr.items[idx + count],
			tail * sizeof(stl_json_t *));
	}
	arr->u.arr.len -= count;
	return 0;
}

void stl_json_arr_sort(stl_json_t *arr, int (*cmp)(const void *, const void *))
{
	if (!arr || arr->type != STL_JSON_ARRAY || !cmp || arr->u.arr.len < 2)
		return;
	qsort(arr->u.arr.items, arr->u.arr.len, sizeof(stl_json_t *), cmp);
}

/* =========================================================================
 * 5. Growing Streaming Writer
 * ========================================================================= */

void stl_json_buf_init(stl_json_buf_t *b, unsigned flags)
{
	memset(b, 0, sizeof(*b));
	b->flags = flags;
}

void stl_json_buf_free(stl_json_buf_t *b)
{
	if (!b)
		return;
	free(b->data);
	memset(b, 0, sizeof(*b));
}

static int buf_reserve(stl_json_buf_t *b, size_t add)
{
	if (b->err)
		return -1;
	size_t need = b->len + add + 1;
	if (need <= b->cap)
		return 0;
	size_t ncap = b->cap ? b->cap * 2 : 128;
	while (ncap < need)
		ncap *= 2;
	char *nd = (char *)realloc(b->data, ncap);
	if (!nd) {
		b->err = 1;
		return -1;
	}
	b->data = nd;
	b->cap = ncap;
	return 0;
}

static void buf_putc(stl_json_buf_t *b, char c)
{
	if (buf_reserve(b, 1) != 0)
		return;
	b->data[b->len++] = c;
	b->data[b->len] = '\0';
}

static void buf_puts(stl_json_buf_t *b, const char *s, size_t n)
{
	if (n == 0 || buf_reserve(b, n) != 0)
		return;
	memcpy(b->data + b->len, s, n);
	b->len += n;
	b->data[b->len] = '\0';
}

static void buf_indent(stl_json_buf_t *b, int depth)
{
	buf_putc(b, '\n');
	if (depth <= 0)
		return;
	size_t spaces = (size_t)depth * 2;
	if (buf_reserve(b, spaces) != 0)
		return;
	memset(b->data + b->len, ' ', spaces);
	b->len += spaces;
	b->data[b->len] = '\0';
}

static void buf_before_value(stl_json_buf_t *b)
{
	if (b->depth <= 0 || b->depth > STL_JSON_BUF_MAX_DEPTH)
		return;
	int d = b->depth - 1;
	if (b->in_key[d]) {
		b->in_key[d] = 0;
		b->need_comma[d] = 1;
		return;
	}
	if (b->need_comma[d])
		buf_putc(b, ',');
	if (b->flags & STL_JSON_PRETTY)
		buf_indent(b, b->depth);
	b->need_comma[d] = 1;
}

static void buf_esc_strn(stl_json_buf_t *b, const char *s, size_t n)
{
	static const char hex[] = "0123456789abcdef";
	bool html = (b->flags & STL_JSON_HTML_SAFE) != 0;

	buf_putc(b, '"');
	if (s && n > 0) {
		const unsigned char *p = (const unsigned char *)s;
		size_t run_start = 0;
		for (size_t i = 0; i < n; i++) {
			unsigned char c = p[i];
			const char *esc = NULL;
			size_t esc_len = 0;
			char ubuf[6];

			switch (c) {
			case '"':  esc = "\\\""; esc_len = 2; break;
			case '\\': esc = "\\\\"; esc_len = 2; break;
			case '\b': esc = "\\b";  esc_len = 2; break;
			case '\f': esc = "\\f";  esc_len = 2; break;
			case '\n': esc = "\\n";  esc_len = 2; break;
			case '\r': esc = "\\r";  esc_len = 2; break;
			case '\t': esc = "\\t";  esc_len = 2; break;
			case '<':
				if (html) {
					esc = "\\u003c";
					esc_len = 6;
				}
				break;
			case '/':
				if (html) {
					esc = "\\/";
					esc_len = 2;
				}
				break;
			default:
				if (c < 0x20) {
					ubuf[0] = '\\';
					ubuf[1] = 'u';
					ubuf[2] = '0';
					ubuf[3] = '0';
					ubuf[4] = hex[(c >> 4) & 0xf];
					ubuf[5] = hex[c & 0xf];
					esc = ubuf;
					esc_len = 6;
				}
				break;
			}
			if (esc) {
				if (i > run_start)
					buf_puts(b, s + run_start, i - run_start);
				buf_puts(b, esc, esc_len);
				run_start = i + 1;
			}
		}
		if (n > run_start)
			buf_puts(b, s + run_start, n - run_start);
	}
	buf_putc(b, '"');
}

void stl_json_buf_obj_begin(stl_json_buf_t *b)
{
	buf_before_value(b);
	if (b->depth >= STL_JSON_BUF_MAX_DEPTH) {
		b->err = 1;
		return;
	}
	buf_putc(b, '{');
	b->need_comma[b->depth] = 0;
	b->in_key[b->depth] = 0;
	b->depth++;
}

void stl_json_buf_obj_end(stl_json_buf_t *b)
{
	if (b->depth <= 0) {
		b->err = 1;
		return;
	}
	b->depth--;
	if ((b->flags & STL_JSON_PRETTY) && b->need_comma[b->depth])
		buf_indent(b, b->depth);
	buf_putc(b, '}');
}

void stl_json_buf_arr_begin(stl_json_buf_t *b)
{
	buf_before_value(b);
	if (b->depth >= STL_JSON_BUF_MAX_DEPTH) {
		b->err = 1;
		return;
	}
	buf_putc(b, '[');
	b->need_comma[b->depth] = 0;
	b->in_key[b->depth] = 0;
	b->depth++;
}

void stl_json_buf_arr_end(stl_json_buf_t *b)
{
	if (b->depth <= 0) {
		b->err = 1;
		return;
	}
	b->depth--;
	if ((b->flags & STL_JSON_PRETTY) && b->need_comma[b->depth])
		buf_indent(b, b->depth);
	buf_putc(b, ']');
}

void stl_json_buf_key(stl_json_buf_t *b, const char *k)
{
	if (b->depth <= 0 || b->depth > STL_JSON_BUF_MAX_DEPTH) {
		b->err = 1;
		return;
	}
	int d = b->depth - 1;
	if (b->need_comma[d])
		buf_putc(b, ',');
	if (b->flags & STL_JSON_PRETTY)
		buf_indent(b, b->depth);
	buf_esc_strn(b, k ? k : "", k ? strlen(k) : 0);
	if (b->flags & STL_JSON_PRETTY)
		buf_puts(b, ": ", 2);
	else
		buf_putc(b, ':');
	b->in_key[d] = 1;
}

void stl_json_buf_strn(stl_json_buf_t *b, const char *s, size_t n)
{
	buf_before_value(b);
	buf_esc_strn(b, s, n);
}

void stl_json_buf_str(stl_json_buf_t *b, const char *s)
{
	stl_json_buf_strn(b, s ? s : "", s ? strlen(s) : 0);
}

void stl_json_buf_int(stl_json_buf_t *b, int64_t v)
{
	char tmp[32];
	size_t i = sizeof(tmp);
	uint64_t uv;
	bool neg = v < 0;

	buf_before_value(b);
	uv = neg ? (uint64_t)(-(v + 1)) + 1ULL : (uint64_t)v;
	do {
		tmp[--i] = (char)('0' + (uv % 10));
		uv /= 10;
	} while (uv > 0);
	if (neg)
		tmp[--i] = '-';
	buf_puts(b, tmp + i, sizeof(tmp) - i);
}

void stl_json_buf_double(stl_json_buf_t *b, double v)
{
	char tmp[64];
	buf_before_value(b);
	size_t n = format_double(v, tmp, sizeof(tmp));
	if (n == 0) {
		b->err = 1;
		return;
	}
	buf_puts(b, tmp, n);
}

void stl_json_buf_bool(stl_json_buf_t *b, bool v)
{
	buf_before_value(b);
	if (v)
		buf_puts(b, "true", 4);
	else
		buf_puts(b, "false", 5);
}

void stl_json_buf_null(stl_json_buf_t *b)
{
	buf_before_value(b);
	buf_puts(b, "null", 4);
}

void stl_json_buf_raw(stl_json_buf_t *b, const char *raw, size_t n)
{
	buf_before_value(b);
	if (raw && n > 0)
		buf_puts(b, raw, n);
}

void stl_json_buf_val(stl_json_buf_t *b, const stl_json_t *v)
{
	if (!v) {
		stl_json_buf_null(b);
		return;
	}
	switch (v->type) {
	case STL_JSON_NULL:
		stl_json_buf_null(b);
		break;
	case STL_JSON_BOOL:
		stl_json_buf_bool(b, v->u.b);
		break;
	case STL_JSON_INT:
		stl_json_buf_int(b, v->u.i);
		break;
	case STL_JSON_DOUBLE:
		stl_json_buf_double(b, v->u.d);
		break;
	case STL_JSON_STRING:
		stl_json_buf_strn(b, v->u.s.ptr, v->u.s.len);
		break;
	case STL_JSON_ARRAY:
		stl_json_buf_arr_begin(b);
		for (size_t i = 0; i < v->u.arr.len; i++)
			stl_json_buf_val(b, v->u.arr.items[i]);
		stl_json_buf_arr_end(b);
		break;
	case STL_JSON_OBJECT:
		stl_json_buf_obj_begin(b);
		for (size_t i = 0; i < v->u.obj.len; i++) {
			stl_json_buf_key(b, v->u.obj.entries[i].key);
			stl_json_buf_val(b, v->u.obj.entries[i].val);
		}
		stl_json_buf_obj_end(b);
		break;
	}
}

char *stl_json_buf_take(stl_json_buf_t *b)
{
	if (!b || b->err) {
		stl_json_buf_free(b);
		return NULL;
	}
	if (!b->data) {
		char *empty = (char *)malloc(1);
		if (empty)
			empty[0] = '\0';
		memset(b, 0, sizeof(*b));
		return empty;
	}
	char *out = b->data;
	memset(b, 0, sizeof(*b));
	return out;
}

char *stl_json_stringify_ext(const stl_json_t *v, unsigned flags)
{
	stl_json_buf_t b;
	stl_json_buf_init(&b, flags);
	stl_json_buf_val(&b, v);
	return stl_json_buf_take(&b);
}

char *stl_json_stringify(const stl_json_t *v)
{
	return stl_json_stringify_ext(v, STL_JSON_PLAIN);
}

/* =========================================================================
 * 6. RFC 8259 Recursive-Descent Parser
 * ========================================================================= */

typedef struct {
	const char *s;
	size_t len;
	size_t pos;
	int depth;
} json_parser_t;

static void skip_ws(json_parser_t *p)
{
	while (p->pos < p->len) {
		char c = p->s[p->pos];
		if (c == ' ' || c == '\t' || c == '\r' || c == '\n')
			p->pos++;
		else
			break;
	}
}

static int str_append_bytes(char **buf, size_t *len, size_t *cap,
			    const char *src, size_t n)
{
	if (*len + n + 1 > *cap) {
		size_t ncap = *cap ? *cap * 2 : 64;
		while (ncap < *len + n + 1)
			ncap *= 2;
		char *nb = (char *)realloc(*buf, ncap);
		if (!nb)
			return -1;
		*buf = nb;
		*cap = ncap;
	}
	memcpy(*buf + *len, src, n);
	*len += n;
	(*buf)[*len] = '\0';
	return 0;
}

static int parse_string_raw(json_parser_t *p, char **out_ptr, size_t *out_len)
{
	if (p->pos >= p->len || p->s[p->pos] != '"')
		return -1;
	p->pos++;

	/* Fast path: scan for plain string with no escapes or control chars */
	size_t start = p->pos;
	size_t scan = start;
	bool has_escape = false;
	while (scan < p->len) {
		unsigned char c = (unsigned char)p->s[scan];
		if (c == '"')
			break;
		if (c == '\\') {
			has_escape = true;
			break;
		}
		if (c < 0x20)
			return -1;
		scan++;
	}
	if (!has_escape) {
		if (scan >= p->len)
			return -1;
		size_t slen = scan - start;
		char *copy = (char *)malloc(slen + 1);
		if (!copy)
			return -1;
		if (slen > 0)
			memcpy(copy, p->s + start, slen);
		copy[slen] = '\0';
		p->pos = scan + 1;
		*out_ptr = copy;
		*out_len = slen;
		return 0;
	}

	char *buf = NULL;
	size_t blen = 0, bcap = 0;
	if (scan > start) {
		if (str_append_bytes(&buf, &blen, &bcap,
				     p->s + start, scan - start) != 0)
			return -1;
		p->pos = scan;
	}

	while (p->pos < p->len) {
		unsigned char c = (unsigned char)p->s[p->pos++];
		if (c == '"') {
			if (!buf) {
				buf = (char *)malloc(1);
				if (!buf)
					return -1;
				buf[0] = '\0';
			}
			*out_ptr = buf;
			*out_len = blen;
			return 0;
		}
		if (c < 0x20) {
			free(buf);
			return -1;
		}
		if (c == '\\') {
			if (p->pos >= p->len) {
				free(buf);
				return -1;
			}
			char e = p->s[p->pos++];
			char ch = 0;
			if (e == 'u') {
				if (p->pos + 4 > p->len) {
					free(buf);
					return -1;
				}
				uint32_t cp = 0;
				if (!_iso_json_hex4(p->s + p->pos, &cp)) {
					free(buf);
					return -1;
				}
				p->pos += 4;
				if (cp >= 0xD800u && cp <= 0xDBFFu) {
					uint32_t lo = 0;
					if (p->pos + 6 <= p->len &&
					    p->s[p->pos] == '\\' &&
					    p->s[p->pos + 1] == 'u' &&
					    _iso_json_hex4(p->s + p->pos + 2, &lo) &&
					    lo >= 0xDC00u && lo <= 0xDFFFu) {
						cp = 0x10000u +
						     (((cp - 0xD800u) << 10) |
						      (lo - 0xDC00u));
						p->pos += 6;
					} else {
						cp = 0xFFFDu;
					}
				} else if (cp >= 0xDC00u && cp <= 0xDFFFu) {
					cp = 0xFFFDu;
				}
				char utf8[4];
				size_t ulen = 0;
				if (cp < 0x80u) {
					utf8[0] = (char)cp;
					ulen = 1;
				} else if (cp < 0x800u) {
					utf8[0] = (char)(0xC0u | (cp >> 6));
					utf8[1] = (char)(0x80u | (cp & 0x3Fu));
					ulen = 2;
				} else if (cp < 0x10000u) {
					utf8[0] = (char)(0xE0u | (cp >> 12));
					utf8[1] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
					utf8[2] = (char)(0x80u | (cp & 0x3Fu));
					ulen = 3;
				} else {
					utf8[0] = (char)(0xF0u | (cp >> 18));
					utf8[1] = (char)(0x80u | ((cp >> 12) & 0x3Fu));
					utf8[2] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
					utf8[3] = (char)(0x80u | (cp & 0x3Fu));
					ulen = 4;
				}
				if (str_append_bytes(&buf, &blen, &bcap, utf8, ulen) != 0) {
					free(buf);
					return -1;
				}
				continue;
			}
			switch (e) {
			case '"':  ch = '"';  break;
			case '\\': ch = '\\'; break;
			case '/':  ch = '/';  break;
			case 'b':  ch = '\b'; break;
			case 'f':  ch = '\f'; break;
			case 'n':  ch = '\n'; break;
			case 'r':  ch = '\r'; break;
			case 't':  ch = '\t'; break;
			default:
				free(buf);
				return -1;
			}
			if (str_append_bytes(&buf, &blen, &bcap, &ch, 1) != 0) {
				free(buf);
				return -1;
			}
		} else {
			char ch = (char)c;
			if (str_append_bytes(&buf, &blen, &bcap, &ch, 1) != 0) {
				free(buf);
				return -1;
			}
		}
	}
	free(buf);
	return -1;
}

static stl_json_t *parse_value(json_parser_t *p);

static stl_json_t *parse_number(json_parser_t *p)
{
	size_t start = p->pos;
	bool is_float = false;

	if (p->pos < p->len && p->s[p->pos] == '-')
		p->pos++;
	if (p->pos >= p->len)
		return NULL;
	if (p->s[p->pos] == '0') {
		p->pos++;
		if (p->pos < p->len && p->s[p->pos] >= '0' && p->s[p->pos] <= '9')
			return NULL; /* leading zero forbidden by RFC 8259 */
	} else if (p->s[p->pos] >= '1' && p->s[p->pos] <= '9') {
		while (p->pos < p->len && p->s[p->pos] >= '0' && p->s[p->pos] <= '9')
			p->pos++;
	} else {
		return NULL;
	}

	if (p->pos < p->len && p->s[p->pos] == '.') {
		is_float = true;
		p->pos++;
		if (p->pos >= p->len || p->s[p->pos] < '0' || p->s[p->pos] > '9')
			return NULL;
		while (p->pos < p->len && p->s[p->pos] >= '0' && p->s[p->pos] <= '9')
			p->pos++;
	}
	if (p->pos < p->len && (p->s[p->pos] == 'e' || p->s[p->pos] == 'E')) {
		is_float = true;
		p->pos++;
		if (p->pos < p->len && (p->s[p->pos] == '+' || p->s[p->pos] == '-'))
			p->pos++;
		if (p->pos >= p->len || p->s[p->pos] < '0' || p->s[p->pos] > '9')
			return NULL;
		while (p->pos < p->len && p->s[p->pos] >= '0' && p->s[p->pos] <= '9')
			p->pos++;
	}

	size_t nlen = p->pos - start;
	char stack_buf[128];
	char *nbuf = stack_buf;
	if (nlen >= sizeof(stack_buf)) {
		nbuf = (char *)malloc(nlen + 1);
		if (!nbuf)
			return NULL;
	}
	memcpy(nbuf, p->s + start, nlen);
	nbuf[nlen] = '\0';

	stl_json_t *res = NULL;
	if (!is_float) {
		errno = 0;
		char *end = NULL;
		long long iv = strtoll(nbuf, &end, 10);
		if (errno == 0 && end == nbuf + nlen) {
			res = stl_json_new_int((int64_t)iv);
			if (nbuf != stack_buf)
				free(nbuf);
			return res;
		}
	}

	/* Locale-safe strtod: map '.' to active locale's decimal point if needed */
	const struct lconv *lc = localeconv();
	if (lc && lc->decimal_point && lc->decimal_point[0] &&
	    lc->decimal_point[0] != '.' && lc->decimal_point[1] == '\0') {
		for (size_t i = 0; i < nlen; i++) {
			if (nbuf[i] == '.')
				nbuf[i] = lc->decimal_point[0];
		}
	}
	errno = 0;
	char *end = NULL;
	double dv = strtod(nbuf, &end);
	bool consumed_all = (end == nbuf + nlen);
	if (nbuf != stack_buf)
		free(nbuf);
	if (!consumed_all || isnan(dv) || isinf(dv))
		return NULL;
	return stl_json_new_double(dv);
}

static stl_json_t *parse_array(json_parser_t *p)
{
	if (p->depth >= STL_JSON_PARSE_MAX_DEPTH)
		return NULL;
	p->depth++;
	p->pos++; /* '[' */
	stl_json_t *arr = stl_json_new_arr();
	if (!arr) {
		p->depth--;
		return NULL;
	}
	skip_ws(p);
	if (p->pos < p->len && p->s[p->pos] == ']') {
		p->pos++;
		p->depth--;
		return arr;
	}
	for (;;) {
		skip_ws(p);
		stl_json_t *elem = parse_value(p);
		if (!elem || stl_json_arr_add(arr, elem) != 0) {
			stl_json_free(arr);
			p->depth--;
			return NULL;
		}
		skip_ws(p);
		if (p->pos >= p->len) {
			stl_json_free(arr);
			p->depth--;
			return NULL;
		}
		if (p->s[p->pos] == ',') {
			p->pos++;
			continue;
		}
		if (p->s[p->pos] == ']') {
			p->pos++;
			p->depth--;
			return arr;
		}
		stl_json_free(arr);
		p->depth--;
		return NULL;
	}
}

static stl_json_t *parse_object(json_parser_t *p)
{
	if (p->depth >= STL_JSON_PARSE_MAX_DEPTH)
		return NULL;
	p->depth++;
	p->pos++; /* '{' */
	stl_json_t *obj = stl_json_new_obj();
	if (!obj) {
		p->depth--;
		return NULL;
	}
	skip_ws(p);
	if (p->pos < p->len && p->s[p->pos] == '}') {
		p->pos++;
		p->depth--;
		return obj;
	}
	for (;;) {
		skip_ws(p);
		char *key = NULL;
		size_t klen = 0;
		if (parse_string_raw(p, &key, &klen) != 0) {
			stl_json_free(obj);
			p->depth--;
			return NULL;
		}
		skip_ws(p);
		if (p->pos >= p->len || p->s[p->pos] != ':') {
			free(key);
			stl_json_free(obj);
			p->depth--;
			return NULL;
		}
		p->pos++;
		skip_ws(p);
		stl_json_t *val = parse_value(p);
		if (!val || stl_json_obj_set(obj, key, val) != 0) {
			free(key);
			stl_json_free(obj);
			p->depth--;
			return NULL;
		}
		free(key);
		skip_ws(p);
		if (p->pos >= p->len) {
			stl_json_free(obj);
			p->depth--;
			return NULL;
		}
		if (p->s[p->pos] == ',') {
			p->pos++;
			continue;
		}
		if (p->s[p->pos] == '}') {
			p->pos++;
			p->depth--;
			return obj;
		}
		stl_json_free(obj);
		p->depth--;
		return NULL;
	}
}

static stl_json_t *parse_value(json_parser_t *p)
{
	skip_ws(p);
	if (p->pos >= p->len)
		return NULL;
	char c = p->s[p->pos];
	if (c == '{')
		return parse_object(p);
	if (c == '[')
		return parse_array(p);
	if (c == '"') {
		char *s = NULL;
		size_t slen = 0;
		if (parse_string_raw(p, &s, &slen) != 0)
			return NULL;
		stl_json_t *v = alloc_node(STL_JSON_STRING);
		if (!v) {
			free(s);
			return NULL;
		}
		v->u.s.ptr = s;
		v->u.s.len = slen;
		return v;
	}
	if (c == 't') {
		if (p->pos + 4 <= p->len && memcmp(p->s + p->pos, "true", 4) == 0) {
			p->pos += 4;
			return stl_json_new_bool(true);
		}
		return NULL;
	}
	if (c == 'f') {
		if (p->pos + 5 <= p->len && memcmp(p->s + p->pos, "false", 5) == 0) {
			p->pos += 5;
			return stl_json_new_bool(false);
		}
		return NULL;
	}
	if (c == 'n') {
		if (p->pos + 4 <= p->len && memcmp(p->s + p->pos, "null", 4) == 0) {
			p->pos += 4;
			return stl_json_new_null();
		}
		return NULL;
	}
	if (c == '-' || (c >= '0' && c <= '9'))
		return parse_number(p);
	return NULL;
}

stl_json_t *stl_json_parse_len(const char *src, size_t len)
{
	if (!src || len == 0)
		return NULL;
	json_parser_t p = { .s = src, .len = len, .pos = 0, .depth = 0 };
	stl_json_t *v = parse_value(&p);
	if (!v)
		return NULL;
	skip_ws(&p);
	if (p.pos != p.len) {
		stl_json_free(v);
		return NULL;
	}
	return v;
}

stl_json_t *stl_json_parse(const char *src)
{
	if (!src)
		return NULL;
	return stl_json_parse_len(src, strlen(src));
}
