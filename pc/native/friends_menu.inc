enum { SWITCH_ROXAS=0x320, SWITCH_XION, SWITCH_AXEL, SWITCH_CYCLE, SWITCH_MENU, SWITCH_ITEM=83 };
static Fn4 native_decide, native_customize, native_command;

/* The native command lookup dereferences its bsearch result, including on a missing ID. */
static int switch_commands_installed(void) {
    u64 table=rd64(data_at(0x2a161e8));
    if (!table) return 0;
    u32 lo=0, hi=rd32(table+4);
    while (lo<hi) {
        u32 mid=lo+(hi-lo)/2;
        if (rd16(table+8+48ull*mid)<SWITCH_ROXAS) lo=mid+1;
        else hi=mid;
    }
    if (rd32(table+4)-lo<5) return 0;
    for (unsigned i=0;i<5;i++)
        if (rd16(table+8+48ull*(lo+i))!=SWITCH_ROXAS+i) return 0;
    return 1;
}
extern int rmc_party_sora;
static u64 sora_limit_command(unsigned id){
    static const unsigned ids[]={683,698,699,700,701,704,705,706};
    if(!rmc_party_sora || rd8(data_at(0x9acdd4))!=3) return 0;
    for(unsigned i=0;i<8;i++) if(id==ids[i]){
        u64 table=rd64(data_at(0x2a161e8));
        if(!table) return 0;
        u64 row=table+8+48ull*(rd32(table+4)+i);
        if(rd16(row)==id) return row;
    }
    return 0;
}
static u64 lookup_command(u64 id,u64 b,u64 c,u64 d) {
    u64 limit=sora_limit_command((unsigned)id);
    if(limit) return limit;
    if (id>=SWITCH_ROXAS && id<=SWITCH_MENU && !switch_commands_installed()) id=0x68;
    return native_command(id,b,c,d);
}
static int switch_target(unsigned id) {
    int current=look_current();
    int character=current==4?0:current==2?1:current;
    if (id==SWITCH_CYCLE && character==3 && look_available(5)) return 5;
    if (id==SWITCH_CYCLE)
        id=character==0?SWITCH_XION:character==1?SWITCH_AXEL:SWITCH_ROXAS;
    if (id==SWITCH_ROXAS) return character==0?current:0;
    if (id==SWITCH_XION) return character==1?current:look_available(1)?1:2;
    return 3;
}
static int switch_enabled(unsigned id) {
    int target=switch_target(id);
    return look_available(target) && !look_reason(-1) && target!=look_current();
}
static void build_switch_list(u64 self) {
    u64 list=self+0x428; /* Party kind 8. Kind 4 is also used for normal healing targets. */
    call4(0x3b11d0,list,0,0,0);
    int kairi=look_current()==3 && switch_target(SWITCH_CYCLE)==5;
    for (unsigned pick=SWITCH_ROXAS;pick<=SWITCH_AXEL;pick++) {
        unsigned id=kairi && pick==SWITCH_AXEL?SWITCH_CYCLE:pick;
        u64 row=call4(0x3b0f20,list,id,0,1);
        wr8(row+5,switch_enabled(id)?0:5);
    }
}
static int add_switch_shortcut(u64 list,unsigned id,unsigned slot,unsigned form) {
    if (id<SWITCH_ROXAS || id>SWITCH_CYCLE) return 0;
    /* Keep the bound switch visible and inert when Limit Form substitutes its attacks. */
    u64 row=call4(0x3b0f20,list,id,0,1);
    int enabled=form!=3 && campaign_friends() && switch_commands_installed() && switch_enabled(id);
    wr8(row+5,enabled?0:5);
    wr8(row+6,slot+1);
    return 1;
}
static u64 decide(u64 self,u64 b,u64 c,u64 d) {
    u64 stack=rd64(self+0x9a8), list=stack?rd64(stack):0;
    if (list==self+0x428 || list==self+0x2a8) {
        unsigned cursor=rd32(list+0x74);
        if (cursor<8 && cursor<rd32(list+0x10)) {
            unsigned id=rd16(list+0x16+12*cursor);
            if (id>=SWITCH_ROXAS && id<=SWITCH_CYCLE) {
                if (!campaign_friends() || !switch_commands_installed()) return 0;
                int target=switch_target(id);
                if (target==look_current()) return 0;
                const char *reason=look_request(target,-1);
                if (!reason) return 1;
                static u8 text[96];
                menu_encode(text,reason);
                call4(0x17b710,(u64)text,0,0,0);
                return 0;
            }
        }
    }
    return native_decide(self,b,c,d);
}
static void append_switch_items(u64 menu) {
    unsigned count=rd32(menu);
    /* 0x34be10 formats each choice into 0x50 bytes between menu+0x784 and +0x1184. */
    if (count>29 || !campaign_friends() || !switch_commands_installed()) return;
    for (unsigned i=0;i<3;i++) {
        u64 item=call4(0x3e39a0,SWITCH_ITEM+i,0,0,0);
        if (!item || rd16(item+16)!=SWITCH_XION+i) return;
    }
    for (unsigned i=0;i<3;i++) {
        unsigned j=0;
        while (j<count && rd16(menu+4+6*j)!=SWITCH_ITEM+i) ++j;
        if (j<count) continue;
        u64 row=menu+4+6*count++;
        wr16(row,SWITCH_ITEM+i);
        wr16(row+2,1);
        wr16(row+4,0);
    }
    wr32(menu,count);
}
static u64 customize(u64 menu,u64 b,u64 c,u64 d) {
    u64 result=native_customize(menu,b,c,d);
    if ((uintptr_t)__builtin_return_address(0)==data_at(0x35c817)) append_switch_items(menu);
    return result;
}
