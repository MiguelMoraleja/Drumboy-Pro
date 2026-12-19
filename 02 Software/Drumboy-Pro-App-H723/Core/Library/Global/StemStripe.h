#ifndef __STEM_STRIPE_H
#define __STEM_STRIPE_H

/*
 * STEMS (V1.26, backlog 85): where the files of a take lie on the card.
 *
 * The recorder writes one chunk of every stream in turn (round-robin, StemRecorder.h). Made as separate files, each one
 * unbroken run of clusters, the streams lay far apart (a 60-minute file is 1.27 GB), so every write went to another
 * place of the card: a card is fast only when it is written in order, and an inexpensive one slows down to a fraction
 * when each write lands in another of its allocation units (the take ended with CARD FELL BEHIND).
 *
 * So the files of a take share one run of clusters: first the head of every file (its WAV header, kStemDataOffset),
 * then the data in stripes of one chunk, file after file:
 *
 *     [head 0][head 1] .. [head n-1][stripe 0 of 0][stripe 0 of 1] .. [stripe 0 of n-1][stripe 1 of 0] ..
 *
 * Each file is an ordinary FAT file whose cluster chain jumps from stripe to stripe, and the recorder's chunks reach
 * the card as one sequential run, as a single file would. A region index is a cluster's place in the run (0 first).
 *
 * C, hardware-free: FatFs (ff.c, f_stripe_link) and the recorder both use it (02 Software/tests/test_stemfat.cpp).
 */

#include <stdint.h>

typedef struct StemStripe_ {
    uint32_t files;    /* n, at least 1 */
    uint32_t head;     /* clusters of each file's head, at least 1 */
    uint32_t stripe;   /* clusters of a stripe (a chunk), at least 1 */
    uint32_t stripes;  /* stripes of data per file */
} StemStripe;

/* The clusters of one file, and of the whole run. */
static inline uint32_t stemStripeFileClusters(const StemStripe* s_) { return s_->head + s_->stripes * s_->stripe; }
static inline uint32_t stemStripeTotal(const StemStripe* s_) { return s_->files * stemStripeFileClusters(s_); }

/* The region index of cluster c_ (0 first, below stemStripeFileClusters) of file k_. */
static inline uint32_t stemStripeIndex(const StemStripe* s_, uint32_t k_, uint32_t c_) {
    if (c_ < s_->head) return k_ * s_->head + c_;
    const uint32_t d = c_ - s_->head;
    return s_->files * s_->head + ((d / s_->stripe) * s_->files + k_) * s_->stripe + d % s_->stripe;
}

/* The file (k_) and its cluster (c_) at region index i_. */
static inline void stemStripeWhere(const StemStripe* s_, uint32_t i_, uint32_t* k_, uint32_t* c_) {
    const uint32_t heads = s_->files * s_->head;
    if (i_ < heads) {
        *k_ = i_ / s_->head;
        *c_ = i_ % s_->head;
        return;
    }
    const uint32_t d = i_ - heads, row = s_->files * s_->stripe;
    *k_ = (d % row) / s_->stripe;
    *c_ = s_->head + (d / row) * s_->stripe + (d % row) % s_->stripe;
}

/* What the FAT holds at region index i_ when every file keeps its first keep_ clusters (0: none, the run is free;
   stemStripeFileClusters: all, as made): 0 free, 1 the last cluster of its file, or 2 + the region index of the next. */
static inline uint32_t stemStripeLink(const StemStripe* s_, uint32_t i_, uint32_t keep_) {
    uint32_t k = 0, c = 0;
    stemStripeWhere(s_, i_, &k, &c);
    if (c >= keep_) return 0;
    if (c + 1u >= keep_) return 1;
    return 2u + stemStripeIndex(s_, k, c + 1u);
}

/* The first region index whose link changes when the files, kept whole until now, are cut to keep_ clusters each:
   the run from there on is what a cut writes (once, in order). */
static inline uint32_t stemStripeCutFrom(const StemStripe* s_, uint32_t keep_) {
    if (keep_ <= s_->head) return 0;
    const uint32_t row = (keep_ - 1u - s_->head) / s_->stripe;  /* the stripe holding each file's new last cluster */
    return s_->files * s_->head + row * s_->files * s_->stripe;
}

/* The region index of the first cluster of data stripe r_ of file k_ (the recorder's chunk r_ of that stream). */
static inline uint32_t stemStripeChunk(const StemStripe* s_, uint32_t k_, uint32_t r_) {
    return s_->files * s_->head + (r_ * s_->files + k_) * s_->stripe;
}

#endif
