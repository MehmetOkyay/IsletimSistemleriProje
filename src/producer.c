#include <stdlib.h>
#include "system.h"
#include "buffer.h"
#include "isler.h"
#include "common/utils.h"

// üretici belli aralıklarla sayı üretip tampona koyar
void *uretici(void *arg)
{
    IsParcacigi *ip = arg;
    unsigned int tohum = 100 + ip->no;

    while (!atomic_load(&sis.dur)) {
        uyu_ms(ip->sure_ms);
        if (atomic_load(&sis.dur))
            break;

        Oge oge;
        oge.deger = rand_r(&tohum) % 1000;
        oge.giris_zamani = 0;

        int s = tampon_ekle(ip->cikis, oge, ip);
        if (s == -1)
            break;
        if (s == -2)
            ip->dusurulen++;
    }
    return NULL;
}
