#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include "config.h"

// süresi yazılmayan iş parçacığı için ms cinsinden değer
#define VARSAYILAN_SURE 10

// A için 0, B için 1, başka bir şey gelirse -1
static int tampon_no(const char *s)
{
    if (strcmp(s, "A") == 0) return 0;
    if (strcmp(s, "B") == 0) return 1;
    return -1;
}

// yorumu ve boşlukları atıyoruz satırdan
static void temizle(char *satir)
{
    char *y = strstr(satir, "//");
    if (y) *y = '\0';

    int j = 0;
    for (int i = 0; satir[i]; i++) {
        if (!isspace((unsigned char)satir[i]))
            satir[j++] = satir[i];
    }
    satir[j] = '\0';
}

// isim daha önce geçtiyse onu döndürür, geçmediyse yeni açar
static IsParcacigi *is_bul(Ayar *a, const char *ad)
{
    for (int i = 0; i < a->is_sayisi; i++)
        if (strcmp(a->is[i].ad, ad) == 0)
            return &a->is[i];

    if (a->is_sayisi >= MAX_IS || strlen(ad) >= sizeof(a->is[0].ad))
        return NULL;

    IsParcacigi *ip = &a->is[a->is_sayisi];
    memset(ip, 0, sizeof(*ip));
    strcpy(ip->ad, ad);
    ip->no = a->is_sayisi++;
    ip->tur = -1;
    ip->giris = -1;
    ip->cikis = -1;
    ip->sure_ms = 0;
    return ip;
}

// P1>A, A>C1 ve B>C3>A şeklindeki satırlar
static int baglanti_oku(Ayar *a, char *satir)
{
    char *p[3];
    int n = 0;
    char *parca = strtok(satir, ">");
    while (parca && n < 3) {
        p[n++] = parca;
        parca = strtok(NULL, ">");
    }
    if (parca || n < 2) return -1;

    IsParcacigi *ip;
    // sağ tarafta tampon varsa üretici, yoksa tüketici
    if (n == 2 && tampon_no(p[1]) >= 0) {
        ip = is_bul(a, p[0]);
        if (!ip) return -1;
        ip->tur = URETICI;
        ip->cikis = tampon_no(p[1]);
    } else {
        if (tampon_no(p[0]) < 0) return -1;
        ip = is_bul(a, p[1]);
        if (!ip) return -1;
        ip->tur = TUKETICI;
        ip->giris = tampon_no(p[0]);
        if (n == 3) {
            ip->cikis = tampon_no(p[2]);
            if (ip->cikis < 0) return -1;
        }
    }
    return 0;
}

// ayar dosyasını okuyup yapıyı doldurur, hata varsa -1 döner
int ayar_oku(const char *dosya, Ayar *a)
{
    FILE *f = fopen(dosya, "r");
    if (!f) {
        perror(dosya);
        return -1;
    }

    memset(a, 0, sizeof(*a));
    a->calisma_suresi = 10;

    char satir[256];
    int satir_no = 0;
    int hata = 0;

    // dosya satır satır okunuyor
    while (fgets(satir, sizeof(satir), f)) {
        satir_no++;
        temizle(satir);
        if (satir[0] == '\0') continue;

        char *iki = strchr(satir, ':');

        if ((satir[0] == 'A' || satir[0] == 'B') && satir[1] == '[') {
            a->boyut[satir[0] - 'A'] = atoi(satir + 2);
        } else if (strncmp(satir, "t:", 2) == 0) {
            a->calisma_suresi = atoi(satir + 2);
        } else if (strncmp(satir, "kilitli:", 8) == 0) {
            a->kilitli_mod = atoi(satir + 8);
        } else if (strchr(satir, '>')) {
            if (baglanti_oku(a, satir) != 0) hata = 1;
        } else if (iki) {
            *iki = '\0';
            IsParcacigi *ip = is_bul(a, satir);
            if (ip && atoi(iki + 1) > 0)
                ip->sure_ms = atoi(iki + 1);
            else
                hata = 1;
        } else {
            hata = 1;
        }

        if (hata) {
            fprintf(stderr, "%s dosyasında %d. satır hatalı\n", dosya, satir_no);
            fclose(f);
            return -1;
        }
    }
    fclose(f);

    // okuma bitti, şimdi eksik bir şey var mı bakıyoruz
    if (a->is_sayisi < 3) {
        fprintf(stderr, "en az 3 iş parçacığı olmalı\n");
        return -1;
    }
    if (a->calisma_suresi <= 0) {
        fprintf(stderr, "çalışma süresi sıfırdan büyük olmalı\n");
        return -1;
    }

    for (int i = 0; i < a->is_sayisi; i++) {
        IsParcacigi *ip = &a->is[i];
        if (ip->tur < 0) {
            fprintf(stderr, "%s için bağlantı yazılmamış\n", ip->ad);
            return -1;
        }
        if ((ip->giris >= 0 && a->boyut[ip->giris] <= 0) ||
            (ip->cikis >= 0 && a->boyut[ip->cikis] <= 0)) {
            fprintf(stderr, "%s kullandığı tamponun boyutu verilmemiş\n", ip->ad);
            return -1;
        }
        // süresi yazılmayanlar oluyor, örnekteki C3 gibi
        if (ip->sure_ms == 0)
            ip->sure_ms = VARSAYILAN_SURE;
    }
    return 0;
}

// okunan ayarları ekrana yazar, kontrol için
void ayar_yazdir(const Ayar *a)
{
    printf("Tampon A: %d, Tampon B: %d, süre: %d sn, kilitli mod: %d\n",
           a->boyut[0], a->boyut[1], a->calisma_suresi, a->kilitli_mod);
    for (int i = 0; i < a->is_sayisi; i++) {
        const IsParcacigi *ip = &a->is[i];
        printf("  %-4s %s", ip->ad, ip->tur == URETICI ? "üretici " : "tüketici");
        if (ip->giris >= 0) printf("  alır: %c", 'A' + ip->giris);
        if (ip->cikis >= 0) printf("  koyar: %c", 'A' + ip->cikis);
        printf("  süre: %d ms\n", ip->sure_ms);
    }
}