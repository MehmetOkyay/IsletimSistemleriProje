#include <stdio.h>
#include <string.h>
#include "system.h"
#include "isler.h"
#include "common/utils.h"

// izleyicinin kaç ms de bir bakacağı
#define KONTROL_MS 50

// bekleyen biri yakında devam edebilir mi diye bakıyoruz
// ilerler dizisi o ana kadar kurtulabileceğini bildiklerimiz
static int devam_edebilir(int i, const int *ilerler)
{
    IsParcacigi *ip = &sis.is[i];
    int h = ip->hedef;

    if (ip->durum == CALISIYOR)
        return 1;

    if (ip->durum == KILIT_BEKLIYOR) {
        int s = sis.kilit_sahibi[h];
        return s < 0 || ilerler[s];
    }

    if (ip->durum == DOLU_BEKLIYOR) {
        if (sis.adet_kopya[h] < sis.tampon[h].boyut)
            return 1;
        // o tampondan alan birisi çalışabiliyorsa yer açılır
        for (int j = 0; j < sis.is_sayisi; j++)
            if (sis.is[j].giris == h && ilerler[j])
                return 1;
        return 0;
    }

    // boş bekliyor
    if (sis.adet_kopya[h] > 0)
        return 1;
    for (int j = 0; j < sis.is_sayisi; j++)
        if (sis.is[j].cikis == h && ilerler[j])
            return 1;
    return 0;
}

// wait for grafiğinde kilit sahiplerini takip edip döngüyü yazdırır
static void dongu_yazdir(int ilk)
{
    int gorulen[MAX_IS] = {0};
    char yazi[512] = "";
    int i = ilk;

    while (i >= 0 && !gorulen[i] && sis.is[i].durum == KILIT_BEKLIYOR) {
        gorulen[i] = 1;
        strncat(yazi, sis.is[i].ad, sizeof(yazi) - strlen(yazi) - 1);
        strncat(yazi, ", ", sizeof(yazi) - strlen(yazi) - 1);
        i = sis.kilit_sahibi[sis.is[i].hedef];
    }
    if (i >= 0 && gorulen[i]) {
        strncat(yazi, sis.is[i].ad, sizeof(yazi) - strlen(yazi) - 1);
        kaydet("döngüsel bekleme zinciri: %s", yazi);
    }
}

// takılan iş parçacığının neyi beklediğini yazar
static void bekleyeni_yazdir(int i)
{
    IsParcacigi *ip = &sis.is[i];
    char t = 'A' + ip->hedef;

    if (ip->durum == KILIT_BEKLIYOR) {
        int s = sis.kilit_sahibi[ip->hedef];
        kaydet("  %s, %c kilidini bekliyor, kilit şu an %s elinde",
               ip->ad, t, s >= 0 ? sis.is[s].ad : "kimsenin");
    } else if (ip->durum == DOLU_BEKLIYOR) {
        kaydet("  %s, dolu olan %c tamponunda yer bekliyor", ip->ad, t);
    } else {
        kaydet("  %s, boş olan %c tamponunda veri bekliyor", ip->ad, t);
    }
}

// izleyici iş parçacığı, kilitlenmeyi arar ve çözer
void *kilitlenme_izle(void *arg)
{
    (void)arg;
    // önceki kontrolde takılı görülenlerin bekleme numarası
    long onceki[MAX_IS];
    long bildirilen[MAX_IS];
    double son_ozet = 0;

    for (int i = 0; i < MAX_IS; i++)
        onceki[i] = bildirilen[i] = -1;

    while (!atomic_load(&sis.dur)) {
        uyu_ms(KONTROL_MS);

        // tabloya bakarken kimse değiştirmesin
        pthread_mutex_lock(&sis.durum_kilidi);

        // yeni ilerleyebilen çıkmayana kadar tekrar tarıyoruz
        int ilerler[MAX_IS] = {0};
        int degisti = 1;
        while (degisti) {
            degisti = 0;
            for (int i = 0; i < sis.is_sayisi; i++) {
                if (!ilerler[i] && devam_edebilir(i, ilerler)) {
                    ilerler[i] = 1;
                    degisti = 1;
                }
            }
        }

        // iki kontrolde de aynı beklemede takılı kaldıysa gerçekten kilitlenmiş say
        int takilan[MAX_IS];
        int n = 0;
        int yeni = 0;
        int bloke = 0;
        for (int i = 0; i < sis.is_sayisi; i++) {
            if (sis.is[i].durum != CALISIYOR)
                bloke++;
            if (ilerler[i]) {
                onceki[i] = -1;
                continue;
            }
            if (onceki[i] == sis.is[i].bekleme_no) {
                takilan[n++] = i;
                if (bildirilen[i] != sis.is[i].bekleme_no)
                    yeni = 1;
            }
            onceki[i] = sis.is[i].bekleme_no;
        }

        // kurban hala elindekini bırakmadıysa aynı kilitlenmeyi tekrar sayma
        for (int k = 0; k < n; k++)
            if (sis.is[takilan[k]].kurban)
                yeni = 0;

        // yeni bir kilitlenme bulunduysa sayacı artır ve bildir
        if (yeni) {
            int kurban = -1;

            sis.kilitlenme_sayisi++;
            kaydet("KİLİTLENME TESPİT EDİLDİ, takılan iş parçacığı sayısı: %d", n);

            for (int k = 0; k < n; k++) {
                int i = takilan[k];
                bildirilen[i] = sis.is[i].bekleme_no;
                bekleyeni_yazdir(i);

                // kurban elinde kilit olan biri olmalı yoksa bir işe yaramıyor o yoksa dolu tamponda bekleyen seçilir
                if (sis.is[i].durum == KILIT_BEKLIYOR &&
                    sis.kilit_sahibi[sis.is[i].giris] == i)
                    kurban = i;
                else if (kurban < 0 && sis.is[i].durum == DOLU_BEKLIYOR)
                    kurban = i;
            }

            for (int k = 0; k < n; k++) {
                if (sis.is[takilan[k]].durum == KILIT_BEKLIYOR) {
                    dongu_yazdir(takilan[k]);
                    break;
                }
            }

            // kurban işareti görünce elindekini bırakacak
            if (kurban >= 0) {
                sis.is[kurban].kurban = 1;
                kaydet("çözüm için kurban seçildi: %s", sis.is[kurban].ad);
            }
        }

        // arada bir kaç kişi bloke onu da gösterelim
        if (zaman_ms() - son_ozet >= 5000) {
            son_ozet = zaman_ms();
            kaydet("izleme: bloke iş parçacığı %d, kilit çekişmesi %ld, kilitlenme %ld",
                   bloke, sis.cekisme_sayisi, sis.kilitlenme_sayisi);
        }

        pthread_mutex_unlock(&sis.durum_kilidi);
    }
    return NULL;
}
