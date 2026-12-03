/* SPDX-License-Identifier: MIT */
#ifndef Z62_MODULE_CONFIG_H
#define Z62_MODULE_CONFIG_H
#include "menu.h"
#include "user_config.h"

#ifndef Z62_WITH_MODULE_CONFIG
#define Z62_WITH_MODULE_CONFIG 1
#endif
#ifndef Z62_WITH_LOADED_INDICATOR
#define Z62_WITH_LOADED_INDICATOR 1
#endif
#define MODULE_CONFIG_CALL(a,r,...) ((r (*)(__VA_ARGS__))(a))
#define Z62_RAW12_CONFIG_KEY 0x5a620100u

#if Z62_RAW12_VIDEO
#define MODULE_CONFIG_PAGE 0xc2b9722cu
#define MODULE_CONFIG_PAGE_WORDS 11u
#define MODULE_CONFIG_EVENTS 16u
#define MODULE_CONFIG_ROW_ID 0x2f60u
#define MODULE_CONFIG_TITLE_ID 0x0a25u
#define MODULE_CONFIG_TITLE_WIDGET 2u
#define MODULE_CONFIG_SETUP_PAGE 0xb2bbc6c8u
#define MODULE_CONFIG_RAW_MENU_ROW (Z62_WITH_LOADED_INDICATOR ? 1u : 0u)
static struct {
    z62_u32 header[6],title[24],rows[2][7],maps[2];
    z62_u32 events[2][MODULE_CONFIG_EVENTS][4],callbacks[5];
} module_config_choice_page;
#endif

#if Z62_WITH_MODULE_CONFIG
static struct z62_menu_storage module_config_menu;
static z62_u32 module_config_installed;
#if Z62_RAW12_VIDEO
static z62_u32 module_config_choice_ready;
#endif
static z62_u32 module_config_task[8];
static unsigned char module_config_descriptor[28];

#if Z62_RAW12_VIDEO
static z62_u32 module_config_raw_enabled(void)
{
    return z62_user_config_get(Z62_RAW12_CONFIG_KEY,1u)!=0;
}

static z62_u32 module_config_raw_value(void)
{
    return module_config_raw_enabled() ? 0xd2u : 0xd1u;
}


static z62_u32 module_config_raw_set(z62_u32 enabled)
{
    z62_u32 result=z62_user_config_set(Z62_RAW12_CONFIG_KEY,!!enabled);
    if(result!=Z62_USER_CONFIG_OK) return result;
    z62_u32 widgets=*(volatile z62_u32 *)(MODULE_CONFIG_SETUP_PAGE+0x24u);
    if(widgets && MODULE_CONFIG_CALL(0x106378a3u,z62_u32,z62_u32,z62_u32,z62_u32)(widgets,0,MODULE_CONFIG_RAW_MENU_ROW)) {
        z62_u32 status=MODULE_CONFIG_CALL(0x106378c1u,z62_u32,z62_u32,z62_u32,z62_u32)(widgets,0,MODULE_CONFIG_RAW_MENU_ROW);
        if(status) MODULE_CONFIG_CALL(0x10639421u,void,z62_u32,z62_u32)(status,module_config_raw_value());
    }
    return 0;
}

static z62_u32 module_config_raw_yes(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a; (void)b; (void)c; (void)d;
    return module_config_raw_set(1);
}

static z62_u32 module_config_raw_no(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a; (void)b; (void)c; (void)d;
    return module_config_raw_set(0);
}

static void module_config_choice_init(const z62_u32 *page)
{
    z62_u32 title=MODULE_CONFIG_CALL(0x10637877u,z62_u32,z62_u32,z62_u32,z62_u32)(page[9],0,MODULE_CONFIG_TITLE_WIDGET);
    if(title && *(volatile z62_u32 *)title==MODULE_CONFIG_TITLE_ID) {
        MODULE_CONFIG_CALL(0x1063941du,void,z62_u32,z62_u32,z62_u32)(title,0,0);
        MODULE_CONFIG_CALL(0x1063941du,void,z62_u32,z62_u32,z62_u32)(title,Z62_MENU_SLOT,2);
    }
    z62_u32 id=MODULE_CONFIG_ROW_ID+!module_config_raw_enabled();
    if(MODULE_CONFIG_CALL(0x1063f18fu,z62_u32,void)()!=1)
        MODULE_CONFIG_CALL(0x1063bb9bu,void,const z62_u32 *,z62_u32)(page,id);
    MODULE_CONFIG_CALL(0x1063de25u,void,const z62_u32 *,z62_u32,z62_u32)(page,id,1);
}

static z62_u32 module_config_show_choice(void)
{
    volatile z62_u32 *page=(volatile z62_u32 *)MODULE_CONFIG_PAGE;
    if(page[0]!=2) return 1;
    page[4]=(z62_u32)module_config_choice_page.callbacks;
    page[10]=(z62_u32)module_config_choice_page.header;
    *(volatile unsigned short *)(MODULE_CONFIG_PAGE+0x16u)=0;
    *(volatile unsigned short *)(MODULE_CONFIG_PAGE+0x18u)=0;
    __asm__ volatile("dmb sy" ::: "memory");
    MODULE_CONFIG_CALL(0x1063dd8bu,void,z62_u32,z62_u32)(2,0);
    return 0;
}

static z62_u32 module_config_open_raw(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a; (void)b; (void)c; (void)d;
    return module_config_show_choice();
}

static z62_u32 module_config_prepare_choice(void)
{
    volatile z62_u32 *page=(volatile z62_u32 *)MODULE_CONFIG_PAGE;
    const z62_u32 *stock=(const z62_u32 *)0xb18545fcu;
    const z62_u32 *stock_callbacks=(const z62_u32 *)0x10969c14u;
    if(MODULE_CONFIG_CALL(0x10620ccfu,z62_u32,z62_u32,z62_u32)(2,0)!=(z62_u32)page ||
       stock[0]!=0x9008u || stock[1]!=0x1187c500u || stock[2]!=0x117d23acu ||
       stock[3]!=0x117da618u || stock[4]!=0x118111bcu || stock[5]!=0x20002u) return 1;
    for(z62_u32 i=0;i<MODULE_CONFIG_PAGE_WORDS;++i) if(page[i]) return 1;
    const z62_u32 *stock_rows=(const z62_u32 *)stock[3];
    const z62_u32 *stock_maps=(const z62_u32 *)stock[4];
    const z62_menu_callback actions[2]={module_config_raw_yes,module_config_raw_no};
    for(z62_u32 row=0;row<2;++row) {
        const z62_u32 *events=(const z62_u32 *)stock_maps[row];
        if(events[(MODULE_CONFIG_EVENTS-1u)*4u]!=0x31au) return 1;
        for(z62_u32 col=0;col<7;++col) module_config_choice_page.rows[row][col]=stock_rows[row*7u+col];
        module_config_choice_page.rows[row][1]=module_config_choice_page.rows[row][2]=0xffffu;
        module_config_choice_page.rows[row][6]=MODULE_CONFIG_ROW_ID+row;
        for(z62_u32 i=0;i<MODULE_CONFIG_EVENTS;++i) {
            const z62_u32 *event=events+i*4u;
            z62_u32 *entry=module_config_choice_page.events[row][i];
            for(z62_u32 col=0;col<4;++col) entry[col]=event[col];
            if(event[0]==0x257u || event[0]==0x25cu || event[0]==0x27du) entry[1]=(z62_u32)actions[row];
            if(event[0]==0x252u || event[0]==0x27fu) { entry[1]=entry[2]=0; entry[3]=0x430u; }
        }
        module_config_choice_page.maps[row]=(z62_u32)module_config_choice_page.events[row];
    }
    const z62_u32 *stock_title=(const z62_u32 *)stock[2];
    for(z62_u32 i=0;i<24;++i) module_config_choice_page.title[i]=stock_title[i];
    module_config_choice_page.title[0]=0;
    module_config_choice_page.header[0]=stock[0]; module_config_choice_page.header[1]=stock[1];
    module_config_choice_page.header[2]=(z62_u32)module_config_choice_page.title;
    module_config_choice_page.header[3]=(z62_u32)module_config_choice_page.rows;
    module_config_choice_page.header[4]=(z62_u32)module_config_choice_page.maps;
    module_config_choice_page.header[5]=stock[5];
    for(z62_u32 i=1;i<5;++i) module_config_choice_page.callbacks[i]=stock_callbacks[i];
    module_config_choice_page.callbacks[0]=(z62_u32)module_config_choice_init;
    page[1]=*(volatile z62_u32 *)(MODULE_CONFIG_SETUP_PAGE+4u);
    page[4]=(z62_u32)module_config_choice_page.callbacks;
    page[10]=(z62_u32)module_config_choice_page.header;
    __asm__ volatile("dmb sy" ::: "memory");
    page[0]=2;
    return 0;
}
#endif

#if !Z62_RAW12_VIDEO || Z62_WITH_LOADED_INDICATOR
static z62_u32 module_config_callback(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a; (void)b; (void)c; (void)d;
    return 0;
}
#endif

static void module_config_worker(void *ignored)
{
    (void)ignored;
    for(;;) {
        if(!module_config_installed) {
#if Z62_RAW12_VIDEO
#if Z62_WITH_LOADED_INDICATOR
            const struct z62_menu_row rows[2]={
                {"hacked by imjiong",module_config_callback,0xd7},
                {"RAW video recording",module_config_open_raw,module_config_raw_value()}
            };
            const z62_u32 count=2;
#else
            const struct z62_menu_row rows[1]={
                {"RAW video recording",module_config_open_raw,module_config_raw_value()}
            };
            const z62_u32 count=1;
#endif
#else
#if Z62_WITH_LOADED_INDICATOR
            const struct z62_menu_row rows[2]={
                {"hacked by imjiong",module_config_callback,0xd7},
                {"Module config: ready",module_config_callback,0xd7}
            };
            const z62_u32 count=2;
#else
            const struct z62_menu_row rows[1]={{"Module config: ready",module_config_callback,0xd7}};
            const z62_u32 count=1;
#endif
#endif
            if(!z62_menu_prepare_rows(&module_config_menu,rows,count)) {
#if Z62_RAW12_VIDEO
                module_config_choice_ready=module_config_prepare_choice()==0;
                if(module_config_choice_ready)
                    module_config_menu.rows[MODULE_CONFIG_RAW_MENU_ROW][5]=module_config_raw_value();
#if Z62_WITH_LOADED_INDICATOR
                z62_menu_publish_rows(&module_config_menu,module_config_choice_ready ? 2u : 1u);
                module_config_installed=1;
#else
                if(module_config_choice_ready) {
                    z62_menu_publish_rows(&module_config_menu,1u);
                    module_config_installed=1;
                }
#endif
#else
                z62_menu_publish_rows(&module_config_menu,count);
                module_config_installed=1;
#endif
            }
        }
#if Z62_RAW12_VIDEO
        if(module_config_installed && !module_config_choice_ready && module_config_prepare_choice()==0) {
            module_config_choice_ready=1;
            module_config_menu.rows[MODULE_CONFIG_RAW_MENU_ROW][5]=module_config_raw_value();
            z62_menu_publish_rows(&module_config_menu,2u);
        }
#endif
#if Z62_RAW12_VIDEO
        MODULE_CONFIG_CALL(0x103dec95u,void,z62_u32)(module_config_installed && module_config_choice_ready ? 100u : 10u);
#else
        MODULE_CONFIG_CALL(0x103dec95u,void,z62_u32)(module_config_installed ? 100u : 10u);
#endif
    }
}

static z62_u32 module_config_install(void)
{
    z62_user_config_load();
    const unsigned char *original=(const unsigned char *)MODULE_CONFIG_CALL(0x103d655bu,z62_u32,z62_u32)(0x10005u);
    for(z62_u32 i=0;i<28u;++i) module_config_descriptor[i]=original[i];
    module_config_descriptor[0]=1;
    *(z62_u32 *)(module_config_descriptor+8)=8192;
    *(unsigned short *)(module_config_descriptor+26)=0;
    MODULE_CONFIG_CALL(0x103debc7u,int,void *,void (*)(void *),void *)(module_config_task,module_config_worker,module_config_descriptor);
    if((int)module_config_task[0]<=0) return 1;
    if(MODULE_CONFIG_CALL(0x1035c987u,int,void *)(module_config_task)) return 2;
    return 0;
}
#endif
#endif
