#include <stdio.h>
#include <stdarg.h>
#include <unistd.h>
#include "system.h"
#include "common/utils.h"

static double baslangic = 0;
static pthread_mutex_t log_kilidi = PTHREAD_MUTEX_INITIALIZER;

static double saat_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000.0 + t.tv_nsec / 1000000.0;
}

void zaman_baslat(void)
{
    baslangic = saat_ms();
}

double zaman_ms(void)
{
    return saat_ms() - baslangic;
}

void uyu_ms(int ms)
{
    usleep(ms * 1000);
}

// pthread timedwait fonksiyonları gerçek saati istiyor, o yüzden REALTIME
struct timespec ileri_zaman(int ms)
{
    struct timespec t;
    clock_gettime(CLOCK_REALTIME, &t);
    t.tv_nsec += (long)ms * 1000000L;
    while (t.tv_nsec >= 1000000000L) {
        t.tv_nsec -= 1000000000L;
        t.tv_sec++;
    }
    return t;
}

// ekrana yazarken satırlar karışmasın diye kilit koyduk
void kaydet(const char *bicim, ...)
{
    va_list arg;

    pthread_mutex_lock(&log_kilidi);
    printf("[%9.3f] ", zaman_ms() / 1000.0);
    va_start(arg, bicim);
    vprintf(bicim, arg);
    va_end(arg);
    printf("\n");
    pthread_mutex_unlock(&log_kilidi);
}

void durum_bekle(int no, int durum, int hedef)
{
    pthread_mutex_lock(&sis.durum_kilidi);
    sis.is[no].durum = durum;
    sis.is[no].hedef = hedef;
    sis.is[no].bekleme_no++;   // yeni bir bekleme başladı
    pthread_mutex_unlock(&sis.durum_kilidi);
}

void durum_calis(int no)
{
    pthread_mutex_lock(&sis.durum_kilidi);
    sis.is[no].durum = CALISIYOR;
    sis.is[no].kurban = 0;
    pthread_mutex_unlock(&sis.durum_kilidi);
}

int kurban_mi(int no)
{
    int k;
    pthread_mutex_lock(&sis.durum_kilidi);
    k = sis.is[no].kurban;
    pthread_mutex_unlock(&sis.durum_kilidi);
    return k;
}
