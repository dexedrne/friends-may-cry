/* Generated from the fighter profiles by tools/menu.py. */
static const char *const mp_fighters[]={"Roxas","Xion","Axel","Axel (Boss)","Saix","Xaldin","Luxord","Demyx","Xemnas","Hooded Roxas","Sephiroth","Lingering Will","Larxene","Marluxia","Lexaeus","Riku","Vexen","Zexion","Xigbar","Roxas (Boss)","Kairi"};
enum { MP_LARXENE=12, MP_RIKU=15, MP_FIGHTERS=sizeof(mp_fighters)/sizeof(*mp_fighters)-1, MP_KAIRI=MP_FIGHTERS };
static const char mp_ids[]="0123456789abcdefghijklmn";
static const char *const mp_objects[]={NULL,NULL,NULL,"B_EX110","B_EX160","B_EX130","B_EX150","B_EX120_HB","B_EX170","B_EX390","N_HB630","B_EX420","B_EX400","N_CM000_BTL","N_CM020_BTL","N_EX940_BTL","N_CM040_BTL","B_EX370","B_EX140","N_EX820_BTL"};
static const int mp_order[]={0,1,2,3,4,5,18,6,7,8,19,15,9,10,11,12,13,16,14,17};
static inline int mp_is_boss(int fighter){return fighter>=3 && fighter<MP_FIGHTERS;}
static int mp_next(int fighter){
    for(int i=0;i<MP_FIGHTERS;i++) if(mp_order[i]==fighter)return mp_order[(i+1)%MP_FIGHTERS];
    return 0;
}
