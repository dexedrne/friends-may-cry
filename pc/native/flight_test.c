#include "flight.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
    float v[4]={1,2,3,42};
    struct flight_pad p={.buttons=0x40,.right_trigger=255};
    assert(flight_speed("off")==0 && flight_speed("slow")==8 && flight_speed(NULL)==16 && flight_speed("fast")==24);
    for (unsigned room=0; room<6; room++)
        assert(flight_move(10+256*room,8,p,0,1,0.5f,v)==22 && v[1]==-4);
    p.left_trigger=255;
    assert(flight_move(10,8,p,0,1,1,v)==20 && v[1]==0);
    p.right_trigger=0;
    assert(flight_move(10,8,p,0,1,1,v)==23 && v[1]==8);
    p.y=32767;
    assert(flight_move(10,8,p,1,0,1,v)==21 && v[0]>0 && v[2]==0);
    assert(hypotf(v[0],v[1])<=8.001f && v[3]==42);
    assert(!flight_move(11,8,p,0,1,1,v) && !flight_move(0x60a,8,p,0,1,1,v));
    assert(!flight_move(10,0,p,0,1,1,v) && !flight_move(10,8,p,0,1,NAN,v));
    p.buttons=0xc0;
    assert(!flight_move(10,8,p,0,1,1,v));
    p.buttons=0;
    assert(!flight_move(10,8,p,0,1,1,v));
    puts("Flight settings, room scope, directions, camera, speed cap and release passed.");
}
