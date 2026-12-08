#include "../../runtime/common/pickup_assist.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    const uint64_t start=1000000000;
    assert(!pickup_repeat_due(start+99999999,start,0,100,50));
    assert(pickup_repeat_due(start+100000000,start,0,100,50));
    assert(!pickup_repeat_due(start+149999999,start,start+100000000,100,50));
    assert(pickup_repeat_due(start+150000000,start,start+100000000,100,50));
    assert(!pickup_repeat_due(start+900000000,0,start+100000000,100,50)); /* release */
    assert(!pickup_repeat_due(start-1,start,0,100,50));
    assert(!pickup_repeat_due(start+2000000000,start,start+3000000000,100,50));
    puts("pass: hold threshold, cadence, release and clock bounds");
}
