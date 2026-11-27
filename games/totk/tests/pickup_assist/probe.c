#include "../../runtime/pickup_assist.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    const unsigned allowed[] = {2,5,6,7,9,10}, blocked[] = {0,1,3,4,8,11,12,UINT32_MAX};
    for(unsigned i=0;i<sizeof allowed/sizeof *allowed;i++)assert(pickup_category_allowed(allowed[i]));
    for(unsigned i=0;i<sizeof blocked/sizeof *blocked;i++)assert(!pickup_category_allowed(blocked[i]));
    const uint64_t start=1000000000;
    assert(!pickup_repeat_due(start+99999999,start,0,100,50));
    assert(pickup_repeat_due(start+100000000,start,0,100,50));
    assert(!pickup_repeat_due(start+149999999,start,start+100000000,100,50));
    assert(pickup_repeat_due(start+150000000,start,start+100000000,100,50));
    assert(!pickup_repeat_due(start+900000000,0,start+100000000,100,50)); /* release */
    assert(!pickup_repeat_due(start-1,start,0,100,50));
    assert(!pickup_repeat_due(start+2000000000,start,start+3000000000,100,50));
    puts("pass: equipment/unknown category rejection, hold threshold, cadence, release and clock bounds");
}
