/*
 * OVR_32: Paragraph-granularity split-direction custom conventional-RAM heap
 * Permanent allocations grow upward from g_heap_start; LRU cache allocations
 * grow downward from g_heap_end via ovr32_malloc_high (tracking g_lru_min_seg).
 * Original STRONG.EXE overlay 32 (seg[61], 1,735 bytes, 10 functions).
 */
#include <alloc.h>
#include <dos.h>
#include <mem.h>
#include <stdio.h>
#include "strong.h"
#include "globals.h"

/* Accessors for paragraph block headers at seg:0000 */
#define BLK_SIZE(seg)      (*(word far *)MK_FP((seg), 0))
#define BLK_PREV_USED(seg) (*(word far *)MK_FP((seg), 2))
#define BLK_PREV_FREE(seg) (*(word far *)MK_FP((seg), 8))

/* 0x0000: Validate that ptr is a custom heap pointer (offset == 4, seg in range) */
byte far ovr32_check_ptr(void far *ptr)
{
    word off = FP_OFF(ptr);
    word seg = FP_SEG(ptr);

    if (off == 4 && seg >= g_heap_start && seg < g_heap_end) {
        return 0;
    }
    ovr00_wait_key();
    printf("Bad Pointer %lx \r", (dword)ptr);
    ovr00_wait_key();
    return 1;
}

/* 0x0039: Copy >64KB far buffers in 0xff00-byte normalized chunks */
void far ovr32_memcpy_huge(void far *dst, void far *src, dword len)
{
    byte far *d = (byte far *)dst;
    byte far *s = (byte far *)src;
    word chunk;

    while (len > 0UL) {
        d = (byte far *)ovr00_norm_ptr(d);
        s = (byte far *)ovr00_norm_ptr(s);
        chunk = (len > 0xff00UL) ? 0xff00U : (word)len;
        memmove(d, s, chunk);
        d += chunk;
        s += chunk;
        len -= chunk;
    }
}

/* 0x00b1: Claim remaining DOS far heap and initialize custom paragraph arena */
void far ovr32_init_heap(void)
{
    void far *raw;
    word mcb_seg;

    raw = farmalloc(farcoreleft() - 4UL);
    mcb_seg = FP_SEG(raw);
    g_heap_start = mcb_seg + 1;

    BLK_SIZE(g_heap_start)      = BLK_SIZE(mcb_seg) - 1;
    BLK_PREV_USED(g_heap_start) = 0;
    BLK_PREV_FREE(g_heap_start) = g_heap_start;

    g_heap_end    = g_heap_start + BLK_SIZE(g_heap_start);
    g_lru_min_seg = g_heap_end;
    g_use_custom_heap = 1;
}

/* 0x0121: Step to next block segment in arena (0 -> first; returns 0 at end) */
word far ovr32_next_block(word seg)
{
    word next;

    if (seg == 0) {
        return g_heap_start;
    }

    next = seg + BLK_SIZE(seg);
    if (next == g_heap_end) {
        return 0;
    }
    if (next < g_heap_start || next > g_heap_end) {
        printf("Str %x %x  \r", seg, BLK_SIZE(seg), next);
        ovr00_wait_key();
        printf("Bad heap @%x S%x Z%x P%x  \r",
               seg, BLK_SIZE(seg), BLK_PREV_USED(seg), BLK_PREV_FREE(seg));
        ovr00_wait_key();
        return 0;
    }
    return next;
}

/* 0x01b9: Update the following block's back-link to point to seg */
void far ovr32_fixup_next_prev(word seg)
{
    word next = ovr32_next_block(seg);

    if (next != 0) {
        if (BLK_PREV_USED(next) == 0) {
            BLK_PREV_FREE(next) = seg;
        } else {
            BLK_PREV_USED(next) = seg;
        }
    }
}

/* 0x01ed: First-fit low allocation below g_lru_min_seg */
void far * far ovr32_malloc(dword size)
{
    word need_paras = (word)((size + 19UL) >> 4);
    word seg = 0;
    word cur_size;

    while ((seg = ovr32_next_block(seg)) != 0) {
        if (seg >= g_lru_min_seg) {
            return NULL;
        }
        cur_size = BLK_SIZE(seg);
        if (BLK_PREV_USED(seg) == 0 && cur_size >= need_paras) {
            BLK_SIZE(seg)      = need_paras;
            BLK_PREV_USED(seg) = BLK_PREV_FREE(seg);
            if (cur_size > need_paras) {
                word rem_seg = seg + need_paras;
                BLK_SIZE(rem_seg)      = cur_size - need_paras;
                BLK_PREV_USED(rem_seg) = 0;
                BLK_PREV_FREE(rem_seg) = seg;
                ovr32_fixup_next_prev(rem_seg);
            }
            return MK_FP(seg, 4);
        }
    }
    return NULL;
}

/* 0x02a4: Resize an existing custom-heap allocation (shrink, grow in-place, or move) */
void far * far ovr32_realloc(void far *ptr, dword size)
{
    word seg;
    word need_paras, cur_size, next_seg, next_size;
    word new_seg, blk_size;

    if (ovr32_check_ptr(ptr) != 0) {
        return NULL;
    }

    seg        = FP_SEG(ptr);
    need_paras = (word)((size + 19UL) >> 4);
    cur_size   = BLK_SIZE(seg);

    if (need_paras == cur_size) {
        return ptr;
    }

    if (need_paras < cur_size) {
        next_seg = seg + cur_size;
        if (next_seg < g_heap_end && BLK_PREV_USED(next_seg) == 0) {
            BLK_SIZE(seg + need_paras) = (cur_size - need_paras) + BLK_SIZE(next_seg);
        } else {
            BLK_SIZE(seg + need_paras) = cur_size - need_paras;
        }
        BLK_PREV_USED(seg + need_paras) = 0;
        BLK_PREV_FREE(seg + need_paras) = seg;
        BLK_SIZE(seg) = need_paras;
        ovr32_fixup_next_prev(seg + need_paras);
        return ptr;
    }

    /* Try to expand into an immediately following free block */
    next_seg  = seg + cur_size;
    if (next_seg < g_heap_end && BLK_PREV_USED(next_seg) == 0) {
        next_size = BLK_SIZE(next_seg);
        if (cur_size + next_size >= need_paras) {
            BLK_SIZE(seg) = need_paras;
            if (cur_size + next_size > need_paras) {
                word rem_seg = seg + need_paras;
                BLK_SIZE(rem_seg)      = (cur_size + next_size) - need_paras;
                BLK_PREV_USED(rem_seg) = 0;
                BLK_PREV_FREE(rem_seg) = seg;
                ovr32_fixup_next_prev(rem_seg);
            } else {
                ovr32_fixup_next_prev(seg);
            }
            return ptr;
        }
    }

    /* Otherwise relocate to first fitting low block below g_lru_min_seg */
    new_seg = 0;
    do {
        new_seg = ovr32_next_block(new_seg);
        if (new_seg == 0 || new_seg >= g_lru_min_seg) {
            return NULL;
        }
        blk_size = BLK_SIZE(new_seg);
    } while (BLK_PREV_USED(new_seg) != 0 || blk_size < need_paras);

    BLK_SIZE(new_seg)      = need_paras;
    BLK_PREV_USED(new_seg) = BLK_PREV_FREE(new_seg);
    if (blk_size > need_paras) {
        word rem_seg = new_seg + need_paras;
        BLK_SIZE(rem_seg)      = blk_size - need_paras;
        BLK_PREV_USED(rem_seg) = 0;
        BLK_PREV_FREE(rem_seg) = new_seg;
        ovr32_fixup_next_prev(rem_seg);
    } else {
        ovr32_fixup_next_prev(new_seg);
    }

    ovr32_memcpy_huge(MK_FP(new_seg, 4), ptr, ((dword)cur_size << 4) - 4UL);
    ovr32_free(ptr);
    return MK_FP(new_seg, 4);
}

/* 0x04ec: Allocate from the HIGHEST fitting free block (top-down LRU pool) */
void far * far ovr32_malloc_high(dword size)
{
    word need_paras = (word)((size + 19UL) >> 4);
    word seg = 0;
    word best_seg = 0;
    word cur_size, alloc_seg, prev_seg;

    while ((seg = ovr32_next_block(seg)) != 0) {
        if (BLK_PREV_USED(seg) == 0 && BLK_SIZE(seg) >= need_paras) {
            best_seg = seg;
        }
    }

    if (best_seg == 0) {
        return NULL;
    }

    cur_size  = BLK_SIZE(best_seg);
    alloc_seg = best_seg;
    prev_seg  = BLK_PREV_FREE(best_seg);
    if (cur_size > need_paras) {
        BLK_SIZE(best_seg) = cur_size - need_paras;
        alloc_seg = best_seg + (cur_size - need_paras);
        prev_seg  = best_seg;
    }

    BLK_SIZE(alloc_seg)      = need_paras;
    BLK_PREV_USED(alloc_seg) = prev_seg;
    ovr32_fixup_next_prev(alloc_seg);

    if (alloc_seg < g_lru_min_seg) {
        g_lru_min_seg = alloc_seg;
    }
    return MK_FP(alloc_seg, 4);
}

/* 0x05aa: Debug dump of all free blocks in the custom heap */
void far ovr32_dump_free(void)
{
    word seg = 0;

    while ((seg = ovr32_next_block(seg)) != 0) {
        if (BLK_PREV_USED(seg) == 0) {
            printf("@%x S%x Z%x P%x  \r",
                   seg, BLK_SIZE(seg), 0, BLK_PREV_FREE(seg));
            ovr00_wait_key();
        }
    }
}

/* 0x0600: Free a custom-heap block and coalesce with adjacent free neighbors */
void far ovr32_free(void far *ptr)
{
    word seg, blk_size, prev_seg, new_prev;

    if (ovr32_check_ptr(ptr) != 0) {
        return;
    }

    ptr      = ovr00_norm_ptr(ptr);
    seg      = FP_SEG(ptr);
    blk_size = BLK_SIZE(seg);
    prev_seg = BLK_PREV_USED(seg);

    if (prev_seg == 0) {
        printf("%lx already free \r", (dword)ptr);
        ovr00_wait_key();
        return;
    }

    /* Coalesce with next block if free */
    if ((word)(seg + blk_size) < g_heap_end && BLK_PREV_USED(seg + blk_size) == 0) {
        blk_size += BLK_SIZE(seg + blk_size);
    }

    /* Coalesce with previous block if free */
    new_prev = prev_seg;
    if (prev_seg != seg && BLK_PREV_USED(prev_seg) == 0) {
        blk_size += BLK_SIZE(prev_seg);
        new_prev  = BLK_PREV_FREE(prev_seg);
        seg       = prev_seg;
    }

    BLK_PREV_FREE(seg) = new_prev;
    BLK_PREV_USED(seg) = 0;
    BLK_SIZE(seg)      = blk_size;
    ovr32_fixup_next_prev(seg);
}
