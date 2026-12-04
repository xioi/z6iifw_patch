/* SPDX-License-Identifier: MIT */
#ifndef Z62_CUSTOM_MENU_H
#define Z62_CUSTOM_MENU_H
#include "z62.h"

#define Z62_CUSTOM_MENU_MAX_DEPTH 8u
#define Z62_CUSTOM_MENU_OK 0u
#define Z62_CUSTOM_MENU_INVALID 1u
#define Z62_CUSTOM_MENU_UNBOUND 2u

typedef z62_u32 (*z62_custom_menu_action)(void *context,z62_u32 value);
struct z62_custom_menu_page;
struct z62_custom_menu_item {
    const char *label;
    const struct z62_custom_menu_page *child;
    z62_custom_menu_action action;
    z62_u32 value;
};
struct z62_custom_menu_page {
    const char *title;
    const struct z62_custom_menu_item *items;
    z62_u32 count;
};
typedef z62_u32 (*z62_custom_menu_present)(void *context,
                                            const struct z62_custom_menu_page *page,
                                            z62_u32 selected);
struct z62_custom_menu {
    const struct z62_custom_menu_page *pages[Z62_CUSTOM_MENU_MAX_DEPTH];
    z62_u32 selected[Z62_CUSTOM_MENU_MAX_DEPTH];
    z62_u32 depth;
    void *context;
    z62_custom_menu_present present;
};

static inline z62_u32 z62_custom_menu_valid(const struct z62_custom_menu_page *page)
{
    if(!page || !page->title || !page->items || !page->count) return 0;
    for(z62_u32 i=0;i<page->count;++i)
        if(!page->items[i].label || (!!page->items[i].child==!!page->items[i].action)) return 0;
    return 1;
}

static inline z62_u32 z62_custom_menu_open(struct z62_custom_menu *menu,
                                           const struct z62_custom_menu_page *root,
                                           z62_custom_menu_present present,void *context)
{
    if(!menu || !present || !z62_custom_menu_valid(root)) return Z62_CUSTOM_MENU_INVALID;
    z62_u32 result=present(context,root,0);
    if(result) return result;
    menu->context=context;
    menu->present=present;
    menu->pages[0]=root;
    menu->selected[0]=0;
    menu->depth=1;
    return Z62_CUSTOM_MENU_OK;
}

static inline z62_u32 z62_custom_menu_select(struct z62_custom_menu *menu,z62_u32 index)
{
    if(!menu || !menu->depth || !menu->present) return Z62_CUSTOM_MENU_UNBOUND;
    const struct z62_custom_menu_page *page=menu->pages[menu->depth-1];
    if(index>=page->count) return Z62_CUSTOM_MENU_INVALID;
    const struct z62_custom_menu_item *item=&page->items[index];
    if(item->child) {
        if(menu->depth==Z62_CUSTOM_MENU_MAX_DEPTH || !z62_custom_menu_valid(item->child))
            return Z62_CUSTOM_MENU_INVALID;
        z62_u32 result=menu->present(menu->context,item->child,0);
        if(result) return result;
        menu->selected[menu->depth-1]=index;
        menu->pages[menu->depth]=item->child;
        menu->selected[menu->depth]=0;
        ++menu->depth;
        return Z62_CUSTOM_MENU_OK;
    }
    if(!item->action) return Z62_CUSTOM_MENU_INVALID;
    z62_u32 result=item->action(menu->context,item->value);
    if(!result) menu->selected[menu->depth-1]=index;
    return result;
}

static inline z62_u32 z62_custom_menu_back(struct z62_custom_menu *menu)
{
    if(!menu || !menu->depth || !menu->present) return Z62_CUSTOM_MENU_UNBOUND;
    if(menu->depth==1) return Z62_CUSTOM_MENU_INVALID;
    z62_u32 parent=menu->depth-2;
    z62_u32 result=menu->present(menu->context,menu->pages[parent],menu->selected[parent]);
    if(!result) --menu->depth;
    return result;
}
#endif
