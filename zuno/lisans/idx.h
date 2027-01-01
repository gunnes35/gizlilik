/* Kesin süre ve konum tablosu. MP3/AAC/AC3/DTS gibi "ham" biçimlerde süre bilgisi dosyada yoktur ya da yanlış olabilir;
   bu yüzden bütün ses kareleri sayılır: n karesi, dosyadaki yeri ve başlangıç zamanı (mikrosaniye). */
#ifndef IDX_H
#define IDX_H
#include <stdlib.h>
#include <string.h>
typedef struct Idx { int64_t *pos, *us, total; int n, cap; } Idx;
static int idx_needed(const AVFormatContext *f) {
    static const char *const raw[] = {"mp3", "aac", "ac3", "eac3", "dts", "truehd", "mlp", "loas", 0};
    for (int i = 0; raw[i]; i++) if (!strcmp(f->iformat->name, raw[i])) return 1; return 0;
}
static void idx_free(Idx *x) { free(x->pos); free(x->us); memset(x, 0, sizeof *x); }
/* f baştan sona okunur; cancel dolarsa bırakılır. */
static int idx_build(Idx *x, AVFormatContext *f, int si, volatile int *cancel) {
    AVPacket *p = av_packet_alloc(); AVStream *s = f->streams[si]; int64_t t = 0, last = -1; memset(x, 0, sizeof *x);
    while (!(cancel && *cancel) && av_read_frame(f, p) >= 0) {
        if (p->stream_index == si && p->duration > 0) {
            if (p->pos > last) {
                if (x->n == x->cap) { x->cap = x->cap ? x->cap * 2 : 8192; x->pos = (int64_t*)realloc(x->pos, x->cap * 8); x->us = (int64_t*)realloc(x->us, x->cap * 8); if (!x->pos || !x->us) abort(); }
                x->pos[x->n] = last = p->pos; x->us[x->n++] = av_rescale_q(t, s->time_base, AV_TIME_BASE_Q);
            }
            t += p->duration;
        }
        av_packet_unref(p);
    }
    x->total = av_rescale_q(t, s->time_base, AV_TIME_BASE_Q); av_packet_free(&p);
    if ((cancel && *cancel) || x->n < 2) { idx_free(x); return 0; } return 1;
}
static int idx_find(const int64_t *a, int n, int64_t v) { int lo = 0, hi = n - 1; while (lo < hi) { int m = (lo + hi + 1) / 2; if (a[m] <= v) lo = m; else hi = m - 1; } return lo; }
/* Hedeften birkaç kare önceye gider (MP3 bit deposu ve AAC örtüşmesi için). */
static int idx_seek(const Idx *x, AVFormatContext *f, int si, int64_t us) { int i = idx_find(x->us, x->n, us) - 12; return av_seek_frame(f, si, x->pos[i < 0 ? 0 : i], AVSEEK_FLAG_BYTE); }
/* Atlamadan sonra okunan paketin gerçek zamanını yazar. */
static void idx_stamp(const Idx *x, AVStream *s, AVPacket *p) { if (p->pos >= 0) p->pts = p->dts = av_rescale_q(x->us[idx_find(x->pos, x->n, p->pos)], AV_TIME_BASE_Q, s->time_base); }
#endif
