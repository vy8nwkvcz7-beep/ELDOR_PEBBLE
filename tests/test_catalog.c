#include "catalog_data.h"
#include <assert.h>
#include <stddef.h>
int main(void){
 for(unsigned i=0;i<13;i++){
  uint32_t gold=0,hp=0,dmg=0,slots=0;
  for(unsigned j=0;j<104;j++)if(ELDOR_ITEMS[j].set_index==i){
   gold+=ELDOR_ITEMS[j].price;hp+=ELDOR_ITEMS[j].hp;dmg+=ELDOR_ITEMS[j].damage;slots|=1u<<ELDOR_ITEMS[j].slot_index;
  }
  assert(gold==ELDOR_SETS[i].total_price&&hp==ELDOR_SETS[i].hp&&dmg==ELDOR_SETS[i].damage&&slots==255);
 }
 return 0;
}
