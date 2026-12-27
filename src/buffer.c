#include <stdio.h>
#include <stdlib.h>
#include "buffer.h"
#include "common/utils.h"

// tamponu kurar, kilit ve koşul değişkenlerini hazırlar
int tampon_kur(Tampon *t, char ad, int boyut)
{
    t->ad = ad;
    t->boyut = boyut;
    t->adet = 0;
    t->bas = 0;
    t->son = 0;
    t->giren = t->cikan = t->tasinan = 0;
    t->bekleme_toplam = 0;
    t->veri = NULL;

    // boyutu sıfır olan tampon kullanılmıyor demek
    if (boyut > 0) {
        t->veri = malloc(sizeof(Oge) * boyut);
        if (t->veri == NULL) {
            perror("malloc");
            return -1;
        }
    }

    // her tamponun kilidi ve koşul değişkenleri ayrı
    pthread_mutex_init(&t->kilit, NULL);
    pthread_mutex_init(&t->tasima_kilidi, NULL);
    pthread_cond_init(&t->dolu_degil, NULL);
    pthread_cond_init(&t->bos_degil, NULL);
    return 0;
}

// ayrılan belleği ve kilitleri geri verir
void tampon_yoket(Tampon *t)
{
    free(t->veri);
    pthread_mutex_destroy(&t->kilit);
    pthread_mutex_destroy(&t->tasima_kilidi);
    pthread_cond_destroy(&t->dolu_degil);
    pthread_cond_destroy(&t->bos_degil);
}


// program biterken bekleyenlerin hepsini uyandırır
void tampon_uyandir(Tampon *t)
{
    pthread_mutex_lock(&t->kilit);
    pthread_cond_broadcast(&t->dolu_degil);
    pthread_cond_broadcast(&t->bos_degil);
    pthread_mutex_unlock(&t->kilit);
}

// izleyici görebilsin diye öge sayısının kopyasını günceller
static void adet_bildir(int tno)
{
    pthread_mutex_lock(&sis.durum_kilidi);
    sis.adet_kopya[tno] = sis.tampon[tno].adet;
    pthread_mutex_unlock(&sis.durum_kilidi);
}

// tamponun sonuna öge ekler, yer yoksa bekler
int tampon_ekle(int tno, Oge oge, IsParcacigi *ip)
{
    Tampon *t = &sis.tampon[tno];
    int bekledi = 0;
    double basla = 0;
    int sonuc = 0;

    pthread_mutex_lock(&t->kilit);
    kaydet("%s, %c tampon kilidini aldı", ip->ad, t->ad);

    
    while (t->adet == t->boyut && !atomic_load(&sis.dur)) {
        if (!bekledi) {
            bekledi = 1;
            basla = zaman_ms();
            durum_bekle(ip->no, DOLU_BEKLIYOR, tno);
            kaydet("%s bekliyor, %c tamponu dolu", ip->ad, t->ad);
        }
        if (kurban_mi(ip->no)) {
            sonuc = -2;
            break;
        }
        struct timespec son = ileri_zaman(20);
        pthread_cond_timedwait(&t->dolu_degil, &t->kilit, &son);
    }

    if (bekledi) {
        ip->bloke_ms += zaman_ms() - basla;
        ip->bloke_sayisi++;
        durum_calis(ip->no);
    }

    if (atomic_load(&sis.dur))
        sonuc = -1;

    // dairesel dizi olduğu için son indis başa sarar
    if (sonuc == 0) {
        oge.giris_zamani = zaman_ms();
        t->veri[t->son] = oge;
        t->son = (t->son + 1) % t->boyut;
        t->adet++;
        t->giren++;
        ip->uretilen++;
        adet_bildir(tno);
        kaydet("%s üretti: %d, tampon %c (%d/%d)", ip->ad, oge.deger, t->ad, t->adet, t->boyut);
        pthread_cond_signal(&t->bos_degil);
    }

    kaydet("%s, %c tampon kilidini bıraktı", ip->ad, t->ad);
    pthread_mutex_unlock(&t->kilit);
    return sonuc;
}

// tamponun başındaki öğeyi alır, veri yoksa bekler
int tampon_al(int tno, Oge *oge, IsParcacigi *ip)
{
    Tampon *t = &sis.tampon[tno];
    int bekledi = 0;
    double basla = 0;

    pthread_mutex_lock(&t->kilit);
    kaydet("%s, %c tampon kilidini aldı", ip->ad, t->ad);

    // boşsa bekliyoruz, uyanınca koşulu tekrar kontrol ediyoruz
    while (t->adet == 0 && !atomic_load(&sis.dur)) {
        if (!bekledi) {
            bekledi = 1;
            basla = zaman_ms();
            durum_bekle(ip->no, BOS_BEKLIYOR, tno);
            kaydet("%s bekliyor, %c tamponu boş", ip->ad, t->ad);
        }
        struct timespec son = ileri_zaman(20);
        pthread_cond_timedwait(&t->bos_degil, &t->kilit, &son);
    }

    if (bekledi) {
        ip->bloke_ms += zaman_ms() - basla;
        ip->bloke_sayisi++;
        durum_calis(ip->no);
    }

    if (atomic_load(&sis.dur)) {
        pthread_mutex_unlock(&t->kilit);
        return -1;
    }

    // en eski öğe alınır ve ne kadar beklediği hesaba eklenir
    *oge = t->veri[t->bas];
    t->bas = (t->bas + 1) % t->boyut;
    t->adet--;
    t->cikan++;
    t->bekleme_toplam += zaman_ms() - oge->giris_zamani;
    ip->tuketilen++;
    adet_bildir(tno);
    kaydet("%s tüketti: %d, tampon %c (%d/%d)", ip->ad, oge->deger, t->ad, t->adet, t->boyut);
    pthread_cond_signal(&t->dolu_degil);

    kaydet("%s, %c tampon kilidini bıraktı", ip->ad, t->ad);
    pthread_mutex_unlock(&t->kilit);
    return 0;
}