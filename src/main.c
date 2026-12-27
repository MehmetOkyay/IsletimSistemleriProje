#include <stdio.h>
#include <string.h>
#include <sys/resource.h>
#include "system.h"
#include "config.h"
#include "buffer.h"
#include "isler.h"
#include "common/utils.h"

Sistem sis;

// süre bitince her iş parçacığının ve tamponların ölçümlerini yazar
static void sonuclari_yazdir(double sure_sn)
{
    long uretilen = 0, tuketilen = 0, dusurulen = 0, bloke_sayisi = 0, cikan = 0;
    double bloke = 0, tamponda = 0;

    printf("\nSONUÇLAR\n");
    printf("%-5s %-9s %-9s %-9s %-13s %s\n",
           "ad", "koyulan", "alinan", "birakilan", "bloke(ms)", "ort bloke(ms)");

    // önce iş parçacığı başına değerler ve toplamlar
    for (int i = 0; i < sis.is_sayisi; i++) {
        IsParcacigi *ip = &sis.is[i];
        printf("%-5s %-9ld %-9ld %-9ld %-13.1f %.2f\n", ip->ad, ip->uretilen,
               ip->tuketilen, ip->dusurulen, ip->bloke_ms,
               ip->bloke_sayisi ? ip->bloke_ms / ip->bloke_sayisi : 0.0);
        uretilen += ip->uretilen;
        tuketilen += ip->tuketilen;
        dusurulen += ip->dusurulen;
        bloke += ip->bloke_ms;
        bloke_sayisi += ip->bloke_sayisi;
    }

    // tamponlar kuruluyor, kilitlerin başta sahibi yok
    for (int i = 0; i < TAMPON_SAYISI; i++) {
        Tampon *t = &sis.tampon[i];
        if (t->boyut <= 0) continue;
        cikan += t->cikan;
        tamponda += t->bekleme_toplam;
        printf("Tampon %c: giren %ld, çıkan %ld, sonda kalan %d, ortalama bekleme %.2f ms\n",
               t->ad, t->giren, t->cikan, t->adet,
               t->cikan ? t->bekleme_toplam / t->cikan : 0.0);
    }

    // işlemci süresini işletim sisteminden alıyoruz
    struct rusage r;
    getrusage(RUSAGE_SELF, &r);
    double cpu = r.ru_utime.tv_sec + r.ru_stime.tv_sec +
                 (r.ru_utime.tv_usec + r.ru_stime.tv_usec) / 1000000.0;

    printf("Çalışma süresi: %.1f sn\n", sure_sn);
    printf("Toplam koyulan: %ld, toplam alınan: %ld, bırakılan: %ld\n", uretilen, tuketilen, dusurulen);
    printf("Verim: %.1f öğe/sn\n", tuketilen / sure_sn);
    printf("Ortalama tamponda bekleme: %.2f ms\n", cikan ? tamponda / cikan : 0.0);
    printf("Toplam bloke süresi: %.1f ms, ortalama bloke: %.2f ms\n",
           bloke, bloke_sayisi ? bloke / bloke_sayisi : 0.0);
    printf("İş parçacığı başına bloke oranı: %%%.1f\n",
           100.0 * bloke / (sure_sn * 1000.0 * sis.is_sayisi));
    printf("CPU kullanımı: %%%.1f\n", 100.0 * cpu / sure_sn);
    printf("Kilit çekişmesi: %ld\n", sis.cekisme_sayisi);
    printf("Kilitlenme sayısı: %ld (dakikada %.1f)\n",
           sis.kilitlenme_sayisi, sis.kilitlenme_sayisi * 60.0 / sure_sn);
}

// program ayar dosyasının adını parametre olarak alır
int main(int argc, char *argv[])
{
    if (argc != 2) {
        fprintf(stderr, "kullanım: %s ayar_dosyasi\n", argv[0]);
        return 1;
    }

    // ayar dosyası okunamazsa devam etmiyoruz
    static Ayar ayar;
    if (ayar_oku(argv[1], &ayar) != 0)
        return 1;

    ayar_yazdir(&ayar);

    for (int i = 0; i < TAMPON_SAYISI; i++) {
        if (tampon_kur(&sis.tampon[i], 'A' + i, ayar.boyut[i]) != 0)
            return 1;
        sis.kilit_sahibi[i] = -1;
    }

    // okunan ayarlar ortak yapıya aktarılıyor
    pthread_mutex_init(&sis.durum_kilidi, NULL);
    sis.is_sayisi = ayar.is_sayisi;
    sis.calisma_suresi = ayar.calisma_suresi;
    sis.kilitli_mod = ayar.kilitli_mod;
    memcpy(sis.is, ayar.is, sizeof(IsParcacigi) * ayar.is_sayisi);
    atomic_store(&sis.dur, 0);
    zaman_baslat();

    // önce izleyici sonra üretici ve tüketiciler açılır
    pthread_t izleyici;
    int acilan = 0;
    int hata = 0;

    if (pthread_create(&izleyici, NULL, kilitlenme_izle, NULL) != 0) {
        fprintf(stderr, "izleyici açılamadı\n");
        return 1;
    }

    for (int i = 0; i < sis.is_sayisi; i++) {
        void *(*f)(void *) = sis.is[i].tur == URETICI ? uretici : tuketici;
        if (pthread_create(&sis.is[i].tid, NULL, f, &sis.is[i]) != 0) {
            fprintf(stderr, "%s açılamadı\n", sis.is[i].ad);
            hata = 1;
            break;
        }
        acilan++;
    }

    // ana iş parçacığı çalışma süresi boyunca uyur
    if (!hata)
        uyu_ms(sis.calisma_suresi * 1000);

    // süre doldu, herkese dur diyoruz
    atomic_store(&sis.dur, 1);
    double sure = zaman_ms() / 1000.0;
    for (int i = 0; i < TAMPON_SAYISI; i++)
        tampon_uyandir(&sis.tampon[i]);

    // hepsinin bitmesini bekliyoruz
    for (int i = 0; i < acilan; i++)
        pthread_join(sis.is[i].tid, NULL);
    pthread_join(izleyici, NULL);

    // sonuçlar yazılıp kaynaklar geri veriliyor
    sonuclari_yazdir(sure);

    for (int i = 0; i < TAMPON_SAYISI; i++)
        tampon_yoket(&sis.tampon[i]);
    pthread_mutex_destroy(&sis.durum_kilidi);
    return hata;
}
