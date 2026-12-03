#include <ttypt/stl_job.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

enum {
	KIND_HASH_MIX = 1,
	KIND_FAIL     = 2,
	KIND_EMPTY    = 3
};

typedef struct {
	uint32_t seed;
	uint32_t rounds;
} mix_in_t;

typedef struct {
	uint32_t seed;
	uint32_t digest;
} mix_out_t;

static uint32_t ref_mix(uint32_t seed, uint32_t rounds)
{
	uint32_t h = seed ^ 0x9e3779b9u;
	for (uint32_t i = 0; i < rounds; i++) {
		h ^= h >> 16;
		h *= 0x7feb352du;
		h ^= h >> 15;
		h *= 0x846ca68bu;
		h ^= h >> 16;
		h += i;
	}
	return h;
}

static int32_t test_exec(uint32_t kind, const void *in_buf, uint32_t in_len,
	void *out_buf, uint32_t out_cap)
{
	if (kind == KIND_FAIL)
		return -1;
	if (kind == KIND_EMPTY)
		return 0;
	if (kind == KIND_HASH_MIX) {
		if (!in_buf || in_len != sizeof(mix_in_t) || !out_buf || out_cap < sizeof(mix_out_t))
			return -1;
		const mix_in_t *in = (const mix_in_t *)in_buf;
		mix_out_t out;
		out.seed = in->seed;
		out.digest = ref_mix(in->seed, in->rounds);
		memcpy(out_buf, &out, sizeof(out));
		return (int32_t)sizeof(out);
	}
	return -1;
}

static void test_multithread_pool(void)
{
	assert(stl_job_init("/unused.wasm", 4, test_exec) == 0);
	assert(stl_job_worker_count() >= 1u);

	/* Submit 300 jobs across two waves to verify slot reuse past 256 */
	for (int wave = 0; wave < 2; wave++) {
		stl_job_id_t ids[160];
		for (uint32_t i = 0; i < 160; i++) {
			mix_in_t in = { .seed = (uint32_t)(wave * 1000 + i), .rounds = 2000u };
			ids[i] = stl_job_submit(KIND_HASH_MIX, &in, sizeof(in), sizeof(mix_out_t));
			assert(ids[i] != 0u);
		}
		for (uint32_t i = 0; i < 160; i++) {
			while (stl_job_poll(ids[i]) == STL_JOB_PENDING)
				usleep(200);
			assert(stl_job_poll(ids[i]) == STL_JOB_READY);
			mix_out_t out;
			int32_t n = stl_job_take(ids[i], &out, sizeof(out));
			assert(n == (int32_t)sizeof(out));
			uint32_t expected_seed = (uint32_t)(wave * 1000 + i);
			assert(out.seed == expected_seed);
			assert(out.digest == ref_mix(expected_seed, 2000u));
			/* Stale ID must now be invalid */
			assert(stl_job_poll(ids[i]) == STL_JOB_INVALID);
			assert(stl_job_take(ids[i], &out, sizeof(out)) == -1);
		}
	}

	/* Error propagation and 0-byte output */
	stl_job_id_t err_id = stl_job_submit(KIND_FAIL, NULL, 0, 16);
	assert(err_id != 0u);
	while (stl_job_poll(err_id) == STL_JOB_PENDING)
		usleep(200);
	assert(stl_job_poll(err_id) == STL_JOB_ERROR);
	assert(stl_job_take(err_id, NULL, 0) == -1);
	assert(stl_job_poll(err_id) == STL_JOB_INVALID);

	stl_job_id_t empty_id = stl_job_submit(KIND_EMPTY, NULL, 0, 0);
	assert(empty_id != 0u);
	while (stl_job_poll(empty_id) == STL_JOB_PENDING)
		usleep(200);
	assert(stl_job_poll(empty_id) == STL_JOB_READY);
	assert(stl_job_take(empty_id, NULL, 0) == 0);

	stl_job_shutdown();
}

static void test_cooperative_fallback(void)
{
	assert(stl_job_init("/unused.wasm", 0, test_exec) == 0);
	assert(stl_job_worker_count() == 0u);

	stl_job_id_t ids[8];
	for (uint32_t i = 0; i < 8; i++) {
		mix_in_t in = { .seed = 42u + i, .rounds = 500u };
		ids[i] = stl_job_submit(KIND_HASH_MIX, &in, sizeof(in), sizeof(mix_out_t));
		assert(ids[i] != 0u);
		assert(stl_job_poll(ids[i]) == STL_JOB_PENDING);
	}

	/* Step 3 at a time */
	assert(stl_job_step(3) == 3u);
	assert(stl_job_poll(ids[0]) == STL_JOB_READY);
	assert(stl_job_poll(ids[2]) == STL_JOB_READY);
	assert(stl_job_poll(ids[3]) == STL_JOB_PENDING);

	/* Step remaining */
	assert(stl_job_step(10) == 5u);
	assert(stl_job_step(1) == 0u);

	for (uint32_t i = 0; i < 8; i++) {
		mix_out_t out;
		int32_t n = stl_job_take(ids[i], &out, sizeof(out));
		assert(n == (int32_t)sizeof(out));
		assert(out.digest == ref_mix(42u + i, 500u));
	}

	stl_job_shutdown();
}

int main(void)
{
	test_multithread_pool();
	test_cooperative_fallback();
	printf("test_stl_job: PASS\n");
	return 0;
}
