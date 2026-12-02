#pragma once

/* Campaign Attack and Defense differ by seat. Score authored power on a shared Arena scale. */
static inline int arena_contact_damage(int power,int damage,int duel_melee){
    if(power>0) damage=(power*6+99)/100;
    else if(duel_melee) damage=6;
    return duel_melee && damage>12?12:damage;
}
