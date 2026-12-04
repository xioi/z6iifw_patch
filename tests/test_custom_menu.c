#include <assert.h>
#include "custom_menu.h"

static z62_u32 shown,selected,called,value,fail;
static z62_u32 present(void *context,const struct z62_custom_menu_page *page,z62_u32 row)
{
    assert(context==&called);
    if(fail) return fail;
    shown=page->count;
    selected=row;
    return 0;
}
static z62_u32 action(void *context,z62_u32 argument)
{
    assert(context==&called);
    ++called;
    value=argument;
    return 0;
}
int main(void)
{
    const struct z62_custom_menu_item child_items[]={{"Enable",0,action,42}};
    const struct z62_custom_menu_page child={"Choices",child_items,1};
    const struct z62_custom_menu_item root_items[]={{"Choice",&child,0,0},{"Do",0,action,7}};
    const struct z62_custom_menu_page root={"Root",root_items,2};
    struct z62_custom_menu menu={0};
    assert(z62_custom_menu_select(&menu,0)==Z62_CUSTOM_MENU_UNBOUND);
    fail=9;
    assert(z62_custom_menu_open(&menu,&root,present,&called)==9 && menu.depth==0);
    fail=0;
    assert(z62_custom_menu_open(&menu,&root,present,&called)==0);
    assert(shown==2 && menu.depth==1);
    assert(z62_custom_menu_select(&menu,2)==Z62_CUSTOM_MENU_INVALID);
    fail=9;
    assert(z62_custom_menu_select(&menu,0)==9 && menu.depth==1 && menu.selected[0]==0);
    fail=0;
    assert(z62_custom_menu_select(&menu,0)==0 && shown==1 && menu.depth==2);
    assert(z62_custom_menu_select(&menu,0)==0 && called==1 && value==42);
    fail=9;
    assert(z62_custom_menu_back(&menu)==9 && menu.depth==2);
    fail=0;
    assert(z62_custom_menu_back(&menu)==0 && menu.depth==1 && shown==2 && selected==0);
    assert(z62_custom_menu_back(&menu)==Z62_CUSTOM_MENU_INVALID);
    assert(z62_custom_menu_select(&menu,1)==0 && called==2 && value==7);
    const struct z62_custom_menu_item invalid_items[]={{"Broken",0,0,0}};
    const struct z62_custom_menu_page invalid={"Invalid",invalid_items,1};
    assert(z62_custom_menu_open(&menu,&invalid,present,&called)==Z62_CUSTOM_MENU_INVALID);
    return 0;
}
