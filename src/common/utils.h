#ifndef UTILS_H
#define UTILS_H

#include <time.h>

double zaman_ms(void);
void zaman_baslat(void);
void uyu_ms(int ms);
struct timespec ileri_zaman(int ms);
void kaydet(const char *bicim, ...);

// durum tablosunu güncelleyen fonksiyonlar
void durum_bekle(int no, int durum, int hedef);
void durum_calis(int no);
int kurban_mi(int no);

#endif
