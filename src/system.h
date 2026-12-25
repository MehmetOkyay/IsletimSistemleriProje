#ifndef SYSTEM_H
#define SYSTEM_H

#include <pthread.h>
#include <stdatomic.h>

#define TAMPON_SAYISI 2   // sadece A ve B var
#define MAX_IS 64

// bir iş parçacığı o an ne yapıyor
enum { CALISIYOR, DOLU_BEKLIYOR, BOS_BEKLIYOR, KILIT_BEKLIYOR };

enum { URETICI, TUKETICI };

typedef struct {
    int deger;
    double giris_zamani;   // tampona ne zaman girdi, bekleme süresi için lazım
} Oge;

typedef struct {
    char ad;
    int boyut;
    int adet;
    int bas;
    int son;
    Oge *veri;
    pthread_mutex_t kilit;
    pthread_cond_t dolu_degil;
    pthread_cond_t bos_degil;
    pthread_mutex_t tasima_kilidi;   // iki tamponu birden güncellerken kullanılıyor
    long giren;
    long cikan;
    long tasinan;
    double bekleme_toplam;
} Tampon;

typedef struct {
    char ad[8];
    int tur;
    int giris;       // tükettiği tampon, yoksa -1
    int cikis;       // ürettiği tampon, yoksa -1
    int sure_ms;
    int no;
    pthread_t tid;

    // bunlar durum kilidi ile korunuyor
    int durum;
    int hedef;       // beklediği tampon ya da kilit
    long bekleme_no;
    int kurban;

    // istatistikler, herkes kendisininkini yazıyor
    long uretilen;
    long tuketilen;
    long dusurulen;
    double bloke_ms;
    long bloke_sayisi;
} IsParcacigi;

typedef struct {
    Tampon tampon[TAMPON_SAYISI];
    IsParcacigi is[MAX_IS];
    int is_sayisi;
    int calisma_suresi;   // saniye
    int kilitli_mod;      // 1 ise aktarım yapanlar iki kilidi de alır

    pthread_mutex_t durum_kilidi;
    int adet_kopya[TAMPON_SAYISI];
    int kilit_sahibi[TAMPON_SAYISI];
    long kilitlenme_sayisi;
    long cekisme_sayisi;

    atomic_int dur;
} Sistem;

extern Sistem sis;

#endif
