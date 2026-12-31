#include "../src/gesture.h"
#include <stdio.h>
#include <stdlib.h>
static int bad, count;
static int looks, fires, drops;
static tap_state g;
static void t(int type, int id, int x, int y, long now) { int r = tap_touch(&g, type, id, x, y, now); looks += r == TAP_LOOK; fires += r == TAP_FIRE; drops += r == TAP_DROP; }
static void begin(void) { tap_begin(&g, 60); looks = fires = drops = 0; }
static void is(const char *what, int l, int f, int d) { count++; if (looks != l || fires != f || drops != d) { bad++; printf("FAIL %s: look %d fire %d drop %d, not %d %d %d\n", what, looks, fires, drops, l, f, d); } }
static void three(long at) { t(100,0,200,600,at); t(100,1,350,560,at+30); t(100,2,500,610,at+60); }
static void rec(unsigned char *r, int type, int id, int x, int y) { memset(r, 0, 16); r[0]=(unsigned char)type; r[1]=0x80; r[2]=(unsigned char)rand(); r[3]=(unsigned char)rand(); r[4]=(unsigned char)id; r[6]=x&255; r[7]=x>>8; r[8]=y&255; r[9]=y>>8; }
int main(void)
{
    static unsigned char was[HISTORY], now[HISTORY];
    int i, k, n;
    begin(); three(0); t(102,1,350,560,150); t(102,0,205,602,160); t(102,2,500,610,170); is("a tap", 1,1,0);
    three(1000); t(102,0,200,600,1100); t(102,1,350,560,1100); t(102,2,500,610,1100); is("a second one", 2,2,0);
    begin(); three(0); t(101,1,360,570,80); for (i=0;i<3;i++) t(102,i,g.x[i],g.y[i],200); is("a finger trembles", 1,1,0);
    begin(); three(0); t(101,1,350,700,80); for (i=0;i<3;i++) t(102,i,g.x[i],g.y[i],200); is("a swipe of three", 1,0,1);
    begin(); three(0); for (i=0;i<3;i++) t(102,i,g.x[i],g.y[i],2000); is("held", 1,0,1);
    begin(); three(0); t(100,3,600,600,90); for (i=0;i<4;i++) t(102,i,g.x[i],g.y[i],200); is("four fingers", 1,0,1);
    begin(); t(100,0,200,600,0); t(100,1,350,600,10); t(102,0,200,600,90); t(102,1,350,600,90); is("two fingers", 0,0,0);
    begin(); t(100,0,200,600,0); t(100,1,350,600,10); t(100,2,500,600,900); for (i=0;i<3;i++) t(102,i,g.x[i],g.y[i],950); is("the third comes late", 0,0,0);
    begin(); t(100,0,200,600,0); t(102,0,200,600,50); t(100,0,300,600,80); t(102,0,300,600,120); t(100,0,400,600,150); t(102,0,400,600,190); is("typing", 0,0,0);
    begin(); t(100,0,200,600,0); t(100,1,300,600,40); t(102,0,200,600,60); t(100,0,400,600,80); t(100,2,500,600,100); for (i=0;i<3;i++) t(102,i,g.x[i],g.y[i],150); is("typing with overlaps", 0,0,0);
    three(1000); for (i=0;i<3;i++) t(102,i,g.x[i],g.y[i],1100); is("a tap after a failure", 1,1,0);
    begin(); three(0); { int r = tap_lost(&g); drops += r == TAP_DROP; } t(102,0,200,600,100); three(500); for (i=0;i<3;i++) t(102,i,g.x[i],g.y[i],600); is("touches lost", 2,1,1);
    begin(); t(102,1,5,5,0); t(101,2,5,5,0); three(100); for (i=0;i<3;i++) t(102,i,g.x[i],g.y[i],200); is("begun with fingers down", 1,1,0);
    begin(); t(100,77,1,1,0); is("a finger of no number", 0,0,0);
    for (i=0;i<HISTORY;i+=16) rec(was+i, 101, 0, rand()%720, rand()%1280);
    for (n=0;n<40;n++) { memcpy(now, was+n*16, HISTORY-n*16); for (k=0;k<n;k++) rec(now+HISTORY-(n-k)*16, 101, 1, k, k); count++; if (history_new(was, now) != n) { bad++; printf("FAIL history %d\n", n); } }
    for (i=0;i<HISTORY;i+=16) rec(now+i, 100, 3, 1, 1);
    count++; if (history_new(was, now) != -1) { bad++; printf("FAIL history all new\n"); }
    begin(); { unsigned char r[16]; int q; for (i=0;i<6;i++) { rec(r, i<3?100:102, i%3, 250+110*(i%3), 700); q = history_touch(&g, r, i*20); looks+=q==TAP_LOOK; fires+=q==TAP_FIRE; } } is("a tap out of records", 1,1,0);
    begin(); srand(1); for (i=0;i<1000000;i++) t(100+rand()%3, rand()%18, rand()%720, rand()%1280, i*(rand()%3)); count++; if (looks < fires + drops || looks > fires + drops + 1) { bad++; printf("FAIL each look ends once: %d %d %d\n", looks, fires, drops); }
    printf("%d of %d passed\n", count - bad, count);
    return bad != 0;
}
