#include <stdio.h>
#include "config.h"
#include "buffer.h"

Sistem sis;

// şimdilik sadece ayar dosyasını okuyup tamponları kuruyor
// iş parçacıkları sonra eklenecek
int main(int argc, char *argv[])
{
    if (argc != 2) {
        fprintf(stderr, "kullanım: %s ayar_dosyasi\n", argv[0]);
        return 1;
    }

    static Ayar ayar;
    if (ayar_oku(argv[1], &ayar) != 0)
        return 1;

    ayar_yazdir(&ayar);

    for (int i = 0; i < TAMPON_SAYISI; i++)
        if (tampon_kur(&sis.tampon[i], 'A' + i, ayar.boyut[i]) != 0)
            return 1;

    for (int i = 0; i < TAMPON_SAYISI; i++)
        tampon_yoket(&sis.tampon[i]);
    return 0;
}
