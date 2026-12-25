#ifndef CONFIG_H
#define CONFIG_H

#include "system.h"

typedef struct {
    int boyut[TAMPON_SAYISI];
    int calisma_suresi;
    int kilitli_mod;
    int is_sayisi;
    IsParcacigi is[MAX_IS];
} Ayar;

int ayar_oku(const char *dosya, Ayar *a);
void ayar_yazdir(const Ayar *a);

#endif
