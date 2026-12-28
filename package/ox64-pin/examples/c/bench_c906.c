/* bench_c906: small C microbenchmark for comparing compiler flags on the Ox64.
 * Build on the Ox64:  make bench_c906
 * Run:                ./bench_c906
 * Each test prints its time in ms and a checksum, so results can be checked
 * to be identical between builds. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define BUF_SIZE (256 * 1024)
#define N_INTS 16384

static uint8_t src[BUF_SIZE];
static uint8_t dst[BUF_SIZE];
static int32_t ints[N_INTS];

static double now_ms(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

/* xorshift32: same deterministic data on every run. */
static uint32_t rng_state = 0x2545F491u;
static uint32_t rng(void)
{
	rng_state ^= rng_state << 13;
	rng_state ^= rng_state >> 17;
	rng_state ^= rng_state << 5;
	return rng_state;
}

static void fill_data(void)
{
	for (size_t i = 0; i < BUF_SIZE; i++)
		src[i] = (uint8_t)rng();
	for (size_t i = 0; i < N_INTS; i++)
		ints[i] = (int32_t)rng();
}

static uint32_t crc32_buf(const uint8_t *p, size_t n, uint32_t crc)
{
	crc = ~crc;
	for (size_t i = 0; i < n; i++) {
		crc ^= p[i];
		for (int b = 0; b < 8; b++)
			crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1)));
	}
	return ~crc;
}

static uint32_t bit_reverse32(uint32_t x)
{
	uint32_t r = 0;
	for (int i = 0; i < 32; i++) {
		r = (r << 1) | (x & 1);
		x >>= 1;
	}
	return r;
}

static uint64_t test_crc32(void)
{
	uint32_t c = 0;
	for (int i = 0; i < 32; i++)
		c = crc32_buf(src, BUF_SIZE, c);
	return c;
}

static uint64_t test_memcpy(void)
{
	uint64_t sum = 0;
	for (int i = 0; i < 200; i++) {
		memcpy(dst, src, BUF_SIZE);
		memmove(src + 1, src, BUF_SIZE - 1);
		sum += dst[i] + src[BUF_SIZE - 1 - i];
	}
	return sum + crc32_buf(dst, BUF_SIZE, 0);
}

static uint64_t test_mac(void)
{
	int64_t acc = 0;
	for (int r = 0; r < 200; r++)
		for (int i = 0; i < N_INTS; i++)
			acc += (int64_t)ints[i] * (int64_t)(i + r);
	return (uint64_t)acc;
}

static uint64_t test_bits(void)
{
	uint32_t acc = 0;
	for (int r = 0; r < 100; r++)
		for (int i = 0; i < N_INTS; i++)
			acc += bit_reverse32((uint32_t)ints[i] + r) ^
			       (uint32_t)__builtin_popcount((uint32_t)ints[i] ^ r);
	return acc;
}

static int cmp_int(const void *a, const void *b)
{
	int32_t x = *(const int32_t *)a;
	int32_t y = *(const int32_t *)b;
	return (x > y) - (x < y);
}

static uint64_t test_qsort(void)
{
	static int32_t work[N_INTS];
	uint64_t sum = 0;
	for (int r = 0; r < 20; r++) {
		memcpy(work, ints, sizeof(work));
		qsort(work, N_INTS, sizeof(work[0]), cmp_int);
		sum += (uint32_t)work[r] + (uint32_t)work[N_INTS / 2];
	}
	return sum;
}

static double run(const char *name, uint64_t (*fn)(void))
{
	double t0 = now_ms();
	uint64_t check = fn();
	double dt = now_ms() - t0;
	printf("%-16s %8.1f ms  check %016llx\n", name, dt, (unsigned long long)check);
	return dt;
}

int main(void)
{
	double total = 0.0;

	fill_data();
	printf("=== Ox64 C Benchmark ===\n");
	total += run("crc32", test_crc32);
	total += run("memcpy_memmove", test_memcpy);
	total += run("multiply_acc", test_mac);
	total += run("bitrev_popcount", test_bits);
	total += run("qsort", test_qsort);
	printf("%-16s %8.1f ms\n", "TOTAL", total);
	return 0;
}
