/* Offsets in the private pack made by prepare_friends.py. The first page holds
 * the displaced weapon pointer until the engine releases that weapon. */
enum { FRIEND_BODY=128, FRIEND_WEAPON=2611968, FRIEND_ACTIONS=2882304,
       FRIEND_ATTACKS=2897536, FRIEND_SIZE=3027760 };
#include "kairi_combo_data.h"
#include "../../fl/runtime/kairi_combo_timing.h"
#include "../../fl/runtime/xion_combo_timing.h"
static u64 friends_pack,kairi_combo;
static _Atomic u64 kairi_opener_row;
static int kairi_unavailable,kairi_full_combo;
static int friends_unavailable, axel_unavailable;
static u64 axel_pack;
enum { AXEL_SIZE=15885360 };

enum { XION_TRACK, AXEL_TRACK, KAIRI_TRACK };
static int friends_load(int track){
    int axel=track==AXEL_TRACK, kairi=track==KAIRI_TRACK;
    u64 *pack=kairi?&kairi_combo:axel?&axel_pack:&friends_pack;
    if(*pack) return 1;
    if(kairi?kairi_unavailable:axel?axel_unavailable:friends_unavailable) return 0;
    FILE *file=open_asset(kairi?KAIRI:axel?AXEL:1,kairi?"combo.bin":"friends.bin");
    size_t size=kairi?KAIRI_COMBO_SIZE:axel?AXEL_SIZE:FRIEND_SIZE;
    if(!file) return 0;
    if(kairi){
        long length=fseek(file,0,SEEK_END)?-1:ftell(file);
        if((length!=KAIRI_COMBO_SIZE && length!=KAIRI_COMBO_V1_SIZE) || fseek(file,0,SEEK_SET)){
            fclose(file);
            return 0;
        }
        size=(size_t)length;
    }
    void *mem=malloc(size+127);
    u64 base=((uintptr_t)mem+127)&~(uintptr_t)127;
    u8 *data=(void *)(base);
    int ok=base && fread(data,1,size,file)==size && fgetc(file)==EOF && !ferror(file);
    fclose(file);
    u64 hash=14695981039346656037ull;
    if(ok) for(size_t i=0;i<size;i++) hash=(hash^data[i])*1099511628211ull;
    int known_pack=kairi?(size==KAIRI_COMBO_V1_SIZE?hash==KAIRI_COMBO_V1_FNV:
                           hash==KAIRI_COMBO_FNV || hash==KAIRI_COMBO_GRIP_FNV):
        axel?(hash==0x242cf003454d08eull || hash==0xe40bc3fdb6404219ull || hash==0x262b7148c3fcd73bull):hash==0x9ea044a5be8ae84eull;
    if(!ok || !known_pack || !(call4(0x4ad270,call4(0x4ad240,base,0,0,0),0,0,0)==base &&
       call4(0x4ad270,call4(0x4ad240,base+size-1,0,0,0),0,0,0)==base+size-1)){
        free(mem);
        return 0;
    }
    if(kairi){
        /* The packed opener activates after the blade has crossed the target. Retime its first weapon trigger before BAR relocation. */
        u64 weapon=base+rd32(base+8);
        u64 opener=weapon+rd32(weapon+16+604*16+8);
        u64 trigger=opener+rd32(opener+16+16+8);
        if(rd16(trigger+4)==18 && rd16(trigger+6)==27 && rd8(trigger+8)==10 && rd16(trigger+10)==126){
            wr16(trigger+4,KAIRI_OPENER_FIRST);
            wr16(trigger+6,KAIRI_OPENER_LAST);
        }
    }
    if(!kairi && !axel){
        /* A304 crosses the target before its original collision window. */
        u64 weapon=base+FRIEND_WEAPON;
        u64 finisher=weapon+rd32(weapon+24+620*16);
        u64 trigger=finisher+rd32(finisher+40);
        if(rd16(trigger+4)==29 && rd16(trigger+6)==39 && rd16(trigger+10)==129 &&
           rd16(trigger+14)==25 && rd16(trigger+16)==39){
            wr16(trigger+4,XION_FINISHER_FIRST);
            wr16(trigger+6,XION_FINISHER_LAST);
            wr16(trigger+14,XION_FINISHER_FIRST);
            wr16(trigger+16,XION_FINISHER_LAST);
        }
    }
    for(int i=0;i<(axel?5:2);i++){
        u64 bar=base+(kairi?rd32(base+4+4*i):axel?rd32(base+32+4*i):(i?FRIEND_WEAPON:FRIEND_BODY));
        call4(0x3a64f0,bar,0,0,0);
        call4(0x3a6840,bar,0,0,0);
    }
    if(axel){
        /* Boss Slice has throw-strength push. Keep the opener in follow-up range. */
        u64 rows=base+size-2713*48+588*48;
        wr16(rows+12,0);
        wr16(rows+48+12,0);
    }
    if(kairi) kairi_full_combo=size==KAIRI_COMBO_SIZE;
    *pack=base;
    return 1;
}

/* KH2 consults controller + 8 before the native BAR for each requested slot.
 * A reaction/scene overlay takes priority over all three Friends tracks. */
static u64 axel_bar(int i){
    return axel_pack+rd32(axel_pack+32+4*i);
}
int look_axel_motion_owned(u64 bar){
    if(axel_pack && bar) for(int i=0;i<5;i++) if(bar==axel_bar(i)) return 1;
    return 0;
}
static Fn4 motion_lookup_original;
static u64 friends_motion(u64 bank,u64 slot,u64 c,u64 d){
    if(look_axel_motion_owned(bank)){
        /* The imported link holds a static pose and the custom finisher lands too late. */
        if(slot>=608 && slot<=620 && !(slot%4)) return 0;
        if(slot==736) slot=732;
    }
    return motion_lookup_original(bank,slot,c,d);
}
static void axel_frame(u64 actor,int enabled){
    if((!enabled && !axel_pack) || !readable(actor,0xd70)) return;
    u64 entry=rd64(actor+0x918);
    int limit=0;
    if(readable(entry,80)){
        const char *name=(void *)(entry+40);
        limit=!memcmp(name,"P_EX100_KH1F.mset",18) && rd16(entry+78)==66;
        enabled=enabled && (limit || !memcmp(name,"P_EX100.mset",13));
    }else enabled=0;
    u64 owners[3]={actor,rd64(actor+0xd60),rd64(actor+0xd68)};
    if(owners[1] && owners[1]==owners[2]) enabled=0;
    for(int i=1;i<3;i++){
        u64 w=owners[i];
        if(!readable(w,0xc10) || rd64(w+0xbf8)!=actor){
            if(w) enabled=0;
            owners[i]=0;
        }
    }
    enabled=enabled && owners[1] && (!limit || owners[2]);
    if(enabled && !friends_load(AXEL_TRACK)){
        if(!axel_unavailable) fprintf(stderr,"Friends: missing or invalid Axel friends.bin\n");
        axel_unavailable=1;
        enabled=0;
    }
    if(!axel_pack) return;
    for(int i=0;i<3;i++) if(owners[i]){
        u64 current=rd64(owners[i]+0x160);
        if(!rd64(owners[i]+0x158) || (current && !look_axel_motion_owned(current))) enabled=0;
    }
    int tracks[3]={limit,owners[2]?3:2,4};
    for(int i=0;i<3;i++) if(owners[i]){
        u64 current=rd64(owners[i]+0x160);
        if(enabled) wr64(owners[i]+0x160,axel_bar(tracks[i]));
        else if(look_axel_motion_owned(current)) wr64(owners[i]+0x160,0);
    }
}

static u64 kairi_bar(int i){
    return kairi_combo+rd32(kairi_combo+4+4*i);
}
static int kairi_owned(u64 bar){
    return kairi_combo && (bar==kairi_bar(0) || bar==kairi_bar(1));
}
int look_kairi_full_combo_owned(u64 bank){
    return kairi_full_combo && kairi_combo && bank==kairi_bar(0);
}
int look_friends_blade_playing(u64 actor){
    if(!friends_pack || !readable(actor,0xd70) ||
       rd64(actor+0x170)-(friends_pack+FRIEND_BODY)>=FRIEND_WEAPON-FRIEND_BODY) return 0;
    u64 blade=rd64(actor+0xd60);
    return readable(blade,0xc10) && rd64(blade+0xbf8)==actor &&
        rd32(blade+0x184)==rd32(actor+0x184) &&
        rd64(blade+0x170)-(friends_pack+FRIEND_WEAPON)<FRIEND_ACTIONS-FRIEND_WEAPON;
}
int look_xion_combo_bound(u64 actor){
    if(!friends_pack || !readable(actor,0xd70)) return 0;
    if(rd64(actor+0x158)!=friends_pack+FRIEND_BODY || rd64(actor+0x160)) return 0;
    u64 weapon=rd64(actor+0xd60);
    return readable(weapon,0xc10) && rd64(weapon+0xbf8)==actor &&
        rd64(weapon+0x158)==friends_pack+FRIEND_WEAPON && !rd64(weapon+0x160);
}
static void kairi_frame(u64 actor,int enabled){
    if((!enabled && !kairi_combo) || !(readable(actor,0xd70))) return;
    u64 w=rd64(actor+0xd60);
    if(!(readable(w,0xc10)) || rd64(w+0xbf8)!=actor) w=0;
    u64 body=rd64(actor+0x160),blade=w?rd64(w+0x160):0;
    enabled=enabled && friends_pack && w && !rd64(actor+0xd68)
        && rd64(actor+0x158)==friends_pack+FRIEND_BODY && rd64(w+0x158)==friends_pack+FRIEND_WEAPON
        && (!body || kairi_owned(body)) && (!blade || kairi_owned(blade));
    if(enabled && !friends_load(KAIRI_TRACK)){
        kairi_unavailable=1;
        enabled=0;
    }
    if(enabled){
        if(!body && getenv("KHNMC_TEST_LOOK_DIGEST"))
            fprintf(stderr,"kh: Kairi KH3 combo body=%llx weapon=%llx\n",
                    (unsigned long long)kairi_bar(0),(unsigned long long)kairi_bar(1));
        wr64(actor+0x160,kairi_bar(0));
        wr64(w+0x160,kairi_bar(1));
    }else{
        if(kairi_owned(body)) wr64(actor+0x160,0);
        if(w && kairi_owned(blade)) wr64(w+0x160,0);
    }
}

static void friends_release(u64 controller){
    if(controller && kairi_owned(rd64(controller+8))) wr64(controller+8,0);
    if(axel_pack && controller && look_axel_motion_owned(rd64(controller+8))) wr64(controller+8,0);
    if(friends_pack && rd64(friends_pack)==controller){
        if(rd64(controller)==friends_pack+FRIEND_WEAPON)
            wr64(controller,rd64(friends_pack+8));
        wr64(friends_pack,0);
    }
}

/* Change the source for the next motion request. Running clips retain both
 * their allocation and their cursor until the game ends that motion. */
static int friends_bind(u64 actor,int retail,int commit){
    if(!retail && !friends_pack) return 1;
    if(!readable(actor,0xd70)) return 0;
    u64 entry=rd64(actor+0x918);
    if(!readable(entry,80) || memcmp((void *)(entry+40),"P_EX100.mset",13)) return 1;
    u64 native=rd64(actor+0x930),table=rd64(data_at(0x2ae57b8));
    if(!native || !table) return !retail;
    unsigned id=rd16(entry+78);
    if(id!=1 && id!=11 && id!=37 && id!=43) return 1;
    u64 set=table+rd32(table+8+4*id);
    u64 private_table=friends_pack+FRIEND_ACTIONS;
    u64 private_set=friends_pack?private_table+rd32(private_table+8+4*id):0;
    u64 current=rd64(actor+0x158),actions=rd64(actor+0xd50);
    if(!retail && current!=friends_pack+FRIEND_BODY) return 1;
    if(current!=native && (!friends_pack || current!=friends_pack+FRIEND_BODY)) return 0;
    if(actions!=set && (!friends_pack || actions!=private_set)) return 0;
    if(retail && !friends_load(XION_TRACK)){
        if(!friends_unavailable) fprintf(stderr,"Friends mode: cannot load verified friends.bin from the Xion pack; check the installation and restart\n");
        friends_unavailable=1;
        return 0;
    }
    if(retail && !private_set){
        private_table=friends_pack+FRIEND_ACTIONS;
        private_set=private_table+rd32(private_table+8+4*id);
    }
    u64 w=rd64(actor+0xd60);
    if(w && (!readable(w,0xc10) || rd64(w+0xbf8)!=actor)) return 0;
    if(retail && rd64(actor+0xd68)) return 0;
    if(retail && w && rd64(friends_pack) && rd64(friends_pack)!=w+0x158) return 0;
    if(!commit) return 1;
    if(retail && current==friends_pack+FRIEND_BODY && actions==private_set &&
       (!w || !rd64(w+0x158) || rd64(w+0x158)==friends_pack+FRIEND_WEAPON)) return 1;
    if(w && rd64(w+0x158)){
        u64 controller=w+0x158;
        if(retail && rd64(controller)!=friends_pack+FRIEND_WEAPON){
            if(rd64(friends_pack) && rd64(friends_pack)!=controller) return 0;
            wr64(friends_pack,controller);
            wr64(friends_pack+8,rd64(controller));
            wr64(controller,friends_pack+FRIEND_WEAPON);
        }
        if(!retail) friends_release(controller);
    }
    wr64(actor+0x158,retail?friends_pack+FRIEND_BODY:native);
    wr64(actor+0xd50,retail?private_set:set);

    return 1;
}

/* Both input tables have the same ordered (Id, SubId) keys. Pin the
 * originating attack's row so a projectile survives a later look switch. */
static u64 friends_attack(u64 row,u64 source,u64 actor){
    if(!source || !(readable(actor,0xd70))) return row;
    u64 right=rd64(actor+0xd60),left=rd64(actor+0xd68);
    if(source!=actor && source!=right && source!=left) return row;
    /* Keep Kairi's opener in follow-up range without changing the shared attack row. */
    if(kairi_combo && rd32(actor+0x184)==604 && readable(source,0x168) &&
       kairi_owned(rd64(source+0x160)) && readable(row,48) &&
       rd16(row)==0 && rd16(row+2)==126){
        u64 opener=atomic_load(&kairi_opener_row);
        if(opener) return opener;
        u8 *copy=malloc(48);
        if(!copy) return row;
        memcpy(copy,(void *)row,48);
        wr16((u64)copy+12,70);
        if(atomic_compare_exchange_strong(&kairi_opener_row,&opener,(u64)copy)) return (u64)copy;
        free(copy);
        return opener;
    }
    u64 rows=0;
    if(axel_pack){
        /* Controller + 0x18 is the motion currently playing. A fallback clip
         * or another actor must still get its own attack parameters. */
        u64 motion=rd64(source+0x170);
        if(motion-axel_pack<AXEL_SIZE-2713*48)
            rows=axel_pack+AXEL_SIZE-2713*48;
    }
    if(!rows && friends_pack && source!=left && rd64(actor+0x158)==friends_pack+FRIEND_BODY)
        rows=friends_pack+FRIEND_ATTACKS;
    if(!rows) return row;
    u64 table=rd64(data_at(0x2ae57b0));
    if(!table || rd32(table+4)!=2713) return row;
    u64 offset=row-(table+8);
    if(offset<2713*48 && offset%48==0){
        unsigned id=rd16(row+2);
        if(rows!=friends_pack+FRIEND_ATTACKS && id!=427 && id!=429 && id!=430 && id!=431 &&
           id!=432 && id!=433 && id!=435) return row;
        u64 selected=rows+offset;
        /* Native lookup backs up one row when its bsearch lands on switch 2.
         * Two records for attack 0x213 have a different switch in retail. */
        return offset && rd8(selected+37)==2 ? selected-48 : selected;
    }
    return row;
}

/* 3eb230 walks variants up to the end of the global table. Private rows
 * need the same walk with their own upper bound. */
static u64 friends_variant(u64 row,int hit){
    if(row && row==atomic_load(&kairi_opener_row)) return row;
    u64 end=0;
    if(friends_pack && row-(friends_pack+FRIEND_ATTACKS)<2713*48) end=friends_pack+FRIEND_SIZE;
    if(axel_pack && row-(axel_pack+AXEL_SIZE-2713*48)<2713*48) end=axel_pack+AXEL_SIZE;
    if(!end) return 0;
    u64 best=row;
    for(u64 p=row+48;p<end;p+=48){
        if(rd16(p+2)!=rd16(row+2) || rd8(p+1)!=rd8(row+1) || rd8(p)>hit) break;
        if(!rd8(p+37) || rd8(p+37)==1+((hit-rd8(p))&1)) best=p;
    }
    return best;
}

/* 3cf830 takes seven arguments: attack, source, owner, attack id, lookup argument, serial and lock group.
 * The group is the third stack slot (read at 3cfa36 when the row's +0x2c byte is 0). Callers pass -1 for a
 * fresh group, or an existing one: the attack manager (3d25d0 -> 40f1c0) and the clone (4372e0) share it.
 * Forward all seven, or the original reads a slot of this wrapper's frame as the group. */
typedef u64 (*FriendsCtor)(u64,u64,u64,u64,u64,u64,u64);
static FriendsCtor friends_ctor_original;
static _Thread_local u64 attack_source;
static Fn4 friends_lookup_original;
static u64 friends_lookup(u64 a,u64 b,u64 c,u64 d){
    u64 row=friends_lookup_original(a,b,c,d);
    if(!attack_source || (uintptr_t)__builtin_return_address(0)!=data_at(0x3cf8c6)) return row;
    if(friends_pack || axel_pack || kairi_combo)
        row=friends_attack(row,attack_source,player());
    row=mp_pc_axel_air_link_row(attack_source,row);
    return mp_pc_roxas_aerial_row(attack_source,row);
}
static Fn4 friends_release_original,friends_variant_original;
static u64 friends_end(u64 controller,u64 b,u64 c,u64 d){
    friends_release(controller);
    return friends_release_original(controller,b,c,d);
}
static u64 friends_ctor(u64 attack,u64 source,u64 c,u64 d,u64 e,u64 f,u64 group){
    u64 previous=attack_source;
    attack_source=source;
    u64 result=friends_ctor_original(attack,source,c,d,e,f,group);
    attack_source=previous;
    return result;
}
static u64 friends_hit(u64 row,u64 hit,u64 c,u64 d){
    /* The Arena Roxas aerial copies are single rows, picked again at each contact. */
    u64 roxas=mp_pc_roxas_aerial_contact(row);
    if(roxas) return roxas;
    u64 form=form_variant(row,(int)hit);
    if(form) return form;
    u64 private_row=friends_variant(row,(int)hit);
    return private_row?private_row:friends_variant_original(row,hit,c,d);
}
