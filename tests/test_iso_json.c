#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ttypt/iso_json.h"

int main(void) {
	char buf[256];
	iso_json_w_t w;

	iso_json_w_init(&w, buf, sizeof(buf));
	iso_json_obj_begin(&w);
	iso_json_kv_str(&w, "name", "stele\n\"v2\"");
	iso_json_kv_int(&w, "count", -42);
	iso_json_kv_bool(&w, "ok", true);
	iso_json_key(&w, "tags");
	iso_json_arr_begin(&w);
	iso_json_str(&w, "a");
	iso_json_str(&w, "b");
	iso_json_arr_end(&w);
	iso_json_obj_end(&w);

	assert(w.err == 0);
	assert(strcmp(buf,
		"{\"name\":\"stele\\n\\\"v2\\\"\",\"count\":-42,\"ok\":true,\"tags\":[\"a\",\"b\"]}") == 0);

	iso_json_tok_t toks[32];
	int n = iso_json_parse(buf, w.len, toks, 32);
	assert(n == 11);
	assert(toks[0].type == ISO_JSON_OBJECT);
	assert(toks[0].size == 8); /* 4 keys + 4 values */
	assert(toks[1].type == ISO_JSON_STRING);
	assert(strncmp(buf + toks[1].start, "name", toks[1].end - toks[1].start) == 0);
	assert(toks[8].type == ISO_JSON_ARRAY);
	assert(toks[8].size == 2);

	int name_idx = iso_json_obj_get(buf, toks, n, 0, "name");
	assert(name_idx == 2);
	char name_out[64];
	int ulen = iso_json_unescape(buf, &toks[name_idx], name_out, sizeof(name_out));
	assert(ulen > 0 && strcmp(name_out, "stele\n\"v2\"") == 0);

	int tags_idx = iso_json_obj_get(buf, toks, n, 0, "tags");
	assert(tags_idx == 8);
	assert(iso_json_obj_get(buf, toks, n, 0, "missing") == -1);

	/* Error-path and object invariant checks */
	assert(iso_json_parse(buf, w.len, toks, 4) == ISO_JSON_ERR_NOMEM);
	assert(iso_json_parse("{\"a\"}", 5, toks, 8) == ISO_JSON_ERR_INVAL);
	assert(iso_json_parse("{1:2}", 5, toks, 8) == ISO_JSON_ERR_INVAL);
	assert(iso_json_parse("{{}:1}", 6, toks, 8) == ISO_JSON_ERR_INVAL);
	assert(iso_json_parse(NULL, 5, toks, 8) == ISO_JSON_ERR_INVAL);

	/* HTML-safe script embedding + \uXXXX round-trip + raw fragment */
	char hbuf[256];
	iso_json_w_t hw;
	iso_json_w_init(&hw, hbuf, sizeof(hbuf));
	hw.html_safe = 1;
	iso_json_obj_begin(&hw);
	iso_json_kv_str(&hw, "s", "</script>");
	iso_json_key(&hw, "extra");
	iso_json_raw(&hw, "{\"k\":1}", 7);
	iso_json_obj_end(&hw);
	assert(hw.err == 0);
	assert(strcmp(hbuf, "{\"s\":\"\\u003c\\/script>\",\"extra\":{\"k\":1}}") == 0);

	int hn = iso_json_parse(hbuf, hw.len, toks, 32);
	assert(hn > 0);
	int si = iso_json_obj_get(hbuf, toks, hn, 0, "s");
	assert(si > 0);
	char sout[64];
	assert(iso_json_unescape(hbuf, &toks[si], sout, sizeof(sout)) == 9);
	assert(strcmp(sout, "</script>") == 0);

	/* UTF-8 \uXXXX decode (2-byte, 3-byte, UTF-16 surrogate pair, lone surrogate) */
	const char *ujs = "{\"u\":\"caf\\u00e9 \\u20ac \\ud83d\\ude00\",\"lone\":\"\\ud83d\"}";
	int un = iso_json_parse(ujs, strlen(ujs), toks, 16);
	assert(un == 5);
	int ui = iso_json_obj_get(ujs, toks, un, 0, "u");
	assert(ui == 2);
	char uout[64];
	assert(iso_json_unescape(ujs, &toks[ui], uout, sizeof(uout)) > 0);
	assert(strcmp(uout, "caf\xc3\xa9 \xe2\x82\xac \xf0\x9f\x98\x80") == 0);
	int li = iso_json_obj_get(ujs, toks, un, 0, "lone");
	assert(li == 4);
	assert(iso_json_unescape(ujs, &toks[li], uout, sizeof(uout)) == 3);
	assert(strcmp(uout, "\xef\xbf\xbd") == 0);

	/* Truncated unescape returns -1 and still NUL-terminates prefix */
	char trunc[4];
	assert(iso_json_unescape(ujs, &toks[ui], trunc, sizeof(trunc)) == -1);
	assert(strcmp(trunc, "caf") == 0);

	/* Unquoted escape helper + mid-escape boundary safety */
	char esc[64];
	size_t elen = iso_json_escape("a\"b\\c\n\r\t\b\f\x01", esc, sizeof(esc));
	assert(strcmp(esc, "a\\\"b\\\\c\\n\\r\\t\\b\\f\\u0001") == 0);
	assert(elen == strlen(esc));
	char tiny[4];
	assert(iso_json_escape("a\"b", tiny, sizeof(tiny)) == 3);
	assert(strcmp(tiny, "a\\\"") == 0);
	assert(iso_json_escape(NULL, tiny, sizeof(tiny)) == 0 && tiny[0] == '\0');

	printf("test_iso_json: OK (%d tokens)\n", n);
	return 0;
}
