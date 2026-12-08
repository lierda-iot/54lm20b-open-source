#include "nine_point.h"
#include <assert.h>
#include <stdio.h>
static const struct nine_limits limits = {25,20,60};
static enum nine_event tap(struct nine_test *t, int x, int y, uint32_t start)
{
    assert(nine_feed(t, true, x, y, start) == NINE_NONE);
    assert(nine_feed(t, true, x, y, start + 30) == NINE_NONE);
    assert(nine_feed(t, true, x, y, start + 70) == NINE_NONE);
    return nine_feed(t, false, x, y, start + 80);
}
int main(void)
{
    struct nine_test t;
    nine_init(&t, limits);
    assert(nine_feed(&t, false, 90, 90, 0) == NINE_NONE && t.index == 0);
    assert(tap(&t, 180, 90, 0) == NINE_MISS && t.index == 0);
    assert(t.last.dx == 90 && t.last.dy == 0);
    assert(tap(&t, 115, 90, 100) == NINE_PASS && t.index == 1); /* radius boundary */
    assert(nine_feed(&t, false, 180,90,200) == NINE_NONE && t.index == 1);
    assert(tap(&t, 205,91,300) == NINE_MISS && t.index == 1); /* outside circle */
    assert(nine_feed(&t, true,180,90,400) == NINE_NONE);
    assert(nine_feed(&t, true,180,90,405) == NINE_NONE);
    assert(nine_feed(&t, false,180,90,420) == NINE_SHORT && t.index == 1);
    assert(nine_feed(&t, true,180,90,500) == NINE_NONE);
    assert(nine_feed(&t, false,180,90,600) == NINE_SHORT && t.index == 1);
    assert(nine_feed(&t, true,165,90,700) == NINE_NONE);
    assert(nine_feed(&t, true,180,90,740) == NINE_NONE);
    assert(nine_feed(&t, true,195,90,780) == NINE_NONE);
    assert(nine_feed(&t, false,195,90,800) == NINE_UNSTABLE && t.index == 1);
    assert(tap(&t, 360,90,900) == NINE_INVALID && t.index == 1);
    assert(tap(&t, -1,90,1000) == NINE_INVALID && t.index == 1);
    assert(nine_feed(&t, true,180,90,1100) == NINE_NONE);
    assert(nine_feed(&t, true,180,90,1140) == NINE_NONE);
    assert(nine_feed(&t, true,180,90,1180) == NINE_NONE);
    nine_cancel(&t); /* transport fault cannot become a passed release */
    assert(nine_feed(&t, false,180,90,1200) == NINE_NONE && t.index == 1);
    nine_init(&t, limits);
    assert(tap(&t,90,90,UINT32_MAX-40) == NINE_PASS && t.last.duration_ms == 80);
    for (unsigned i=1;i<NINE_POINT_COUNT;++i) {
        assert(tap(&t,nine_targets[i].x+2,nine_targets[i].y-3,200*i) == NINE_PASS);
        assert(t.index == i+1 && t.results[i].dx==2 && t.results[i].dy==-3);
    }
    assert(t.index == 9);
    assert(nine_feed(&t,true,90,90,10000) == NINE_NONE);
    assert(nine_feed(&t,false,90,90,10100) == NINE_NONE && t.index == 9);
    nine_init(&t, limits);
    for (unsigned i=0;i<5000;++i) assert(nine_feed(&t,true,90,90,i) == NINE_NONE);
    assert(t.samples == 1024 && t.index == 0);
    assert(nine_feed(&t,false,90,90,5000) == NINE_PASS && t.last.point.x==90);
    nine_init(&t, limits);
    for (unsigned i=0;i<NINE_POINT_COUNT;++i)
        assert(nine_feed(&t,true,nine_targets[i].x,nine_targets[i].y,100*i) == NINE_NONE);
    assert(t.index==0); /* a drag through nine targets is not nine separate taps */
    assert(nine_feed(&t,false,270,270,1000)==NINE_UNSTABLE && t.index==0);
    puts("PASS: target geometry, hold/release gating, jitter, invalid input, fault cancellation,");
    puts("      nine-point completion, retained results, long presses and clock wraparound");
}
