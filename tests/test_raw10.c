#include <assert.h>
#include "raw10.h"

int main(void)
{
    const z62_u32 cases[][2]={{0,0},{4095,4095},{1,2},{0x123,0xabc},{0x555,0x2a0}};
    for(z62_u32 i=0;i<sizeof(cases)/sizeof(cases[0]);++i) {
        z62_u32 first=cases[i][0],second=cases[i][1];
        unsigned char row[3]={first,(first>>8)|((second&15u)<<4),second>>4};
        z62_raw12_pair_to_10(row);
        z62_u32 got_first=row[0]|((row[1]&15u)<<8);
        z62_u32 got_second=(row[1]>>4)|(row[2]<<4);
        assert(got_first==first/4u && got_second==second/4u);
    }
    for(z62_u32 value=0;value<4096u;++value) {
        unsigned char row[3]={value,(value>>8)|(((4095u-value)&15u)<<4),(4095u-value)>>4};
        z62_raw12_pair_to_10(row);
        z62_u32 first=row[0]|((row[1]&15u)<<8);
        z62_u32 second=(row[1]>>4)|(row[2]<<4);
        assert(first==value/4u && second==(4095u-value)/4u);
    }
    return 0;
}
