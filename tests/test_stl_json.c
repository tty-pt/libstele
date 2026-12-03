#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ttypt/stl_json.h"

static int cmp_score_desc(const void *a, const void *b)
{
	const stl_json_t *ja = *(const stl_json_t *const *)a;
	const stl_json_t *jb = *(const stl_json_t *const *)b;
	double sa = stl_json_get_double(stl_json_obj_get(ja, "score"));
	double sb = stl_json_get_double(stl_json_obj_get(jb, "score"));
	if (sa < sb) return 1;
	if (sa > sb) return -1;
	return 0;
}

static void test_parse_and_accessors(void)
{
	const char *src =
		"{\n"
		"  \"nullv\": null,\n"
		"  \"t\": true,\n"
		"  \"f\": false,\n"
		"  \"i\": -9223372036854775807,\n"
		"  \"d\": 0.75,\n"
		"  \"exp\": 1.5e2,\n"
		"  \"s\": \"caf\\u00e9 \\u20ac \\ud83d\\ude00 \\\"hi\\\"\\n\\\\/\",\n"
		"  \"lone\": \"\\ud83d\",\n"
		"  \"arr\": [1, \"two\", {\"nested\": true}],\n"
		"  \"empty_obj\": {},\n"
		"  \"empty_arr\": []\n"
		"}";
	stl_json_t *root = stl_json_parse(src);
	assert(root != NULL);
	assert(stl_json_is_type(root, STL_JSON_OBJECT));
	assert(stl_json_obj_len(root) == 11);

	stl_json_t *nv = NULL;
	assert(stl_json_obj_get_ex(root, "nullv", &nv) && stl_json_is_type(nv, STL_JSON_NULL));
	assert(!stl_json_obj_get_ex(root, "missing", &nv) && nv == NULL);

	assert(stl_json_get_bool(stl_json_obj_get(root, "t")) == true);
	assert(stl_json_get_bool(stl_json_obj_get(root, "f")) == false);
	assert(stl_json_get_int64(stl_json_obj_get(root, "i")) == -9223372036854775807LL);
	assert(fabs(stl_json_get_double(stl_json_obj_get(root, "d")) - 0.75) < 1e-12);
	assert(fabs(stl_json_get_double(stl_json_obj_get(root, "exp")) - 150.0) < 1e-12);
	/* Cross-coercion across numeric/bool types */
	assert(stl_json_get_int(stl_json_obj_get(root, "exp")) == 150);
	assert(fabs(stl_json_get_double(stl_json_obj_get(root, "t")) - 1.0) < 1e-12);

	const char *s = stl_json_obj_get_str(root, "s");
	assert(s != NULL);
	assert(strcmp(s, "caf\xc3\xa9 \xe2\x82\xac \xf0\x9f\x98\x80 \"hi\"\n\\/") == 0);
	assert(strcmp(stl_json_obj_get_str(root, "lone"), "\xef\xbf\xbd") == 0);

	/* Explicit number-to-string buffer helper */
	char nbuf[64];
	assert(strcmp(stl_json_to_str_buf(stl_json_obj_get(root, "d"), nbuf, sizeof(nbuf)), "0.75") == 0);
	assert(strcmp(stl_json_to_str_buf(stl_json_obj_get(root, "i"), nbuf, sizeof(nbuf)), "-9223372036854775807") == 0);
	assert(stl_json_to_str_buf(stl_json_obj_get(root, "nullv"), nbuf, sizeof(nbuf)) == NULL);

	stl_json_t *arr = stl_json_obj_get(root, "arr");
	assert(stl_json_arr_len(arr) == 3);
	assert(stl_json_get_int(stl_json_arr_get(arr, 0)) == 1);
	assert(strcmp(stl_json_get_str(stl_json_arr_get(arr, 1)), "two") == 0);
	assert(stl_json_get_bool(stl_json_obj_get(stl_json_arr_get(arr, 2), "nested")) == true);

	/* Round-trip stringify */
	char *out = stl_json_stringify(root);
	assert(out != NULL);
	stl_json_t *rt = stl_json_parse(out);
	assert(rt != NULL);
	assert(strcmp(stl_json_obj_get_str(rt, "s"), s) == 0);
	assert(stl_json_get_int64(stl_json_obj_get(rt, "i")) == -9223372036854775807LL);
	free(out);
	stl_json_free(rt);
	stl_json_free(root);
}

static void test_mutation_clone_sort_flags(void)
{
	stl_json_t *o = stl_json_new_obj();
	assert(stl_json_obj_set_str(o, "a", "first") == 0);
	assert(stl_json_obj_set_int(o, "b", 2) == 0);
	assert(stl_json_obj_set_str(o, "c", "</script>") == 0);
	/* Replace existing key in place (insertion order preserved) */
	assert(stl_json_obj_set_str(o, "a", "updated") == 0);
	assert(stl_json_obj_len(o) == 3);
	assert(strcmp(stl_json_obj_key_at(o, 0), "a") == 0);
	assert(strcmp(stl_json_get_str(stl_json_obj_val_at(o, 0)), "updated") == 0);

	/* Delete middle key */
	assert(stl_json_obj_del(o, "b") == true);
	assert(stl_json_obj_del(o, "nope") == false);
	assert(stl_json_obj_len(o) == 2);
	assert(strcmp(stl_json_obj_key_at(o, 1), "c") == 0);

	/* Plain vs HTML-safe vs Pretty */
	char *plain = stl_json_stringify_ext(o, STL_JSON_PLAIN);
	assert(strcmp(plain, "{\"a\":\"updated\",\"c\":\"</script>\"}") == 0);
	free(plain);

	char *hs = stl_json_stringify_ext(o, STL_JSON_HTML_SAFE);
	assert(strcmp(hs, "{\"a\":\"updated\",\"c\":\"\\u003c\\/script>\"}") == 0);
	free(hs);

	char *pretty = stl_json_stringify_ext(o, STL_JSON_PRETTY);
	assert(strcmp(pretty, "{\n  \"a\": \"updated\",\n  \"c\": \"</script>\"\n}") == 0);
	free(pretty);

	/* Clone is fully independent */
	stl_json_t *cl = stl_json_clone(o);
	assert(cl != NULL);
	stl_json_obj_set_str(o, "a", "mutated");
	assert(strcmp(stl_json_obj_get_str(cl, "a"), "updated") == 0);
	stl_json_free(cl);
	stl_json_free(o);

	/* Array delete & sort */
	stl_json_t *arr = stl_json_new_arr();
	double scores[4] = { 0.2, 0.9, 0.5, 0.7 };
	for (int i = 0; i < 4; i++) {
		stl_json_t *item = stl_json_new_obj();
		stl_json_obj_set_int(item, "id", i);
		stl_json_obj_set_double(item, "score", scores[i]);
		stl_json_arr_add(arr, item);
	}
	stl_json_arr_sort(arr, cmp_score_desc);
	assert(stl_json_get_int(stl_json_obj_get(stl_json_arr_get(arr, 0), "id")) == 1);
	assert(stl_json_get_int(stl_json_obj_get(stl_json_arr_get(arr, 1), "id")) == 3);
	assert(stl_json_get_int(stl_json_obj_get(stl_json_arr_get(arr, 2), "id")) == 2);
	assert(stl_json_get_int(stl_json_obj_get(stl_json_arr_get(arr, 3), "id")) == 0);

	assert(stl_json_arr_del(arr, 1, 2) == 0);
	assert(stl_json_arr_len(arr) == 2);
	assert(stl_json_get_int(stl_json_obj_get(stl_json_arr_get(arr, 0), "id")) == 1);
	assert(stl_json_get_int(stl_json_obj_get(stl_json_arr_get(arr, 1), "id")) == 0);
	stl_json_free(arr);
}

static void test_streaming_buf(void)
{
	stl_json_buf_t b;
	stl_json_buf_init(&b, STL_JSON_PLAIN);
	stl_json_buf_obj_begin(&b);
	stl_json_buf_kv_str(&b, "model", "bge");
	stl_json_buf_key(&b, "embedding");
	stl_json_buf_arr_begin(&b);
	for (int i = 0; i < 256; i++)
		stl_json_buf_double(&b, (double)i * 0.25);
	stl_json_buf_arr_end(&b);
	stl_json_buf_kv_double(&b, "nan_guard", NAN);
	stl_json_buf_kv_double(&b, "inf_guard", INFINITY);
	stl_json_buf_obj_end(&b);
	char *s = stl_json_buf_take(&b);
	assert(s != NULL);

	stl_json_t *p = stl_json_parse(s);
	assert(p != NULL);
	assert(strcmp(stl_json_obj_get_str(p, "model"), "bge") == 0);
	assert(stl_json_arr_len(stl_json_obj_get(p, "embedding")) == 256);
	assert(stl_json_is_type(stl_json_obj_get(p, "nan_guard"), STL_JSON_NULL));
	assert(stl_json_is_type(stl_json_obj_get(p, "inf_guard"), STL_JSON_NULL));
	stl_json_free(p);
	free(s);
}

static void test_malformed_inputs(void)
{
	const char *bad[] = {
		"",
		"   ",
		"{",
		"[1,2,",
		"{\"a\":1,}",
		"{a:1}",
		"01",
		"-",
		"1.",
		"1e",
		"\"unterminated",
		"\"bad\nctrl\"",
		"\"\\x20\"",
		"\"\\u123\"",
		"true false",
		"{\"a\":1} trailing",
		"nul",
	};
	for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
		stl_json_t *v = stl_json_parse(bad[i]);
		if (v) {
			fprintf(stderr, "FAIL: expected NULL for bad JSON[%zu]: %s\n", i, bad[i]);
			stl_json_free(v);
			abort();
		}
	}
	assert(stl_json_parse(NULL) == NULL);
}

int main(void)
{
	test_parse_and_accessors();
	test_mutation_clone_sort_flags();
	test_streaming_buf();
	test_malformed_inputs();
	printf("test_stl_json: ALL PASSED (sizeof(stl_json_t)=%zu)\n", sizeof(stl_json_t));
	return 0;
}
