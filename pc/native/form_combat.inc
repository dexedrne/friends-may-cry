static u64 form_attack_rows(int current){
    u64 summon=rd64(data_at(0x2ae55e8));
    if(!summon) return 0;
    u32 marker=rd32(summon);
    if(marker!=0x334d4650 && marker!=0x334d4750 && marker!=0x334d4850 && (current || marker!=0x334d4653)) return 0;
    u64 table=rd64(data_at(0x2ae57b0));
    return table && rd32(table+4)==2713?table+130512:0;
}
static void form_attack(u64 attack,u64 source,u64 actor){
    if(!actor || !source || !attack) return;
    u64 entry=rd64(actor+0x918);
    if(!entry || rd32(entry)-0xa10u>=14) return;
    if(source!=actor && source!=rd64(actor+0xd60) && source!=rd64(actor+0xd68)) return;
    u64 rows=form_attack_rows(1);
    if(!rows) return;
    u64 offset=rd64(attack+0x30)-(rows-130512+8);
    if(offset>=2713*48 || offset%48) return;
    u64 selected=rows+offset;
    wr64(attack+0x30,offset && rd8(selected+37)==2?selected-48:selected);
}
static u64 form_variant(u64 row,int hit){
    u64 rows=form_attack_rows(0);
    if(!rows || row-rows>=2713*48 || (row-rows)%48) return 0;
    u64 best=row;
    for(u64 p=row+48;p<rows+2713*48;p+=48){
        if(rd16(p+2)!=rd16(row+2) || rd8(p+1)!=rd8(row+1) || rd8(p)>hit) break;
        if(!rd8(p+37) || rd8(p+37)==1+((hit-rd8(p))&1)) best=p;
    }
    return best;
}

static Fn4 form_hand_original;
static u64 form_hand(u64 row,u64 hand,u64 c,u64 d){
    u64 weapon=form_hand_original(row,hand,c,d);
    if(weapon || hand!=1 || rd32(row)-0xa10u>=14) return weapon;
    unsigned form=rd8(row+0x57);
    return form==1 || form==4 || form==5?form_hand_original(row,0,c,d):0;
}
