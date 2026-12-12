// SPDX-License-Identifier: GPL-3.0-or-later
#include "../power/power.c"
#include <assert.h>
#include <stdio.h>
static power_t p;
static power_in_t in;
static void reset(void) { p = (power_t){0}; in = (power_in_t){.valid = true, .mode = 1, .value = 10000, .dim_s = 30, .off_min = 5}; }
#define AT(t, want) assert(power_step(&p, &in, (t)) == (want))
int main(void) {
    reset(); AT(5000, PW_FULL); AT(34999, PW_FULL); AT(35000, PW_DIM); AT(304999, PW_DIM); AT(305000, PW_OFF); // süreler ilk çağrıdan sayılır
    reset(); AT(0, PW_FULL); AT(40000, PW_DIM); in.key = true; AT(40001, PW_FULL); in.key = false; AT(70000, PW_FULL); AT(70001, PW_DIM); // tuş uyandırır
    reset(); AT(0, PW_FULL); in.value = 10250; AT(30000, PW_DIM); in.value = 10251; AT(30001, PW_FULL); AT(60000, PW_FULL); AT(60001, PW_DIM); // eşik 10000/50+50 = 250
    reset(); in.value = 0; AT(0, PW_FULL); in.value = -50; AT(30000, PW_DIM); in.value = -51; AT(30001, PW_FULL);
    reset(); AT(0, PW_FULL); // yavaş kayma son etkinlikteki değere göre ölçülür
    in.value = 10200; AT(10000, PW_FULL); in.value = 10400; AT(20000, PW_FULL); AT(49999, PW_FULL); AT(50000, PW_DIM);
    reset(); AT(0, PW_FULL); in.mode = 2; AT(30000, PW_FULL); AT(59999, PW_FULL); AT(60000, PW_DIM); // mod değişimi
    reset(); AT(0, PW_FULL); in.valid = false; in.value = 999999; AT(30000, PW_FULL); in.value = -999999; AT(60000, PW_DIM); // geçersiz değer karşılaştırılmaz
    in.valid = true; in.value = 7; AT(60001, PW_FULL); in.value = 57; AT(90001, PW_DIM);
    reset(); AT(0, PW_FULL); in.alert = true; AT(30000, PW_FULL); AT(900000, PW_FULL); in.alert = false; AT(929999, PW_FULL); AT(930000, PW_DIM); // uyarıda asla kısılmaz
    reset(); AT(0, PW_FULL); in.charging = true; AT(900000, PW_FULL); in.charging = false; AT(929999, PW_FULL); AT(930000, PW_DIM);
    reset(); in.dim_s = 0; AT(0, PW_FULL); AT(299999, PW_FULL); AT(300000, PW_OFF);
    reset(); in.off_min = 0; AT(0, PW_FULL); AT(4000000000u, PW_DIM);
    reset(); in.dim_s = 0; in.off_min = 0; AT(0, PW_FULL); AT(4000000000u, PW_FULL);
    reset(); in.dim_s = 600; AT(0, PW_FULL); AT(299999, PW_FULL); AT(300000, PW_OFF); // kapanma önceliklidir
    reset(); in.dim_s = 65535; in.off_min = 255; AT(0, PW_FULL); AT(15299999, PW_FULL); AT(15300000, PW_OFF);
    reset(); AT(4294967290u, PW_FULL); AT(29993, PW_FULL); AT(29994, PW_DIM); // sayaç taşması
    reset(); in.value = INT32_MIN; AT(0, PW_FULL); AT(30000, PW_DIM); in.value = INT32_MAX; AT(30001, PW_FULL); in.value = INT32_MIN; AT(60001, PW_FULL);
    puts("test_power OK");
}
