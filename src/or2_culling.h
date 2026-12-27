#pragma once
#include <stdint.h>
#include <stdio.h>
typedef struct { uint32_t anchor, span, hops; } Or2Siblings;
static inline int or2_cull_depth_ok(uint32_t depth) {
    return depth < (0x085a62c0u - 0x085a6280u) / sizeof(uint32_t);
}
// Brent cycle detection without a heap allocation or a limit on valid list length.
static inline int or2_cull_next(Or2Siblings *path,uint32_t next) {
    if (next == path->anchor) return 0;
    if (++path->hops == path->span) {
        path->anchor = next;
        path->span *= 2;
        path->hops = 0;
    }
    return 1;
}
static inline void or2_cull_warning(const char *reason,uint32_t index) {
    static int reported;
    if (!reported) {
        reported=1;
        fprintf(stderr,"[or2-cull] skipped invalid model link (%s, %u)\n",reason,index);
    }
}
