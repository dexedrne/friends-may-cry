#pragma once

static inline int arena_hp_after_hit(int hp,int damage,int once_more){
    if(damage<hp) return hp-damage;
    return hp>0 && once_more;
}

static inline int arena_gauntlet_damage(int stage,int damage){
    /* Larxene is the only single boss with the higher Level 1 damage cap. */
    int max_hit=stage==2?12:5;
    return damage<max_hit?damage:max_hit;
}

/* Campaign Attack and Defense differ by seat. Score authored power on a shared Arena scale. */
static inline int arena_contact_damage(int power,int damage,int duel_melee){
    if(power>0) damage=(power*6+99)/100;
    else if(duel_melee) damage=6;
    return duel_melee && damage>12?12:damage;
}
