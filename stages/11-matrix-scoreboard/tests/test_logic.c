#include <assert.h>
#include <stdio.h>
#include "board.h"
#include "seg8.h"
static void hold(u8 m,unsigned n) { while(n--) score_sample(m); }
static void tap(u8 m) { hold(m,10);hold(0,10); }
static unsigned side(unsigned i) {
    unsigned n=0;
    for(unsigned j=i;j<i+4;++j){ assert(points[j]<=9); n=n*10+points[j]; }
    return n;
}
static void expect(unsigned a,unsigned b) {assert(side(0)==a && side(4)==b);}
int main(void) {
    score_reset();hold(1,100);expect(0,0);hold(0,10);
    tap(4);expect(0,0);
    for(unsigned i=0;i<100;++i) {hold(1,9);hold(0,1);}
    expect(0,0); hold(1,900);hold(0,9);hold(1,10);expect(1,0);
    hold(0,10);tap(2);tap(8);tap(8);expect(0,0);
    tap(4);expect(1,1);tap(4);expect(1,0);tap(4);expect(0,0);
    puts("PASS debounce, boot hold, undo empty, clear twice and undo");
    for(unsigned i=1;i<=9999;i++){
        tap(1);expect(i,i-1);tap(2);expect(i,i);
    }
    tap(1);tap(2);expect(9999,9999);tap(4);expect(9999,9998);
    tap(8);expect(0,0);tap(4);expect(9999,9998);tap(4);expect(9998,9998);
    puts("PASS 0..9999 both sides, overflow ignored, undo restores packed digits");
    score_reset();hold(0,10);
    for(unsigned i=0;i<19;i++)tap(1);
    for(unsigned i=1;i<=8;i++){tap(4);expect(19-i,0);}
    tap(4);expect(11,0);tap(2);tap(4);expect(11,0);tap(4);expect(11,0);
    score_reset();hold(0,10);tap(4);expect(0,0);
    puts("PASS eight-deep history, wrap, push after undo and reset");
    return 0;
}
