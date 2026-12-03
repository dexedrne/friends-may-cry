#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Returns -1 for a missing or malformed collision table. */
static inline int arena_normalize_riku_shapes(uint8_t *bar,size_t size){
    if(size<16 || memcmp(bar,"BAR\1",4)) return -1;
    uint32_t entries;
    memcpy(&entries,bar+4,4);
    if(entries>(size-16)/16) return -1;
    size_t table_end=16+16*(size_t)entries;
    for(uint32_t i=0;i<entries;i++){
        const uint8_t *entry=bar+16+16*(size_t)i;
        if(entry[0]!=23 || entry[1]) continue;
        uint32_t offset,length,count;
        memcpy(&offset,entry+8,4);
        memcpy(&length,entry+12,4);
        if(offset<table_end || offset>size || length>size-offset || length<64) return -1;
        uint8_t *collision=bar+offset;
        memcpy(&count,collision,4);
        if(count>(length-64)/20) return -1;
        int changed=0;
        for(uint32_t j=0;j<count;j++){
            uint8_t *row=collision+64+20*j;
            int hurtbox=!row[0] && row[4]==2 && row[5]==3;
            int melee=row[0]>=8 && row[0]<=14 && row[4]==6 && row[5]==3;
            if(!hurtbox && !melee) continue;
            /* Keep the stock body and Keyblade radii without moving the attacks' bones. */
            int limit=hurtbox?18:60;
            int16_t x,radius,height;
            memcpy(&x,row+8,2);
            memcpy(&radius,row+16,2);
            memcpy(&height,row+18,2);
            if(radius<=limit && height<=limit && (!hurtbox || (x>=-12 && x<=12))) continue;
            if(hurtbox) x=x>12?12:x< -12?-12:x;
            if(radius>limit) radius=limit;
            if(height>limit) height=limit;
            memcpy(row+8,&x,2);
            memcpy(row+16,&radius,2);
            memcpy(row+18,&height,2);
            ++changed;
        }
        return changed;
    }
    return -1;
}
