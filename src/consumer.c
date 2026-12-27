#include <stdlib.h>
#include <errno.h>
#include "system.h"
#include "buffer.h"
#include "isler.h"
#include "common/utils.h"

// taşıma kilidini bırakır, önce sahiplik kaydı silinir
static void kilit_birak(int tno, IsParcacigi *ip)
{
    pthread_mutex_lock(&sis.durum_kilidi);
    sis.kilit_sahibi[tno] = -1;
    pthread_mutex_unlock(&sis.durum_kilidi);

    pthread_mutex_unlock(&sis.tampon[tno].tasima_kilidi);
    kaydet("%s, %c taşıma kilidini bıraktı", ip->ad, 'A' + tno);
}

// kilidi alana kadar dener. kurban seçilirse ya da süre biterse -1 döner
static int kilit_al(int tno, IsParcacigi *ip)
{
    pthread_mutex_t *m = &sis.tampon[tno].tasima_kilidi;
    int bekledi = 0;
    double basla = 0;
    int sonuc = 0;

    // kilit boşsa hemen alınır, doluysa bekleme durumuna geçilir
    if (pthread_mutex_trylock(m) != 0) {
        bekledi = 1;
        basla = zaman_ms();
        durum_bekle(ip->no, KILIT_BEKLIYOR, tno);
        pthread_mutex_lock(&sis.durum_kilidi);
        sis.cekisme_sayisi++;
        pthread_mutex_unlock(&sis.durum_kilidi);
        kaydet("%s, %c taşıma kilidini bekliyor", ip->ad, 'A' + tno);

        while (1) {
            if (atomic_load(&sis.dur) || kurban_mi(ip->no)) {
                sonuc = -1;
                break;
            }
            // sonsuza kadar beklememek için süreli kilit istiyoruz
            struct timespec son = ileri_zaman(10);
            int r = pthread_mutex_timedlock(m, &son);
            if (r == 0)
                break;
            if (r != ETIMEDOUT) {
                sonuc = -1;
                break;
            }
        }
    }

    // kilidi alan kendini sahip olarak yazar, izleyici buradan okur
    if (sonuc == 0) {
        pthread_mutex_lock(&sis.durum_kilidi);
        sis.kilit_sahibi[tno] = ip->no;
        pthread_mutex_unlock(&sis.durum_kilidi);
        kaydet("%s, %c taşıma kilidini aldı", ip->ad, 'A' + tno);
    }

    if (bekledi) {
        ip->bloke_ms += zaman_ms() - basla;
        ip->bloke_sayisi++;
        durum_calis(ip->no);
    }
    return sonuc;
}

// A dan B ye taşıyan önce A yı sonra B yi kilitler, B den A ya taşıyan tam tersini
static void ortak_guncelle(IsParcacigi *ip, unsigned int *tohum)
{
    while (!atomic_load(&sis.dur)) {
        if (kilit_al(ip->giris, ip) != 0)
            continue;

        uyu_ms(2);   // ikinci kilitten önce oyalanıyor

        if (kilit_al(ip->cikis, ip) != 0) {
            // vazgeçip elindekini bırakıyor, biraz sonra yine dener
            kilit_birak(ip->giris, ip);
            uyu_ms(1 + rand_r(tohum) % 10);
            continue;
        }

        sis.tampon[ip->giris].tasinan++;
        sis.tampon[ip->cikis].tasinan++;

        kilit_birak(ip->cikis, ip);
        kilit_birak(ip->giris, ip);
        return;
    }
}

// tüketici tampondan alır ve işler
// çıkış tamponu varsa sonucu oraya koyar
void *tuketici(void *arg)
{
    IsParcacigi *ip = arg;
    unsigned int tohum = 500 + ip->no;
    Oge oge;

    while (!atomic_load(&sis.dur)) {
        // tampon boşsa burada veri gelene kadar beklenir
        if (tampon_al(ip->giris, &oge, ip) != 0)
            break;

        uyu_ms(ip->sure_ms);   // hesaplama yapıyormuş gibi

        // sadece tüketenler başa döner
        if (ip->cikis < 0)
            continue;

        // bu kısım yalnız kilitlenme deneyinde çalışır
        if (sis.kilitli_mod && ip->cikis != ip->giris)
            ortak_guncelle(ip, &tohum);

        // aldığını işleyip diğer tampona koyuyor
        oge.deger = (oge.deger + 1) % 1000;
        int s = tampon_ekle(ip->cikis, oge, ip);
        if (s == -1)
            break;
        if (s == -2) {
            ip->dusurulen++;
            kaydet("%s elindeki öğeyi bıraktı", ip->ad);
        }
    }
    return NULL;
}