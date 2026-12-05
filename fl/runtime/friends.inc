/* Offsets in the private pack made by prepare_friends.py. The first page holds
 * the displaced weapon pointer until the engine releases that weapon. */
enum { FRIEND_BODY=128, FRIEND_WEAPON=2611968, FRIEND_ACTIONS=2882304,
       FRIEND_ATTACKS=2897536, FRIEND_SIZE=3027760 };
#include "kairi_combo_data.h"
#include "kairi_combo_timing.h"
#include "xion_combo_timing.h"
static u64 friends_pack,kairi_combo,kairi_opener_row;
static int kairi_unavailable,kairi_full_combo;
static int friends_unavailable, axel_unavailable;
static u64 axel_pack;
enum { AXEL_SIZE=15885360 };

enum { XION_TRACK, AXEL_TRACK, KAIRI_TRACK };
static int friends_load(KCtx *g, int track){
    int axel=track==AXEL_TRACK, kairi=track==KAIRI_TRACK;
    u64 *pack=kairi?&kairi_combo:axel?&axel_pack:&friends_pack;
    if(*pack) return 1;
    if(kairi?kairi_unavailable:axel?axel_unavailable:friends_unavailable) return 0;
    char path[4096];
    if(!kh_look_asset(kairi?KH_LOOK_KAIRI:axel?KH_LOOK_AXEL:KH_LOOK_XION,kairi?"combo.bin":"friends.bin",path,sizeof path)) return 0;
    FILE *file=fopen(path,"rb");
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
    u64 base=ga_alloc(size,128);
    u8 *data=hp(g,base);
    int ok=base && fread(data,1,size,file)==size && fgetc(file)==EOF && !ferror(file);
    fclose(file);
    u64 hash=14695981039346656037ull;
    if(ok) for(size_t i=0;i<size;i++) hash=(hash^data[i])*1099511628211ull;
    u64 expected=kairi?(size==KAIRI_COMBO_V1_SIZE?KAIRI_COMBO_V1_FNV:KAIRI_COMBO_FNV):
                 axel?0x242cf003454d08eull:0x9ea044a5be8ae84eull;
    int grip_pack=kairi && size==KAIRI_COMBO_SIZE && hash==KAIRI_COMBO_GRIP_FNV;
    if(!ok || (hash!=expected && !(axel && hash==0x8611c203b8fc0c0eull) && !grip_pack) || !(base>=GS_BASE && base-GS_BASE<=0x80000000u-size)){
        if(base) ga_free(base);
        return 0;
    }
    if(kairi){
        /* The packed opener activates after the blade has crossed the target. Retime its first weapon trigger before BAR relocation. */
        u64 weapon=base+rd32(g,base+8);
        u64 opener=weapon+rd32(g,weapon+16+604*16+8);
        u64 trigger=opener+rd32(g,opener+16+16+8);
        if(rd16(g,trigger+4)==18 && rd16(g,trigger+6)==27 && rd8(g,trigger+8)==10 && rd16(g,trigger+10)==126){
            wr16(g,trigger+4,KAIRI_OPENER_FIRST);
            wr16(g,trigger+6,KAIRI_OPENER_LAST);
        }
    }
    if(!kairi && !axel){
        /* A304 crosses the target before its original collision window. */
        u64 weapon=base+FRIEND_WEAPON;
        u64 finisher=weapon+rd32(g,weapon+24+620*16);
        u64 trigger=finisher+rd32(g,finisher+40);
        if(rd16(g,trigger+4)==29 && rd16(g,trigger+6)==39 && rd16(g,trigger+10)==129 &&
           rd16(g,trigger+14)==25 && rd16(g,trigger+16)==39){
            wr16(g,trigger+4,XION_FINISHER_FIRST);
            wr16(g,trigger+6,XION_FINISHER_LAST);
            wr16(g,trigger+14,XION_FINISHER_FIRST);
            wr16(g,trigger+16,XION_FINISHER_LAST);
        }
    }
    for(int i=0;i<(axel?5:2);i++){
        u64 bar=base+(kairi?rd32(g,base+4+4*i):axel?rd32(g,base+32+4*i):(i?FRIEND_WEAPON:FRIEND_BODY));
        kh_call(g,GS_BASE+0x3a64f0,bar,0,0,0);
        kh_call(g,GS_BASE+0x3a6840,bar,0,0,0);
    }
    if(axel){
        /* Boss Slice has throw-strength push. Keep the opener in follow-up range. */
        u64 rows=base+size-2713*48+588*48;
        wr16(g,rows+12,0);
        wr16(g,rows+48+12,0);
    }
    if(kairi) kairi_full_combo=size==KAIRI_COMBO_SIZE;
    *pack=base;
    return 1;
}

/* KH2 consults controller + 8 before the native BAR for each requested slot.
 * A reaction/scene overlay takes priority over all three Friends tracks. */
static u64 axel_bar(KCtx *g, int i){
    return axel_pack+rd32(g,axel_pack+32+4*i);
}
static int axel_owned(KCtx *g, u64 bar){
    if(axel_pack && bar) for(int i=0;i<5;i++) if(bar==axel_bar(g,i)) return 1;
    return 0;
}

void orig_f_40d7a0(KCtx *);
void f_40d7a0(KCtx *g){
    unsigned slot=(unsigned)A1(g);
    if(axel_owned(g,A0(g))){
        /* The imported link holds a static pose and the custom finisher lands too late. */
        if(slot>=608 && slot<=620 && !(slot%4)){
            KH_RAX(g)=0;
            KH_RET(g);
            return;
        }
        if(slot==736) A1(g)=732;
    }
    orig_f_40d7a0(g);
}

static void axel_frame(KCtx *g, u64 actor,int enabled){
    if((!enabled && !axel_pack) || !(GA_OK(actor) && GA_OK(actor+0xd70-1))) return;
    u64 entry=rd64(g,actor+0x918);
    int limit=0;
    if((GA_OK(entry) && GA_OK(entry+80-1))){
        const char *name=hp(g,entry+40);
        limit=!memcmp(name,"P_EX100_KH1F.mset",18) && rd16(g,entry+78)==66;
        enabled=enabled && (limit || !memcmp(name,"P_EX100.mset",13));
    }else enabled=0;
    u64 owners[3]={actor,rd64(g,actor+0xd60),rd64(g,actor+0xd68)};
    if(owners[1] && owners[1]==owners[2]) enabled=0;
    for(int i=1;i<3;i++){
        u64 w=owners[i];
        if(!(GA_OK(w) && GA_OK(w+0xc10-1)) || rd64(g,w+0xbf8)!=actor){
            if(w) enabled=0;
            owners[i]=0;
        }
    }
    enabled=enabled && owners[1] && (!limit || owners[2]);
    if(enabled && !friends_load(g,AXEL_TRACK)){
        if(!axel_unavailable) fprintf(stderr,"Friends: missing or invalid Axel friends.bin\n");
        axel_unavailable=1;
        enabled=0;
    }
    if(!axel_pack) return;
    for(int i=0;i<3;i++) if(owners[i]){
        u64 current=rd64(g,owners[i]+0x160);
        if(!rd64(g,owners[i]+0x158) || (current && !axel_owned(g,current))) enabled=0;
    }
    int tracks[3]={limit,owners[2]?3:2,4};
    for(int i=0;i<3;i++) if(owners[i]){
        u64 current=rd64(g,owners[i]+0x160);
        if(enabled) wr64(g,owners[i]+0x160,axel_bar(g,tracks[i]));
        else if(axel_owned(g,current)) wr64(g,owners[i]+0x160,0);
    }
}

static u64 kairi_bar(KCtx *g, int i){
    return kairi_combo+rd32(g,kairi_combo+4+4*i);
}
static int kairi_owned(KCtx *g, u64 bar){
    return kairi_combo && (bar==kairi_bar(g,0) || bar==kairi_bar(g,1));
}
static int friends_blade_playing(KCtx *g,u64 actor){
    if(!friends_pack || !GA_OK(actor) || !GA_OK(actor+0xd70-1) ||
       rd64(g,actor+0x170)-(friends_pack+FRIEND_BODY)>=FRIEND_WEAPON-FRIEND_BODY) return 0;
    u64 blade=rd64(g,actor+0xd60);
    return GA_OK(blade) && GA_OK(blade+0xc10-1) && rd64(g,blade+0xbf8)==actor &&
        rd32(g,blade+0x184)==rd32(g,actor+0x184) &&
        rd64(g,blade+0x170)-(friends_pack+FRIEND_WEAPON)<FRIEND_ACTIONS-FRIEND_WEAPON;
}
static int xion_combo_bound(KCtx *g,u64 actor){
    if(!friends_pack || !GA_OK(actor) || !GA_OK(actor+0xd70-1)) return 0;
    if(rd64(g,actor+0x158)!=friends_pack+FRIEND_BODY || rd64(g,actor+0x160)) return 0;
    u64 weapon=rd64(g,actor+0xd60);
    return GA_OK(weapon) && GA_OK(weapon+0xc10-1) && rd64(g,weapon+0xbf8)==actor &&
        rd64(g,weapon+0x158)==friends_pack+FRIEND_WEAPON && !rd64(g,weapon+0x160);
}
static void kairi_frame(KCtx *g, u64 actor,int enabled){
    if((!enabled && !kairi_combo) || !(GA_OK(actor) && GA_OK(actor+0xd70-1))) return;
    u64 w=rd64(g,actor+0xd60);
    if(!(GA_OK(w) && GA_OK(w+0xc10-1)) || rd64(g,w+0xbf8)!=actor) w=0;
    u64 body=rd64(g,actor+0x160),blade=w?rd64(g,w+0x160):0;
    enabled=enabled && friends_pack && w && !rd64(g,actor+0xd68)
        && rd64(g,actor+0x158)==friends_pack+FRIEND_BODY && rd64(g,w+0x158)==friends_pack+FRIEND_WEAPON
        && (!body || kairi_owned(g,body)) && (!blade || kairi_owned(g,blade));
    if(enabled && !friends_load(g,KAIRI_TRACK)){
        kairi_unavailable=1;
        enabled=0;
    }
    if(enabled){
        if(!body && getenv("KHNMC_TEST_LOOK_DIGEST"))
            fprintf(stderr,"kh: Kairi KH3 combo body=%llx weapon=%llx\n",
                    (unsigned long long)kairi_bar(g,0),(unsigned long long)kairi_bar(g,1));
        wr64(g,actor+0x160,kairi_bar(g,0));
        wr64(g,w+0x160,kairi_bar(g,1));
    }else{
        if(kairi_owned(g,body)) wr64(g,actor+0x160,0);
        if(w && kairi_owned(g,blade)) wr64(g,w+0x160,0);
    }
}

static void friends_release(KCtx *g, u64 controller){
    if(controller && kairi_owned(g,rd64(g,controller+8))) wr64(g,controller+8,0);
    if(axel_pack && controller && axel_owned(g,rd64(g,controller+8))) wr64(g,controller+8,0);
    if(friends_pack && rd64(g,friends_pack)==controller){
        if(rd64(g,controller)==friends_pack+FRIEND_WEAPON)
            wr64(g,controller,rd64(g,friends_pack+8));
        wr64(g,friends_pack,0);
    }
}

/* Change the source for the next motion request. Running clips retain both
 * their allocation and their cursor until the game ends that motion. */
static int friends_bind(KCtx *g, u64 actor,int retail,int commit){
    if(!retail && !friends_pack) return 1;
    if(!GA_OK(actor) || !GA_OK(actor+0xd70-1)) return 0;
    u64 entry=rd64(g,actor+0x918);
    if(!(GA_OK(entry) && GA_OK(entry+80-1)) || memcmp(hp(g,entry+40),"P_EX100.mset",13)) return 1;
    u64 native=rd64(g,actor+0x930),table=rd64(g,(GS_BASE+0x2ae57b8));
    if(!native || !table) return !retail;
    unsigned id=rd16(g,entry+78);
    if(id!=1 && id!=11 && id!=37 && id!=43) return 1;
    u64 set=table+rd32(g,table+8+4*id);
    u64 private_table=friends_pack+FRIEND_ACTIONS;
    u64 private_set=friends_pack?private_table+rd32(g,private_table+8+4*id):0;
    u64 current=rd64(g,actor+0x158),actions=rd64(g,actor+0xd50);
    if(!retail && current!=friends_pack+FRIEND_BODY) return 1;
    if(current!=native && (!friends_pack || current!=friends_pack+FRIEND_BODY)) return 0;
    if(actions!=set && (!friends_pack || actions!=private_set)) return 0;
    if(retail && !friends_load(g,XION_TRACK)){
        if(!friends_unavailable) fprintf(stderr,"Friends mode: cannot load verified friends.bin from the Xion pack; check the installation and restart\n");
        friends_unavailable=1;
        return 0;
    }
    if(retail && !private_set){
        private_table=friends_pack+FRIEND_ACTIONS;
        private_set=private_table+rd32(g,private_table+8+4*id);
    }
    u64 w=rd64(g,actor+0xd60);
    if(w && (!(GA_OK(w) && GA_OK(w+0xc10-1)) || rd64(g,w+0xbf8)!=actor)) return 0;
    if(retail && rd64(g,actor+0xd68)) return 0;
    if(retail && w && rd64(g,friends_pack) && rd64(g,friends_pack)!=w+0x158) return 0;
    if(!commit) return 1;
    if(retail && current==friends_pack+FRIEND_BODY && actions==private_set &&
       (!w || !rd64(g,w+0x158) || rd64(g,w+0x158)==friends_pack+FRIEND_WEAPON)) return 1;
    if(w && rd64(g,w+0x158)){
        u64 controller=w+0x158;
        if(retail && rd64(g,controller)!=friends_pack+FRIEND_WEAPON){
            if(rd64(g,friends_pack) && rd64(g,friends_pack)!=controller) return 0;
            wr64(g,friends_pack,controller);
            wr64(g,friends_pack+8,rd64(g,controller));
            wr64(g,controller,friends_pack+FRIEND_WEAPON);
        }
        if(!retail) friends_release(g, controller);
    }
    wr64(g,actor+0x158,retail?friends_pack+FRIEND_BODY:native);
    wr64(g,actor+0xd50,retail?private_set:set);
    if(getenv("KHNMC_TEST_LOOK_DIGEST") && current!=rd64(g,actor+0x158))
        fprintf(stderr,"kh: Friends actor=%llx retail=%d body=%llx weapon=%llx actions=%llx\n",
            (unsigned long long)actor,retail,(unsigned long long)rd64(g,actor+0x158),
            (unsigned long long)(w?rd64(g,w+0x158):0),(unsigned long long)rd64(g,actor+0xd50));
    return 1;
}

/* Both input tables have the same ordered (Id, SubId) keys. Pin the
 * originating attack's row so a projectile survives a later look switch. */
static u64 friends_attack(KCtx *g, u64 row,u64 source,u64 actor){
    if(!source || !(GA_OK(actor) && GA_OK(actor+0xd70-1))) return row;
    u64 right=rd64(g,actor+0xd60),left=rd64(g,actor+0xd68);
    if(source!=actor && source!=right && source!=left) return row;
    /* Keep Kairi's opener in follow-up range without changing the shared attack row. */
    if(kairi_combo && rd32(g,actor+0x184)==604 && GA_OK(source+0x167) &&
       kairi_owned(g,rd64(g,source+0x160)) &&
       GA_OK(row) && GA_OK(row+47) && rd16(g,row)==0 && rd16(g,row+2)==126){
        if(!kairi_opener_row){
            kairi_opener_row=ga_alloc(48,16);
            if(!kairi_opener_row) return row;
            memcpy(hp(g,kairi_opener_row),hp(g,row),48);
            wr16(g,kairi_opener_row+12,70);
        }
        return kairi_opener_row;
    }
    u64 rows=0;
    if(axel_pack){
        /* Controller + 0x18 is the motion currently playing. A fallback clip
         * or another actor must still get its own attack parameters. */
        u64 motion=rd64(g,source+0x170);
        if(motion-axel_pack<AXEL_SIZE-2713*48)
            rows=axel_pack+AXEL_SIZE-2713*48;
    }
    if(!rows && friends_pack && source!=left && rd64(g,actor+0x158)==friends_pack+FRIEND_BODY)
        rows=friends_pack+FRIEND_ATTACKS;
    if(!rows) return row;
    u64 table=rd64(g,GS_BASE+0x2ae57b0);
    if(!table || rd32(g,table+4)!=2713) return row;
    u64 offset=row-(table+8);
    if(offset<2713*48 && offset%48==0){
        unsigned id=rd16(g,row+2);
        if(rows!=friends_pack+FRIEND_ATTACKS && id!=427 && id!=429 && id!=430 && id!=431 &&
           id!=432 && id!=433 && id!=435) return row;
        u64 selected=rows+offset;
        /* Native lookup backs up one row when its bsearch lands on switch 2.
         * Two records for attack 0x213 have a different switch in retail. */
        return offset && rd8(g,selected+37)==2 ? selected-48 : selected;
    }
    return row;
}

/* 3eb230 walks variants up to the end of the global table. Private rows
 * need the same walk with their own upper bound. */
static u64 friends_variant(KCtx *g, u64 row,int hit){
    if(kairi_opener_row && row==kairi_opener_row) return row;
    u64 end=0;
    if(friends_pack && row-(friends_pack+FRIEND_ATTACKS)<2713*48) end=friends_pack+FRIEND_SIZE;
    if(axel_pack && row-(axel_pack+AXEL_SIZE-2713*48)<2713*48) end=axel_pack+AXEL_SIZE;
    if(!end) return 0;
    u64 best=row;
    for(u64 p=row+48;p<end;p+=48){
        if(rd16(g,p+2)!=rd16(g,row+2) || rd8(g,p+1)!=rd8(g,row+1) || rd8(g,p)>hit) break;
        if(!rd8(g,p+37) || rd8(g,p+37)==1+((hit-rd8(g,p))&1)) best=p;
    }
    return best;
}

void orig_f_3c7880(KCtx *);
void f_3c7880(KCtx *g){ friends_release(g,A0(g)); orig_f_3c7880(g); }
void orig_f_3eafc0(KCtx *);
static u64 arena_axel_air_link_row(KCtx *,u64,u64);
static u64 arena_xion_ground_link_row(KCtx *,u64,u64);
void f_3eafc0(KCtx *g){
    int from_attack=rd64(g,KH_RSP(g))==GS_BASE+0x3cf8c6;
    u64 source=KH_RSI(g); /* the constructor keeps its owner argument in RSI */
    orig_f_3eafc0(g);
    if(!from_attack) return;
    if(friends_pack || axel_pack || kairi_combo)
        KH_RAX(g)=friends_attack(g,KH_RAX(g),source,rd64(g,GS_BASE+0x2a11100));
    KH_RAX(g)=arena_axel_air_link_row(g,source,KH_RAX(g));
    KH_RAX(g)=arena_xion_ground_link_row(g,source,KH_RAX(g));
}
void orig_f_3eb230(KCtx *);
static u64 arena_roxas_aerial_row(KCtx *,u64,u64,u64);
void f_3eb230(KCtx *g){
    u64 form=form_variant(g,A0(g),(int)A1(g));
    if(form){ KH_RAX(g)=form; KH_RET(g); return; }
    u64 row=friends_variant(g,A0(g),(int)A1(g));
    if(row){ KH_RAX(g)=row; KH_RET(g); return; }
    /* On a contact, 3cf600 keeps the victim's hit tracker in RBX and the attack in RSI. */
    int contact=rd64(g,KH_RSP(g))==GS_BASE+0x3cf6b0;
    u64 tracker=KH_RBX(g),attack=KH_RSI(g);
    orig_f_3eb230(g);
    if(contact) KH_RAX(g)=arena_roxas_aerial_row(g,KH_RAX(g),attack,tracker);
}

static int friends_combat_enabled(KCtx *g){
    return friends_enabled || kh_friends_campaign(g) || kh_mp_arena_active();
}

static int friends_wants(KCtx *g,int look){
    return friends_combat_enabled(g) && (kh_look_is_xion(look) || look==KH_LOOK_KAIRI);
}
