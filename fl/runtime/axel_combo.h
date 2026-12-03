#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Axel's companion bank and Friends overlay share these chakram contacts. */
static inline int arena_chakram_phase(int attack,float phase,int recovery){
    static const struct { int first,last; } contacts[]={{14,50},{2,32},{44,92},{0,36},{3,41},{43,63}};
    int first=contacts[attack].first,last=contacts[attack].last;
    if(!recovery && attack==0 && phase>=27 && phase<32) return 1;
    return recovery ? phase>last && phase<=last+12 : phase>=0 && phase>=first-5 && phase<first;
}

static inline unsigned char *axel_bar_member(unsigned char *bar,size_t size,int index,
                                             unsigned kind,size_t *member_size){
    if(size<16 || memcmp(bar,"BAR\1",4)) return NULL;
    uint32_t count;
    memcpy(&count,bar+4,4);
    if(count>(size-16)/16 || (index>=0 && (unsigned)index>=count)) return NULL;
    unsigned first=index<0?0:(unsigned)index,limit=index<0?count:first+1;
    for(unsigned i=first;i<limit;i++){
        unsigned char *entry=bar+16+16*i;
        if(entry[0]!=kind || entry[1]) continue;
        uint32_t offset,length;
        memcpy(&offset,entry+8,4);
        memcpy(&length,entry+12,4);
        if(offset<16+16*count || offset>size || length>size-offset) return NULL;
        *member_size=length;
        return bar+offset;
    }
    return NULL;
}

static inline int arena_axel_finisher_air_hold(unsigned char *bank,size_t size){
    size_t clip_size,event_size;
    unsigned char *clip=axel_bar_member(bank,size,206,17,&clip_size);
    if(!clip) return 0;
    unsigned char *event=axel_bar_member(clip,clip_size,-1,16,&event_size);
    if(!event || event_size<4) return 0;
    uint16_t ranges_end;
    memcpy(&ranges_end,event+2,2);
    if(ranges_end<4 || ranges_end>event_size) return 0;
    size_t pos=4;
    for(unsigned i=0;i<event[0] && pos+6<=ranges_end;i++){
        unsigned char *range=event+pos;
        unsigned len=6+2*range[5];
        if(len>ranges_end-pos) return 0;
        if(range[4]==3 && !range[0] && !range[1] && range[2]==53 && !range[3]){
            /* The inherited air hold ends before the disc's authored contact window. */
            range[2]=63;
            return 1;
        }
        pos+=len;
    }
    return 0;
}
