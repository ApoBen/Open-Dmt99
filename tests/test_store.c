// SPDX-License-Identifier: GPL-3.0-or-later
#define HOST
#include "../hw/store.c"
#include <assert.h>
#include <stdio.h>

int main(void) {
    settings_t s, o, def;
    settings_default(&def);
    memset(store_sim, 0xFF, sizeof store_sim);
    store_erases = store_writes = 0;

    // Boş flash -> varsayılan
    assert(!store_load(&o) && memcmp(&o, &def, sizeof o) == 0);

    // Kaydet ve geri oku
    s = def; s.theme = 2; s.view = VIEW_LIST; s.last_mode = 5; s.brightness = 90;
    assert(store_save(&s) && store_writes == 1 && store_erases == 0);
    assert(store_load(&o) && memcmp(&o, &s, sizeof o) == 0);

    // Aynı ayar tekrar kaydedilirse flash yazılmaz
    assert(store_save(&s) && store_writes == 1 && store_erases == 0);

    // 256 yuvayı doldurup silme + başa sarma testi
    for (int i = 0; i < 300; i++) {
        s.last_mode = (uint8_t)(i % 14);
        s.theme = (uint8_t)((i / 14) % 4);
        assert(store_save(&s));
    }
    assert(store_erases == 1);
    assert(store_load(&o) && memcmp(&o, &s, sizeof o) == 0);

    // Son yuva bozulursa bir önceki geçerli yuvaya düşer
    settings_t prev = s;
    s.brightness = 50;
    assert(store_save(&s));
    // Son yazılan yuvayı boz
    uint32_t last = 0;
    for (uint32_t i = 0; i < STORE_SLOTS; i++) {
        if (store_sim[i * SETTINGS_SIZE] == 0xFF) break;
        last = i;
    }
    store_sim[last * SETTINGS_SIZE + 5] ^= 0x55;
    assert(store_load(&o) && memcmp(&o, &prev, sizeof o) == 0);

    // Eski dahili sayfadaki ayar, yeni bellek boşken bir kez taşınır
    memset(store_sim, 0xFF, sizeof store_sim);
    memset(store_legacy_sim, 0xFF, sizeof store_legacy_sim);
    settings_default(&s); s.theme = 2; s.style = 1;
    uint8_t pk[SETTINGS_SIZE];
    settings_pack(&s, pk);
    memcpy(store_legacy_sim, pk, SETTINGS_SIZE);
    store_writes = 0;
    assert(store_load(&o) && memcmp(&o, &s, sizeof o) == 0 && store_writes == 1);
    assert(memcmp(store_sim, pk, SETTINGS_SIZE) == 0);
    assert(store_load(&o) && store_writes == 1); // ikinci açılışta tekrar yazmaz

    puts("test_store OK");
}
