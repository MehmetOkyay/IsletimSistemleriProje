#ifndef BUFFER_H
#define BUFFER_H

#include "system.h"

int tampon_kur(Tampon *t, char ad, int boyut);
void tampon_yoket(Tampon *t);
void tampon_uyandir(Tampon *t);

// 0 başarılı, -1 program bitiyor, -2 kilitlenme yüzünden vazgeçildi
int tampon_ekle(int tno, Oge oge, IsParcacigi *ip);
int tampon_al(int tno, Oge *oge, IsParcacigi *ip);

#endif
