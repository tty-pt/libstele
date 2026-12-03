/*
 * Copyright (c) 2026, tty-pt
 *
 * Permission to use, copy, modify, and/or distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 */

#ifndef TTYPT_ISO_JSON_H
#define TTYPT_ISO_JSON_H

/**
 * @file iso_json.h
 * @brief Zero-allocation, WASM-safe JSON writer and flat-token parser.
 *
 * Pure C99 using only <stddef.h>, <stdint.h>, <stdbool.h>.
 * Safe for both native C and clang --target=wasm32.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ISO_JSON_MAX_DEPTH 32

/* =========================================================================
 * 1. JSON Writer (caller-provided buffer, zero malloc)
 * ========================================================================= */

typedef struct {
	char *buf;
	size_t cap;
	size_t len;
	int depth;
	uint8_t need_comma[ISO_JSON_MAX_DEPTH];
	uint8_t html_safe;
	int err;
} iso_json_w_t;

static inline void iso_json_w_init(iso_json_w_t *w, char *buf, size_t cap) {
	w->buf = buf;
	w->cap = cap;
	w->len = 0;
	w->depth = 0;
	w->html_safe = 0;
	w->err = 0;
	if (cap > 0 && buf)
		buf[0] = '\0';
}

static inline void _iso_json_putc(iso_json_w_t *w, char c) {
	if (w->err)
		return;
	if (w->len + 1 >= w->cap) {
		w->err = 1;
		return;
	}
	w->buf[w->len++] = c;
	w->buf[w->len] = '\0';
}

static inline void _iso_json_puts(iso_json_w_t *w, const char *s, size_t n) {
	if (w->err)
		return;
	if (w->len + n >= w->cap) {
		w->err = 1;
		return;
	}
	for (size_t i = 0; i < n; i++)
		w->buf[w->len++] = s[i];
	w->buf[w->len] = '\0';
}

static inline void _iso_json_comma(iso_json_w_t *w) {
	if (w->depth > 0 && w->depth <= ISO_JSON_MAX_DEPTH) {
		if (w->need_comma[w->depth - 1])
			_iso_json_putc(w, ',');
		w->need_comma[w->depth - 1] = 1;
	}
}

static inline void _iso_json_esc_str(iso_json_w_t *w, const char *s) {
	static const char hex[] = "0123456789abcdef";
	_iso_json_putc(w, '"');
	if (s) {
		for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
			unsigned char c = *p;
			switch (c) {
			case '"':  _iso_json_puts(w, "\\\"", 2); break;
			case '\\': _iso_json_puts(w, "\\\\", 2); break;
			case '\b': _iso_json_puts(w, "\\b", 2);  break;
			case '\f': _iso_json_puts(w, "\\f", 2);  break;
			case '\n': _iso_json_puts(w, "\\n", 2);  break;
			case '\r': _iso_json_puts(w, "\\r", 2);  break;
			case '\t': _iso_json_puts(w, "\\t", 2);  break;
			case '<':
				if (w->html_safe)
					_iso_json_puts(w, "\\u003c", 6);
				else
					_iso_json_putc(w, '<');
				break;
			case '/':
				if (w->html_safe)
					_iso_json_puts(w, "\\/", 2);
				else
					_iso_json_putc(w, '/');
				break;
			default:
				if (c < 0x20) {
					char u[6] = { '\\', 'u', '0', '0',
						      hex[(c >> 4) & 0xf],
						      hex[c & 0xf] };
					_iso_json_puts(w, u, 6);
				} else {
					_iso_json_putc(w, (char)c);
				}
				break;
			}
		}
	}
	_iso_json_putc(w, '"');
}

/* Escape src into dst without surrounding quotes (always NUL-terminated when
 * dst && cap > 0; never truncates mid-escape). Returns bytes written excl. NUL. */
static inline size_t iso_json_escape(const char *src, char *dst, size_t cap) {
	static const char hex[] = "0123456789abcdef";
	if (!dst || cap == 0)
		return 0;
	if (!src) {
		dst[0] = '\0';
		return 0;
	}
	size_t w = 0;
	for (const unsigned char *p = (const unsigned char *)src; *p; p++) {
		unsigned char c = *p;
		const char *esc = NULL;
		switch (c) {
		case '"':  esc = "\\\""; break;
		case '\\': esc = "\\\\"; break;
		case '\b': esc = "\\b";  break;
		case '\f': esc = "\\f";  break;
		case '\n': esc = "\\n";  break;
		case '\r': esc = "\\r";  break;
		case '\t': esc = "\\t";  break;
		default:   break;
		}
		if (esc) {
			if (w + 2 >= cap)
				break;
			dst[w++] = esc[0];
			dst[w++] = esc[1];
		} else if (c < 0x20) {
			if (w + 6 >= cap)
				break;
			dst[w++] = '\\';
			dst[w++] = 'u';
			dst[w++] = '0';
			dst[w++] = '0';
			dst[w++] = hex[(c >> 4) & 0xf];
			dst[w++] = hex[c & 0xf];
		} else {
			if (w + 1 >= cap)
				break;
			dst[w++] = (char)c;
		}
	}
	dst[w] = '\0';
	return w;
}

static inline void iso_json_obj_begin(iso_json_w_t *w) {
	_iso_json_comma(w);
	if (w->depth >= ISO_JSON_MAX_DEPTH) {
		w->err = 1;
		return;
	}
	_iso_json_putc(w, '{');
	w->need_comma[w->depth++] = 0;
}

static inline void iso_json_obj_end(iso_json_w_t *w) {
	if (w->depth <= 0) {
		w->err = 1;
		return;
	}
	w->depth--;
	_iso_json_putc(w, '}');
}

static inline void iso_json_arr_begin(iso_json_w_t *w) {
	_iso_json_comma(w);
	if (w->depth >= ISO_JSON_MAX_DEPTH) {
		w->err = 1;
		return;
	}
	_iso_json_putc(w, '[');
	w->need_comma[w->depth++] = 0;
}

static inline void iso_json_arr_end(iso_json_w_t *w) {
	if (w->depth <= 0) {
		w->err = 1;
		return;
	}
	w->depth--;
	_iso_json_putc(w, ']');
}

static inline void iso_json_key(iso_json_w_t *w, const char *k) {
	_iso_json_comma(w);
	_iso_json_esc_str(w, k);
	_iso_json_putc(w, ':');
	if (w->depth > 0 && w->depth <= ISO_JSON_MAX_DEPTH)
		w->need_comma[w->depth - 1] = 0;
}

static inline void iso_json_str(iso_json_w_t *w, const char *v) {
	_iso_json_comma(w);
	_iso_json_esc_str(w, v);
}

static inline void iso_json_int(iso_json_w_t *w, int64_t v) {
	char tmp[32];
	size_t i = sizeof(tmp);
	uint64_t uv;
	bool neg = v < 0;

	_iso_json_comma(w);
	uv = neg ? (uint64_t)(-(v + 1)) + 1ULL : (uint64_t)v;
	do {
		tmp[--i] = (char)('0' + (uv % 10));
		uv /= 10;
	} while (uv > 0);
	if (neg)
		tmp[--i] = '-';
	_iso_json_puts(w, tmp + i, sizeof(tmp) - i);
}

static inline void iso_json_bool(iso_json_w_t *w, bool v) {
	_iso_json_comma(w);
	if (v)
		_iso_json_puts(w, "true", 4);
	else
		_iso_json_puts(w, "false", 5);
}

static inline void iso_json_null(iso_json_w_t *w) {
	_iso_json_comma(w);
	_iso_json_puts(w, "null", 4);
}

static inline void iso_json_raw(iso_json_w_t *w, const char *raw, size_t n) {
	_iso_json_comma(w);
	if (raw && n > 0)
		_iso_json_puts(w, raw, n);
}

static inline void iso_json_kv_str(iso_json_w_t *w, const char *k, const char *v) {
	iso_json_key(w, k);
	iso_json_str(w, v);
}

static inline void iso_json_kv_int(iso_json_w_t *w, const char *k, int64_t v) {
	iso_json_key(w, k);
	iso_json_int(w, v);
}

static inline void iso_json_kv_bool(iso_json_w_t *w, const char *k, bool v) {
	iso_json_key(w, k);
	iso_json_bool(w, v);
}

static inline void iso_json_kv_null(iso_json_w_t *w, const char *k) {
	iso_json_key(w, k);
	iso_json_null(w);
}

/* =========================================================================
 * 2. JSON Flat-Token Reader (flat token array, zero malloc)
 * ========================================================================= */

typedef enum {
	ISO_JSON_UNDEFINED = 0,
	ISO_JSON_OBJECT    = 1,
	ISO_JSON_ARRAY     = 2,
	ISO_JSON_STRING    = 3,
	ISO_JSON_PRIMITIVE = 4
} iso_json_type_t;

#define ISO_JSON_ERR_INVAL (-1)
#define ISO_JSON_ERR_NOMEM (-2)

typedef struct {
	iso_json_type_t type;
	uint32_t start;
	uint32_t end;
	int32_t size; /* number of direct child tokens (2 * pairs for OBJECT) */
} iso_json_tok_t;

static inline int iso_json_parse(const char *js, size_t len,
				 iso_json_tok_t *toks, size_t max_toks) {
	size_t pos = 0;
	int ntok = 0;
	int stack[ISO_JSON_MAX_DEPTH];
	int sp = 0;

	if ((!js && len > 0) || (!toks && max_toks > 0))
		return ISO_JSON_ERR_INVAL;

	while (pos < len) {
		char c = js[pos];
		if (c == ' ' || c == '\t' || c == '\r' || c == '\n' ||
		    c == ':' || c == ',') {
			pos++;
			continue;
		}
		if (c == '{' || c == '[') {
			if (sp > 0 && toks[stack[sp - 1]].type == ISO_JSON_OBJECT &&
			    (toks[stack[sp - 1]].size & 1) == 0)
				return ISO_JSON_ERR_INVAL;
			if ((size_t)ntok >= max_toks)
				return ISO_JSON_ERR_NOMEM;
			if (sp >= ISO_JSON_MAX_DEPTH)
				return ISO_JSON_ERR_INVAL;
			if (sp > 0)
				toks[stack[sp - 1]].size++;
			toks[ntok].type = (c == '{') ? ISO_JSON_OBJECT : ISO_JSON_ARRAY;
			toks[ntok].start = (uint32_t)pos;
			toks[ntok].end = 0;
			toks[ntok].size = 0;
			stack[sp++] = ntok++;
			pos++;
			continue;
		}
		if (c == '}' || c == ']') {
			iso_json_type_t want = (c == '}') ? ISO_JSON_OBJECT : ISO_JSON_ARRAY;
			if (sp <= 0)
				return ISO_JSON_ERR_INVAL;
			int idx = stack[--sp];
			if (toks[idx].type != want)
				return ISO_JSON_ERR_INVAL;
			if (want == ISO_JSON_OBJECT && (toks[idx].size & 1) != 0)
				return ISO_JSON_ERR_INVAL;
			toks[idx].end = (uint32_t)(pos + 1);
			pos++;
			continue;
		}
		if (c == '"') {
			size_t start = ++pos;
			while (pos < len) {
				if (js[pos] == '\\') {
					pos += 2;
					continue;
				}
				if (js[pos] == '"')
					break;
				pos++;
			}
			if (pos >= len)
				return ISO_JSON_ERR_INVAL;
			if ((size_t)ntok >= max_toks)
				return ISO_JSON_ERR_NOMEM;
			if (sp > 0)
				toks[stack[sp - 1]].size++;
			toks[ntok].type = ISO_JSON_STRING;
			toks[ntok].start = (uint32_t)start;
			toks[ntok].end = (uint32_t)pos;
			toks[ntok].size = 0;
			ntok++;
			pos++;
			continue;
		}
		/* Primitive: number, true, false, null */
		{
			size_t start = pos;
			if (sp > 0 && toks[stack[sp - 1]].type == ISO_JSON_OBJECT &&
			    (toks[stack[sp - 1]].size & 1) == 0)
				return ISO_JSON_ERR_INVAL;
			while (pos < len) {
				char p = js[pos];
				if (p == ' ' || p == '\t' || p == '\r' || p == '\n' ||
				    p == ',' || p == ':' || p == '}' || p == ']')
					break;
				pos++;
			}
			if (pos == start)
				return ISO_JSON_ERR_INVAL;
			if ((size_t)ntok >= max_toks)
				return ISO_JSON_ERR_NOMEM;
			if (sp > 0)
				toks[stack[sp - 1]].size++;
			toks[ntok].type = ISO_JSON_PRIMITIVE;
			toks[ntok].start = (uint32_t)start;
			toks[ntok].end = (uint32_t)pos;
			toks[ntok].size = 0;
			ntok++;
		}
	}

	if (sp != 0)
		return ISO_JSON_ERR_INVAL;
	return ntok;
}

/* Skip a token and all of its descendants, returning the index of the next sibling. */
static inline int iso_json_skip(const iso_json_tok_t *toks, int ntok, int idx) {
	if (idx < 0 || idx >= ntok)
		return ntok;
	int cur = idx + 1;
	int rem = toks[idx].size;
	while (rem > 0 && cur < ntok) {
		cur = iso_json_skip(toks, ntok, cur);
		rem--;
	}
	return cur;
}

/* Find a key in an object token (obj_idx); returns value token index or -1. */
static inline int iso_json_obj_get(const char *js, const iso_json_tok_t *toks,
				   int ntok, int obj_idx, const char *key) {
	if (obj_idx < 0 || obj_idx >= ntok || toks[obj_idx].type != ISO_JSON_OBJECT)
		return -1;
	size_t klen = 0;
	while (key[klen])
		klen++;

	int cur = obj_idx + 1;
	int pairs = toks[obj_idx].size / 2;
	for (int i = 0; i < pairs && cur + 1 < ntok; i++) {
		const iso_json_tok_t *kt = &toks[cur];
		int val_idx = cur + 1;
		if (kt->type == ISO_JSON_STRING &&
		    (size_t)(kt->end - kt->start) == klen) {
			bool eq = true;
			for (size_t j = 0; j < klen; j++) {
				if (js[kt->start + j] != key[j]) {
					eq = false;
					break;
				}
			}
			if (eq)
				return val_idx;
		}
		cur = iso_json_skip(toks, ntok, val_idx);
	}
	return -1;
}

static inline int _iso_json_hex(char c) {
	if (c >= '0' && c <= '9') return c - '0';
	if (c >= 'a' && c <= 'f') return c - 'a' + 10;
	if (c >= 'A' && c <= 'F') return c - 'A' + 10;
	return -1;
}

static inline int _iso_json_hex4(const char *s, uint32_t *out) {
	int h0 = _iso_json_hex(s[0]);
	int h1 = _iso_json_hex(s[1]);
	int h2 = _iso_json_hex(s[2]);
	int h3 = _iso_json_hex(s[3]);
	if (h0 < 0 || h1 < 0 || h2 < 0 || h3 < 0)
		return 0;
	*out = (uint32_t)((h0 << 12) | (h1 << 8) | (h2 << 4) | h3);
	return 1;
}

/* Unescape a STRING token into out[out_cap]; returns unescaped length or -1 on truncation.
 * Always NUL-terminates out when out && out_cap > 0. */
static inline int iso_json_unescape(const char *js, const iso_json_tok_t *tok,
				    char *out, size_t out_cap) {
	if (!tok || tok->type != ISO_JSON_STRING || !out || out_cap == 0)
		return -1;
	size_t o = 0;
	for (uint32_t i = tok->start; i < tok->end; i++) {
		char c = js[i];
		if (c == '\\' && i + 1 < tok->end) {
			i++;
			if (js[i] == 'u' && i + 4 < tok->end) {
				uint32_t cp = 0;
				if (_iso_json_hex4(js + i + 1, &cp)) {
					i += 4;
					if (cp >= 0xD800u && cp <= 0xDBFFu) {
						uint32_t lo = 0;
						if (i + 6 < tok->end &&
						    js[i + 1] == '\\' && js[i + 2] == 'u' &&
						    _iso_json_hex4(js + i + 3, &lo) &&
						    lo >= 0xDC00u && lo <= 0xDFFFu) {
							cp = 0x10000u + (((cp - 0xD800u) << 10) | (lo - 0xDC00u));
							i += 6;
						} else {
							cp = 0xFFFDu;
						}
					} else if (cp >= 0xDC00u && cp <= 0xDFFFu) {
						cp = 0xFFFDu;
					}
					if (cp < 0x80u) {
						if (o + 1 >= out_cap) { out[o] = '\0'; return -1; }
						out[o++] = (char)cp;
					} else if (cp < 0x800u) {
						if (o + 2 >= out_cap) { out[o] = '\0'; return -1; }
						out[o++] = (char)(0xC0u | (cp >> 6));
						out[o++] = (char)(0x80u | (cp & 0x3Fu));
					} else if (cp < 0x10000u) {
						if (o + 3 >= out_cap) { out[o] = '\0'; return -1; }
						out[o++] = (char)(0xE0u | (cp >> 12));
						out[o++] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
						out[o++] = (char)(0x80u | (cp & 0x3Fu));
					} else {
						if (o + 4 >= out_cap) { out[o] = '\0'; return -1; }
						out[o++] = (char)(0xF0u | (cp >> 18));
						out[o++] = (char)(0x80u | ((cp >> 12) & 0x3Fu));
						out[o++] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
						out[o++] = (char)(0x80u | (cp & 0x3Fu));
					}
					continue;
				}
			}
			switch (js[i]) {
			case '"':  c = '"';  break;
			case '\\': c = '\\'; break;
			case '/':  c = '/';  break;
			case 'b':  c = '\b'; break;
			case 'f':  c = '\f'; break;
			case 'n':  c = '\n'; break;
			case 'r':  c = '\r'; break;
			case 't':  c = '\t'; break;
			default:   c = js[i]; break;
			}
		}
		if (o + 1 >= out_cap) {
			out[o] = '\0';
			return -1;
		}
		out[o++] = c;
	}
	out[o] = '\0';
	return (int)o;
}

#endif /* TTYPT_ISO_JSON_H */
